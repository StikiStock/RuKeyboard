"""Compare the extracted app against the pristine, SHA-256-verified voice install."""
import hashlib
import json
from pathlib import Path
import sys


def inventory(folder):
    return {p.relative_to(folder).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in folder.rglob('*') if p.is_file()}


def verify(root, expected):
    app = {'RuKeyboard.exe', 'OFL.txt', 'Guide.txt', 'RuBind.msi'}
    allowed = app | {'TinyVoca.sha256', 'TinyVoca'}
    for name in ('RuKeyboard.dict', 'RuKeyboard.fa.dict'):
        allowed.update((name, name + '.licenses', name + '.sha256'))
    unexpected = {p.name for p in root.iterdir()} ^ allowed
    if unexpected:
        raise SystemExit(f'Unexpected or missing top-level entries: {sorted(unexpected)}')
    installer = Path(__file__).resolve().parents[1] / 'native/out/RuBind.msi'
    if (root / 'RuBind.msi').read_bytes() != installer.read_bytes():
        raise SystemExit('Wrong Windows Installer payload')
    actual = inventory(root)
    for name in app:
        del actual[name]
    different = sorted(k for k in expected.keys() | actual.keys() if expected.get(k) != actual.get(k))
    if different or not expected:
        raise SystemExit(f'Runtime differs from the verified install: {different[:10]}')
    print(f'All {len(actual)} dictionary, voice and runtime files match the verified install.')


if __name__ == '__main__':
    mode, folder, manifest = sys.argv[1:]
    if mode == 'record':
        Path(manifest).write_text(json.dumps(inventory(Path(folder))), encoding='utf-8')
    elif mode == 'verify':
        verify(Path(folder), json.loads(Path(manifest).read_text(encoding='utf-8')))
    else:
        raise SystemExit('Use record or verify')
