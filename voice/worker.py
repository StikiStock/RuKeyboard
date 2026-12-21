"""Private offline RuSpeak worker. No files or network calls for selected text."""
import difflib
import functools
import os
from pathlib import Path
import queue
import re
import struct
import sys
import threading

import numpy as np
from tiny_voca_ru import OnnxSynthesizer, accentuate, phonemize
from tiny_voca_ru.frontend import (FullStress, LiteStress, PHONE_SET, PUNCTUATION,
                                    ensure_terminal_punctuation, g2p, split_sentences)
from tiny_voca_ru.frontend.tokenize import _TOKEN

WORD = re.compile(r"[а-яёa-z0-9]+(?:[-‐‑][а-яёa-z0-9]+)*", re.I)
HEADER = struct.Struct("<II")
MARK = struct.Struct("<IHH")


def plain(text):
    return re.sub(r"(?<=[а-яё])[\u0301\u0341]", "", text, flags=re.I)


def units(text):
    return len(text.encode("utf-16-le")) // 2


def source_spans(text, tokens):
    """Match normalized words to unstressed UTF-16 ranges, grouping expansions."""
    original = plain(text)
    matches = list(WORD.finditer(original))
    keys = [m.group().lower().replace("ё", "е") for m in matches]
    target = [w.replace("+", "").lower().replace("ё", "е") for w in tokens]
    spans = [None] * len(target)
    offsets = [0]
    for char in original:
        offsets.append(offsets[-1] + (2 if ord(char) > 65535 else 1))
    for op, i, j, a, b in difflib.SequenceMatcher(None, keys, target, autojunk=False).get_opcodes():
        if j == i:
            continue
        for k in range(a, b):
            first, last = (i+k-a, i+k-a) if op == 'equal' else (i, j-1)
            lo, hi = offsets[matches[first].start()], offsets[matches[last].end()]
            spans[k] = (lo, hi-lo)
    return spans


def phone_owners(marked):
    """Mirror tiny-voca-ru 0.2.3 phrase_phones, keeping clitic boundaries."""
    words, owners, phrase = [], [], []

    def flush():
        if not phrase:
            return
        parts, indexes = [], {}
        for word in phrase:
            for part in g2p._units(word):
                indexes[id(part)] = len(words)
                parts.append(part)
            words.append(word)
        for group in g2p._groups(parts):
            segments = g2p._segments(group)
            g2p.velar(segments)
            g2p.voicing(segments)
            g2p.soften(segments)
            segments = g2p.merge(segments)
            g2p.reduce(segments)
            owners.extend((s.phone, indexes[id(group[s.unit])]) for s in segments)
        phrase.clear()

    for word in _TOKEN.findall(marked):
        if word in PUNCTUATION:
            flush()
        else:
            phrase.append(word)
    flush()
    return words, owners


def timings(text, marked, symbols, durations, hop):
    words, owners = phone_owners(marked)
    spans = source_spans(text, words)
    if [p for p, _ in owners] != [p for p in symbols if p in PHONE_SET]:
        return []  # Never guess positions for an incompatible frontend.
    frame = index = 0
    marks = []
    for symbol, duration in zip(symbols, durations, strict=True):
        if symbol in PHONE_SET:
            span = spans[owners[index][1]]
            if span and (not marks or marks[-1][1:] != span):
                marks.append((frame * hop, *span))
            index += 1
        frame += int(duration)
    return marks


