"""One offline request from RuSpeak. Only the mapping handle and settings are arguments."""
import ctypes as ct
import hashlib
from pathlib import Path
import re
import sys

CAPACITY = 32 * 1024 * 1024
MODEL = Path(__file__).with_name("v4_ru.pt")
DIGEST = "896ab96347d5bd781ab97959d4fd6885620e5aab52405d3445626eb7c1414b00"
VOICES = ("xenia", "aidar", "baya", "kseniya", "eugene")


def chunks(text):
    # Silero places + before the stressed vowel. Preserve dictionary stress.
    text = re.sub(r"([аеёиоуыэюя])\u0301", r"+\1", text.lower())
    text = " ".join(text.split())
    while text:
        end = len(text)
        if end > 220:
            end = max(text.rfind(c, 0, 220) for c in ".!?")
            if end < 40:
                end = text.rfind(" ", 0, 220)
            if end < 1:
                raise ValueError("word too long")
            end += 1
        part, text = text[:end], text[end:].lstrip()
        if re.search("[а-яё]", part):
            yield part


def synthesize(text, speaker, volume):
    # Torch package files contain executable code. Check before deserializing.
    with MODEL.open("rb") as f:
        if hashlib.file_digest(f, "sha256").hexdigest() != DIGEST:
            raise ValueError("Unexpected Silero model")
        f.seek(0)
        import torch
        torch.set_num_threads(2)
        model = torch.package.PackageImporter(f).load_pickle("tts_models", "model")
        with torch.inference_mode():
            for phrase in chunks(text):
                audio = model.apply_tts(text=phrase, speaker=speaker, sample_rate=24000)
                yield (audio.clamp(-1, 1) * (32767 * volume / 100)).short().numpy().tobytes()


def main(handle, index, volume):
    kernel = ct.WinDLL("kernel32")
    kernel.MapViewOfFile.restype = ct.c_void_p
    base = kernel.MapViewOfFile(ct.c_void_p(handle), 6, 0, 0, CAPACITY)
    if not base:
        return 2
    try:
        text = ct.wstring_at(base + 4)
        offset = 4
        for data in synthesize(text, VOICES[index], volume):
            if offset + len(data) > CAPACITY:
                return 3
            ct.memmove(base + offset, data, len(data))
            offset += len(data)
        ct.c_uint32.from_address(base).value = offset - 4
        return 0 if offset > 4 else 4
    finally:
        kernel.UnmapViewOfFile(ct.c_void_p(base))


if __name__ == "__main__":
    sys.exit(main(*map(int, sys.argv[1:])))
