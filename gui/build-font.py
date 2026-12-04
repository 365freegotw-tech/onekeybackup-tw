"""Build the renamed static TrueType UI font; fontTools 4.69.1.

Input: https://raw.githubusercontent.com/google/fonts/main/ofl/notosanstc/NotoSansTC%5Bwght%5D.ttf
License: FONT-LICENSE.txt (SIL Open Font License 1.1).
The source SHA256 below pins the input independently of upstream branch changes.
"""
from pathlib import Path
import hashlib, sys
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

source=Path(sys.argv[1])
assert hashlib.sha256(source.read_bytes()).hexdigest()=='864727d210d54f2537bbe23b3a839436c3992af72de9322af5270897246bd44f'
font=TTFont(source,recalcTimestamp=False)
font=instantiateVariableFont(font,{'wght':400},inplace=True)
names={1:'OKBTW UI',3:'OKBTW-UI-Regular',4:'OKBTW UI Regular',6:'OKBTW-UI-Regular',16:'OKBTW UI',17:'Regular'}
for name in font['name'].names:
 if name.nameID in names:name.string=names[name.nameID].encode(name.getEncoding())
font['head'].modified=3879192517
font.recalcTimestamp=False
dest=Path(sys.argv[2]) if len(sys.argv)>2 else Path(__file__).with_name('ui-font.ttf')
font.save(dest)
print(hashlib.sha256(dest.read_bytes()).hexdigest(),dest)