class Worker:
    def __init__(self, path):
        self.model = model = OnnxSynthesizer(path)
        if model.sample_rate != 24000 or list(model.voices) != ["F", "M"]:
            raise ValueError("unexpected voice pack")
        self.providers = [LiteStress(), FullStress(model_path=path / "omograph.onnx",
                                                   local_files_only=True)]
        self.cached = functools.lru_cache(maxsize=48)(self.render)

    def render(self, text, voice, speed, pitch, full):
        model = self.model
        marked = accentuate(ensure_terminal_punctuation(text), self.providers[full])
        phones = phonemize(marked, stressed=True)
        if len(phones) > min(model.max_tokens, int(190 * min(speed, 1))):
            raise OverflowError
        feed = dict(tokens=np.array([phones.ids], np.int64),
                    stress=np.array([phones.stress], np.int64),
                    voice=np.array([voice], np.int64),
                    speed=np.array([speed], np.float32),
                    pitch_shift=np.array([pitch * 0.058], np.float32),
                    pitch_range=np.array([1.0], np.float32))
        audio, durations = model.session.run(["audio", "durations"], feed)
        audio, durations = audio.ravel(), durations.ravel()
        if durations.sum() > model.max_frames:
            raise OverflowError
        if not audio.size or not np.isfinite(audio).all():
            raise ValueError("invalid signal")
        marks = timings(text, marked, phones.symbols, durations, model.hop)
        gain = 30000 / max(0.01, float(np.max(np.abs(audio))))
        return (audio * gain).astype("<i2").tobytes(), marks

    def chunks(self, text, opts, base=0):
        if not any(c.isalnum() for c in text):
            return
        try:
            if len(text) > 300:
                raise OverflowError
            fn = self.cached if len(text) <= 64 and WORD.fullmatch(plain(text)) else self.render
            pcm, marks = fn(text, *opts)
        except OverflowError:
            gaps = [m.end() for m in re.finditer(r"\s+", text) if 0 < m.end() < len(text)]
            if not gaps:
                raise
            cut = min(gaps, key=lambda x: abs(len(text) / 2 - x))
            yield from self.chunks(text[:cut].rstrip(), opts, base)
            yield from self.chunks(text[cut:], opts, base + units(plain(text[:cut])))
            return
        yield pcm, [(s, pos+base, n) for s, pos, n in marks]

    def stream(self, text, opts):
        # Keep a reversible map when the upstream splitter collapses whitespace.
        matches = list(re.finditer(r"[^\s\ufeff]+", text))
        normalized = " ".join(m.group() for m in matches)
        cursor = 0
        for sentence in split_sentences(normalized):
            # The splitter drops fragments consisting only of punctuation.
            while cursor < len(matches) and matches[cursor].group() != sentence.split(" ", 1)[0]:
                cursor += 1
            size = len(sentence.split(" "))
            start, end = matches[cursor].start(), matches[cursor+size-1].end()
            yield from self.chunks(text[start:end], opts, units(plain(text[:start])))
            cursor += size


def main():
    # Keep weights warm between requests. Exit on parent EOF or after 2 idle minutes.
    inbox = queue.Queue(1)
    def read_bytes(size):
        # A daemon blocked in BufferedReader.read would hold its lock on idle exit.
        data = bytearray()
        while len(data) < size:
            part = os.read(sys.stdin.fileno(), size - len(data))
            if not part:
                break
            data.extend(part)
        return data

    def read():
        while True:
            header = read_bytes(8)
            if len(header) != 8:
                inbox.put(None)
                return
            size, voice, speed, pitch, full = struct.unpack("<IBBbB", header)
            if not 0 < size <= 32768 or voice > 1 or not 50 <= speed <= 200 or full > 1:
                inbox.put(None)
                return
            data = read_bytes(size)
            if len(data) != size:
                inbox.put(None)
                return
            inbox.put((data.decode("utf8"), (voice, speed/100, pitch, full)))
            del data

    threading.Thread(target=read, daemon=True).start()
    worker = Worker(Path(__file__).resolve().parent / "model")
    out = sys.stdout.buffer
    while True:
        try:
            request = inbox.get(timeout=120)
        except queue.Empty:
            return
        if request is None:
            return
        try:
            for pcm, marks in worker.stream(*request):
                out.write(HEADER.pack(len(pcm), len(marks)))
                for mark in marks:
                    out.write(MARK.pack(*mark))
                out.write(pcm)
                out.flush()
            del request
            out.write(HEADER.pack(0, 0))
            out.flush()
        except Exception:
            out.write(HEADER.pack(0xffffffff, 0))
            out.flush()
            return


if __name__ == "__main__":
    main()
