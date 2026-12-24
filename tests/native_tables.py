"""Read the actual PE images without loading or running native code."""
import struct
import sys
import unicodedata
from pathlib import Path
import pefile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'native'))
from build import OUT, mappings


def verify(name, expected):
    pe = pefile.PE(str(OUT / (name + '.dll')))
    opt = pe.OPTIONAL_HEADER
    assert pe.FILE_HEADER.Machine == 0x8664 and opt.Subsystem == 1
    assert opt.CheckSum and pe.verify_checksum() and not opt.AddressOfEntryPoint
    assert all(not opt.DATA_DIRECTORY[i].Size for i in [1,9,12,13])
    assert opt.DATA_DIRECTORY[5].Size
    assert [sec.Name.rstrip(b'\0') for sec in pe.sections] == [b'.data',b'.rsrc',b'.reloc']
    assert not pe.sections[1].Characteristics & 0xA0000000
    assert pe.VS_FIXEDFILEINFO[0].FileVersionLS == 0x10000
    strings = next(r for r in pe.DIRECTORY_ENTRY_RESOURCE.entries if r.id == 6)
    block = next(b for b in strings.directory.entries if b.id == 1000//16+1)
    title = block.directory.entries[0].data
    offset = title.struct.OffsetToData
    for _ in range(1000 % 16):
        offset += 2+pe.get_word_at_rva(offset)*2
    name_text = pe.get_data(offset+2,pe.get_word_at_rva(offset)*2).decode('utf-16le')
    assert name_text == 'Russian (RuBind %s)' % ('Phonetic' if name == 'rkphonru' else 'Standard')
    assert pe.sections[0].Characteristics & 0xE0000000 == 0x60000000
    export, = pe.DIRECTORY_ENTRY_EXPORT.symbols
    assert (export.name, export.ordinal) == (b'KbdLayerDescriptor',1)
    # Pinned x64 compiler emits lea rax,[rip+disp32] followed by ret.
    opcode, offset, ret = struct.unpack('<3siB', pe.get_data(export.address,8))
    assert opcode == b'\x48\x8d\x05' and ret == 195
    base = opt.ImageBase
    table = base + export.address + 7 + offset

    def read(ptr, fmt):
        return struct.unpack('<'+fmt,pe.get_data(ptr-base,struct.calcsize('<'+fmt)))

    mods, tables, dead, names, extnames, accents, scans, count, e0, e1, flags = read(table,'7QB7x2QI')
    assert not dead and not accents and flags == 65536 and count == 127
    assert read(mods+8,'H4B') == (3,0,1,2,3)
    assert read(read(mods,'Q')[0],'8B') == (16,1,17,2,18,4,0,0)
    vk = read(scans, '127H')
    assert vk[42] == 0xa0 and vk[54] == 0x1a1 and vk[43] == 0xdc
    extended = dict(read(e0+i*4,'BxH') for i in range(39))
    assert all(extended[s] == 0x100+v for s,v in [(29,163),(56,165),(75,37),(91,91),(28,13)])
    assert read(e1,'BxH') == (29,19)
    chars = {}
    for i in range(2):
        address, n, size = read(tables+i*16,'QBB')
        assert size == 2+2*n
        for line in range(100):
            key, attr, *vals = read(address + size*line, f'BB{n}H')
            if not key:
                break
            assert key not in chars
            chars[key] = (attr, vals)
        else:
            raise ValueError('Missing terminator')
    assert read(tables+32,'Q') == (0,)

    def translate(scan, shift=False, caps=False):
        attr, values = chars[vk[scan]]
        return chr(values[shift ^ (caps and bool(attr & 1))])

    assert ''.join(chr(vk[s]) for s in expected if 65 <= vk[s] <= 90) == 'QWERTYUIOPASDFGHJKLZXCVBNM'
    for s, letter in expected.items():
        for shift in (False,True):
            for caps in (False,True):
                assert translate(s,shift,caps) == (letter.upper() if shift ^ caps else letter)
    for s, pair in {53:'.,',43:'\u0301|',2:'1!',5:'4;',7:'6?',8:'7:',14:'\b\b',57:'  '}.items():
        for shift in (False,True):
            for caps in (False,True):
                assert translate(s,shift,caps) == pair[shift]
    assert translate(17) + translate(47) == ('вж' if name=='rkphonru' else 'цм')
    for word in ('молоко́','у́тро','язы́к','за́мок','замо́к','Ё́','А́́'):
        scans_by_letter = {v:k for k,v in expected.items()} | {'\u0301':43}
        actual = ''.join(translate(scans_by_letter[ch.lower()],ch.isupper()) for ch in word)
        assert actual == word
        for form in ('NFC','NFD'):
            assert unicodedata.normalize(form,actual) == unicodedata.normalize(form,word)
    print(name, 'passed binary ABI, 132 letter/case combinations, punctuation and stress')


if __name__ == '__main__':
    for layout in mappings():
        verify(*layout)
