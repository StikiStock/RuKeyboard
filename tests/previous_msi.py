"""Rebuild the exact first preview for the disposable Windows upgrade test."""
from hashlib import sha256
from pathlib import Path
import shutil
import subprocess
import sys

repo = Path(__file__).resolve().parents[1]
out = repo / 'native/out'
prior = repo / 'previous-preview/native'
(prior / 'out').mkdir(exist_ok=True)
shutil.copyfile(out/'kbd.h',prior/'out/kbd.h')
for script in ('build.py','package.py'):
    subprocess.run([sys.executable,script],cwd=prior,check=True)
msi = prior / 'out/RuBind.msi'
assert sha256(msi.read_bytes()).hexdigest() == 'faf1b050c3aeb9bbebb04622ae3b3c83d5b4c9281024a841ed1491c865b5023e'
shutil.copyfile(msi,out/'previous.msi')
