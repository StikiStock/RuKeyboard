"""Optional font regeneration. The Win32 build already includes the resulting file.
Install fonttools, then run python subset.py path/to/MarckScript-Regular.ttf
Original from https://github.com/google/fonts/tree/main/ofl/marckscript
"""
import sys
from pathlib import Path
from fontTools import subset
from fontTools.ttLib import TTFont

font = TTFont(sys.argv[1])
characters = {0x401, 0x451, *range(0x410, 0x450), *map(ord, " !?—-:;«»,.")}
assert characters <= font.getBestCmap().keys()
options = subset.Options()
options.hinting = False
options.layout_features = []
options.name_IDs = [0, 1, 2, 3, 4, 5, 6, 13, 14]
options.notdef_outline = True
sub = subset.Subsetter(options=options)
sub.populate(unicodes=characters)
sub.subset(font)
names = font['name']
for n in list(names.names):
    if n.nameID in (1, 3, 4, 6):
        label = 'RKHand-Regular' if n.nameID == 6 else 'RK Hand'
        names.setName(label, n.nameID, n.platformID, n.platEncID, n.langID)
root = Path(__file__).parent
names.setName((root / 'OFL.txt').read_text(encoding='utf-8'), 13, 3, 1, 0x409)
font.save(root / 'RKHand.ttf')
