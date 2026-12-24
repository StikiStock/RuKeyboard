"""Create a CI-only previous product for exercising the upgrade transaction."""
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[1] / 'native'
out = root / 'out'
old = (root / 'RuBind.wxs').read_text(encoding='utf8')
old = old.replace('8EE65D27-535F-4F60-960B-2D81D3986A01', 'B528F8B3-7F57-4DE8-81FA-22E186A794C0')
old = old.replace('1.0.0', '0.9.0').replace('Russian (RuBind Standard)', 'Russian (RuBind previous fixture)')
(out / 'previous.wxs').write_text(old, encoding='utf8')
subprocess.run(['wixl','-a','x64','-o','previous.msi','previous.wxs'],cwd=out,check=True)
