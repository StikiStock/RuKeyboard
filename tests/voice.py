"""Check the real packaged worker across multiple requests without an audio device."""
from pathlib import Path
import struct
import subprocess
import sys


def request(proc, text, voice=0, speed=100):
    data = text.encode()
    proc.stdin.write(struct.pack("<IBBbB", len(data), voice, speed, 0, 1) + data)
    proc.stdin.flush()
    audio = bytearray()
    ranges = []
    raw = text.replace("\u0301", "").encode("utf-16-le")
    while True:
        size, count = struct.unpack("<II", proc.stdout.read(8))
        if not size:
            break
        assert 0 < size <= 1600000 and 0 <= count <= 8192
        previous = -1
        for _ in range(count):
            sample, pos, n = struct.unpack("<IHH", proc.stdout.read(8))
            assert previous <= sample < size//2 and n and (pos+n)*2 <= len(raw)
            previous = sample
            ranges.append(raw[2*pos:2*(pos+n)].decode("utf-16-le"))
        audio.extend(proc.stdout.read(size))
    assert len(audio) and any(audio)
    return bytes(audio), ranges


if __name__ == "__main__":
    root = Path(sys.argv[1]).resolve()
    exe = root / "python.exe" if len(sys.argv) == 2 else sys.executable
    with subprocess.Popen([exe, "-I" if len(sys.argv) == 2 else "-P", "-B", root / "worker.py"],
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE) as p:
        try:
            a = request(p, "за́мок")[0]
            assert a != request(p, "замо́к")[0]
            assert a != request(p, "за́мок", 1)[0]
            assert a == request(p, "за́мок")[0]
            assert len(request(p, "за́мок", 0, 50)[0]) > len(a)
            for s, expected in [
                ("Отвечайте урок!      Отвечайте  на  вопросы!", "Отвечайте урок Отвечайте на вопросы"),
                ("Я гуля́ю с друзья́ми.", "Я гуляю с друзьями"),
                ("В 15:30 билет стоит 1250 рублей.", "В 15:30 билет стоит 1250 рублей"),
                ("🙂 Уро́к. Плачу́ за биле́т.", "Урок Плачу за билет"),
                ("Это пример. " * 12, "Это пример " * 12),
            ]:
                actual = request(p, s)[1]
                assert actual == expected.split(), actual
            print("Both voices, stress, speed, word offsets, cache and multi-sentence audio passed.")
        finally:
            p.stdin.close()
            p.wait(timeout=10)
        assert not p.returncode
