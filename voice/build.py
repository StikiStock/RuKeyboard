"""Build the portable Windows pack from verified upstream downloads."""
import hashlib
from pathlib import Path
import sys
import urllib.request
import zipfile

src = Path(__file__).resolve().parent
cache = Path(sys.argv[1])
cache.mkdir(parents=True, exist_ok=True)
with zipfile.ZipFile("Silero-RU-x64.zip", "w", zipfile.ZIP_DEFLATED) as out:
    for name in ("NOTICE.txt", "speak.py"):
        out.write(src / name, "Silero/" + name)
    for line in (src / "sources.txt").read_text().splitlines():
        digest, name, url = line.split()
        path = cache / name
        if not path.exists():
            urllib.request.urlretrieve(url, path)
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"Hash mismatch for {name}")
        if path.suffix not in (".whl", ".zip"):
            out.write(path, "Silero/" + name)
            continue
        with zipfile.ZipFile(path) as archive:
            for entry in archive.namelist():
                if entry.startswith("torch/include/") or entry.endswith((".lib", "/")):
                    continue
                out.writestr("Silero/" + entry, archive.read(entry))
