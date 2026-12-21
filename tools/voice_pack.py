"""Assemble the portable Windows x64 CPU voice from hash-locked upstream artifacts."""
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[1]
HF = "https://huggingface.co/egnch/tiny-voca-ru/resolve/406538817cc365e55b6571c12b81ca74e4cb878c/onnx/"
PYTHON = "https://www.python.org/ftp/python/3.12.10/python-3.12.10-embed-amd64.zip"
HASH = {
    "python.zip": "4acbed6dd1c744b0376e3b1cf57ce906f9dc9e95e68824584c8099a63025a3c3",
    "model.json": "7d2e5e81352cc4bf84dad569dc52ce5d1e444e3010685564bdb68b38c68d5ee7",
    "model.onnx": "52427c7cba5cd0ae92634d93fd52ed7fb42935617bb3393f0d89a9d069210f42",
    "omograph.onnx": "420bb1c83a5c3b5de01692fc7f73be333c6ffb181c30fe32b42294ebaa205b7d",
    "numpy-2.2.6-cp312-cp312-win_amd64.whl": "c1f9540be57940698ed329904db803cf7a402f3fc200bfe599334c9bd84a40b2",
    "onnxruntime-1.22.1-cp312-cp312-win_amd64.whl": "6a64291d57ea966a245f749eb970f4fa05a64d26672e05a83fdb5db6b7d62f87",
    "tiny_voca_ru-0.2.3-py3-none-any.whl": "d4ccb9bee32ef77a90bcc87ccbb8ea1feb827349b48623545d496216163349c2",
}


def build(dest, cache):
    cache.mkdir(parents=True, exist_ok=True)
    wheels = [name for name in HASH if name.endswith(".whl")]
    if any(not (cache / name).exists() for name in wheels):
        subprocess.run([sys.executable, "-m", "pip", "download", "--no-deps", "--only-binary=:all:",
                        "--platform", "win_amd64", "--python-version", "3.12", "-d", str(cache),
                        "numpy==2.2.6", "onnxruntime==1.22.1", "tiny-voca-ru==0.2.3"], check=True)
    for name, digest in HASH.items():
        path = cache / name
        if not path.exists():
            urllib.request.urlretrieve(PYTHON if name == "python.zip" else HF + name, path)
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"Corrupt download: {path}")
    (dest / "model").mkdir(parents=True, exist_ok=True)
    for name in HASH:
        if name.endswith(("zip", "whl")):
            with zipfile.ZipFile(cache / name) as z:
                z.extractall(dest)
        else:
            shutil.copyfile(cache / name, dest / "model" / name)
    shutil.copyfile(ROOT / "voice/worker.py", dest / "worker.py")
    shutil.copyfile(ROOT / "voice/NOTICE.txt", dest / "VOICE-NOTICE.txt")


if __name__ == "__main__":
    build(Path(sys.argv[1]), Path(sys.argv[2]))
