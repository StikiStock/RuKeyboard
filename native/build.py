"""Generate RuBind's static keyboard tables, then link import-free layout DLLs."""
from hashlib import sha256
from pathlib import Path
import re
import subprocess
import urllib.request

ROOT = Path(__file__).resolve().parent
OUT = ROOT / 'out'
SDK = ('https://raw.githubusercontent.com/microsoft/win32metadata/'
       'd6d7983138d82991cdaf76f855dc0ab3b70bb8a5/generation/WinSDK/RecompiledIdlHeaders/um/kbd.h')
DIGEST = 'd37e7a6332e74043ead4791edb4fefc2cba33e2eef82233062d39dbc867cd9dd'
LAYOUTS = ('rkstdru', 'rkphonru')


def mappings():
    source = (ROOT.parent / 'src/layout.h').read_text(encoding='utf-8')
    data = source.split('presets[] = {')[1].split('};')[0]
    rows = re.findall(r'L"([^"]+)"', data)
    scans = source.split('scans[3][14] = ')[1].split(';')[0]
    codes = [list(map(int, re.findall(r'\d+', s))) for s in re.findall(r'\{([^{}]+)\}', scans)]
    if (len(rows) != 6 or list(map(len, codes)) != [13, 11, 9] or
            len(set(sum(codes, []))) != 33 or list(map(len, rows)) != [13,11,9]*2):
        raise ValueError('Check layout.h format and scan positions')
    for i, name in enumerate(LAYOUTS):
        letters = ''.join(rows[i*3:i*3+3])
        if ''.join(sorted(letters)) != 'абвгдежзийклмнопрстуфхцчшщъыьэюяё':
            raise ValueError(name)
        yield name, dict(zip(sum(codes, []), letters))


def write(name, text):
    (OUT / name).write_bytes(text.encode('ascii'))


def run(*args):
    subprocess.run(args, cwd=OUT, check=True)


def build():
    OUT.mkdir(exist_ok=True)
    header = OUT / 'kbd.h'
    if not header.exists():
        with urllib.request.urlopen(SDK, timeout=60) as response:
            header.write_bytes(response.read())
    if sha256(header.read_bytes()).hexdigest() != DIGEST:
        raise ValueError('Unexpected Microsoft kbd.h')
    flags = {0x36:'KBDEXT', 0x37:'KBDMULTIVK', 0x45:'KBDEXT | KBDMULTIVK', 0x46:'KBDMULTIVK'}
    for scan in range(0x47, 0x54):
        if scan not in (0x4a, 0x4e):
            flags[scan] = 'KBDNUMPAD | KBDSPECIAL'
    write('positions.inc', 'static USHORT positions[] = {\n' +
          ''.join(f'T{i:02X} | {flags.get(i, 0)},\n' for i in range(127)) + '};\n')
    functions = [*range(59,69),87,88,*range(100,111),118]
    write('function_names.inc', ''.join(f'{{{sc},L"F{i}"}},\n' for i,sc in enumerate(functions, 1)))
    for name, mapping in mappings():
        rows = []
        for sc, ch in mapping.items():
            ctrl = {26:27, 27:29}.get(sc, 'WCH_NONE')
            rows.append(f'{{T{sc:02X},CAPLOK,{{{ord(ch)},{ord(ch.upper())},{ctrl},WCH_NONE}}}},\n')
        write('letters.inc', ''.join(rows))
        run('zig','cc','-target','x86_64-windows-gnu','-Oz','-fms-extensions','-Wno-invalid-token-paste','-ffreestanding','-fno-stack-protector',
            '-fno-sanitize=all','-I.','-c','../layout.c','-o',name+'.obj')
        resource_flags = ['-DRK_PHONETIC'] if name == 'rkphonru' else []
        run('zig','rc',*resource_flags,'/fo',name+'.res','../layout.rc')
        run('zig','lld-link','/dll','/noentry','/nodefaultlib','/machine:x64','/subsystem:native',
            '/merge:.rdata=.data','/merge:.text=.data','/section:.data,RE',
            '/timestamp:0','/release','/dynamicbase','/nxcompat','/export:KbdLayerDescriptor,@1',
            '/out:'+name+'.dll',name+'.obj',name+'.res')
        print(name, sha256((OUT / (name+'.dll')).read_bytes()).hexdigest())


if __name__ == '__main__':
    build()
