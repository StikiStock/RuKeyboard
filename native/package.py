"""Build the data-only MSI on Debian 13. Only the build machine needs msitools."""
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import uuid
import olefile
from build import OUT, ROOT, LAYOUTS, run


def table(name):
    data = subprocess.check_output(['msiinfo','export','RuBind.msi',name],cwd=OUT,text=True)
    lines = data.splitlines()
    return [dict(zip(lines[0].split('\t'), row.split('\t'))) for row in lines[3:]]


def normalize(path):
    # wixl generates a random package code and wall-clock summary dates.
    # Derive the package code from the authoring input and actual DLLs instead.
    seed = (ROOT / 'RuBind.wxs').read_bytes().replace(b'\r\n',b'\n')
    seed += b''.join((OUT / (n+'.dll')).read_bytes() for n in LAYOUTS)
    code = uuid.uuid5(uuid.NAMESPACE_URL, 'RuBind/1/'+hashlib.sha256(seed).hexdigest())
    with olefile.OleFileIO(str(path),write_mode=True) as db:
        name = '\x05SummaryInformation'
        buf = bytearray(db.openstream(name).read())
        pos, = struct.unpack_from('<I',buf,44)
        count, = struct.unpack_from('<I',buf,pos+4)
        offsets = dict(struct.iter_unpack('<II',buf[pos+8:pos+8+8*count]))
        at = pos + offsets[9]
        assert struct.unpack_from('<II',buf,at) == (30,39)
        buf[at+8:at+46] = ('{'+str(code).upper()+'}').encode('ascii')
        for field in (12,13):
            struct.pack_into('<Q',buf,pos+offsets[field]+4,133485408000000000)
        db.write_stream(name,bytes(buf))


def package():
    os.environ['TZ'] = 'UTC'
    shutil.copyfile(ROOT / 'RuBind.wxs', OUT / 'RuBind.wxs')
    dlls = [n+'.dll' for n in LAYOUTS]
    for dll in dlls:
        os.utime(OUT / dll, (1704067200,)*2)
    msi = 'RuBind.msi'
    (OUT / msi).unlink(missing_ok=True)
    run('wixl','-a','x64','-o',msi,'RuBind.wxs')
    # Preserve the launch gate across the Windows Installer client/service boundary.
    run('msibuild',msi,'-q',"UPDATE `Property` SET `Value` = 'RKCHECKED;RKOLDER;RKNEWER' "
        "WHERE `Property` = 'SecureCustomProperties'")
    normalize(OUT / msi)
    assert not table('CustomAction') and not table('Binary')
    assert all(c['Directory_']=='System64Folder' and c['Attributes']=='256' for c in table('Component'))
    assert {row['FileName'] for row in table('File')} == set(dlls)
    reg = table('Registry')
    assert len(reg)==8 and all(r['Root']=='2' for r in reg)
    for i, dll in enumerate(dlls,1):
        key = 'SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts\\A7B%d0419' % i
        values = {r['Name']:r['Value'] for r in reg if r['Key'].rstrip('\\') == key}
        assert values['Layout Display Name']==rf'#%@%SystemRoot%\system32\{dll},-1000'
        assert values['Layout File']==dll and values['Layout Id']=='07b%d'%i
    sequence = {r['Action']:int(r['Sequence']) for r in table('InstallExecuteSequence')}
    assert sequence['InstallInitialize'] < sequence['RemoveExistingProducts'] < sequence['InstallFiles']
    assert 'RKCHECKED' in table('LaunchCondition')[0]['Condition']
    with tempfile.TemporaryDirectory() as d:
        run('msiextract','-C',d,msi)
        files = {f.name:f.read_bytes() for f in Path(d).rglob('*') if f.is_file()}
        assert files == {f:(OUT/f).read_bytes() for f in dlls}
    pins = [hashlib.sha256((OUT/f).read_bytes()).digest() for f in [msi]+dlls]
    (OUT/'pins.h').write_text('static const BYTE pins[3][32] = {\n' +
        ''.join('    {'+','.join(map(str,p))+'},\n' for p in pins)+'};\n',encoding='ascii')
    print(msi, pins[0].hex())


if __name__ == '__main__':
    package()
