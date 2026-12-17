"""Build the portable Windows pack and matching source archive."""
import hashlib
import json
from pathlib import Path
import sys
import urllib.request
import zipfile

src = Path(__file__).resolve().parent
cache = Path(sys.argv[1])
cache.mkdir(parents=True, exist_ok=True)
with (zipfile.ZipFile("Piper-RU-x64.zip", "w", zipfile.ZIP_DEFLATED) as out,
      zipfile.ZipFile("Piper-Sources.zip", "w") as sources):
    out.write(src / "NOTICE.txt", "Piper/NOTICE.txt")
    for line in (src / "sources.txt").read_text().splitlines():
        digest, name, url = line.split()
        path = cache / name
        if not path.exists():
            urllib.request.urlretrieve(url, path)
        if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
            raise ValueError(f"Hash mismatch for {name}")
        if name.endswith("-source.zip"):
            sources.write(path, name)
        elif name == "piper.zip":
            with zipfile.ZipFile(path) as archive:
                for entry in archive.namelist():
                    if entry.startswith("piper/") and not entry.endswith("/"):
                        out.writestr("Piper/" + entry[6:], archive.read(entry))
        elif name.endswith(".json"):
            config = json.loads(path.read_bytes())
            ids = config["phoneme_id_map"]
            config["phoneme_id_map"] = {k: v for k, v in ids.items() if len(k) == 1}
            out.writestr("Piper/" + name, json.dumps(config))
        else:
            out.write(path, "Piper/" + name)
