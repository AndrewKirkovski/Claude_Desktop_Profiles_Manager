"""Emit the legacy design schema. Run from repository root."""
from pathlib import Path
pages = [
("Canvas", """shape|Shape|0|Square/Squircle/Circle/Hexagon/Octagon/Diamond/Shield/Transparent
radius|Corners|24|0|100
fill|Fill|0|Solid/Linear/Radial/Conic
base|Base|0x2559ee|hex
end|Second|0x612aba|hex
angle|Angle|35|0|360
border|Border|0|0|12
edge|Edge|0xffffff|hex"""),
("Texture", """pattern|Pattern|0|Plain/Stripes/Dots/Grid/Split/Checks
pitch|Spacing|18|6|50
alpha|Opacity|35|0|100
slope|Direction|45|0|360
glass|Glass|0|0|100
bevel|Bevel|0|0|100
shade|Inner shadow|0|0|100
glow|Glow|0|0|100"""),
("Symbol", """style|Style|0|Original/Solid/Outline/Duotone/Gradient/Cutout
ink|Ink|0xffffff|hex
ink2|Second ink|0x89eaff|hex
size|Scale|78|30|120
turn|Rotate|0|0|360
x|Horizontal|0|-50|50
y|Vertical|0|-50|50
center|Center|0|Solid/Hollow/Letter/Image"""),
("Rays", """rays|Count|12|4|24
weight|Width|48|12|95
variation|Variation|20|0|90
round|Roundness|35|0|100
morph|Regularity|50|0|100
twist|Spiral|0|-180|180
gap|Shatter|0|0|60
pulse|Pulse|0|0|80"""),
("Effects", """group|Color group|1|1|8
rainbow|Rainbow|0|Off/On
hue|Hue start|22|0|360
range|Hue span|300|0|360
sat|Saturation|75|0|100
outline|Outline|0|0|8
shadow|Shadow|0|0|100
depth|Extrusion|0|0|14"""),
("Advanced", """echo|Echoes|0|0|4
dx|Echo X|5|-20|20
dy|Echo Y|5|-20|20
fade|Echo opacity|30|0|100
pixel|Pixel grid|0|Off/12/16/20/24/32/48/64
sectors|Sectors|1|1|16
space|Sector gap|12|0|60
phase|Sector angle|0|0|360"""),
("Identity", """mark|Overlay|0|None/Badge/Ribbon/Stripe/Bottom bar/Split/Watermark/Cutout/Center/Orbit/Stack
badge|Badge shape|0|Rounded/Circle/Square/Diamond
accent|Accent|0xff6533|hex
extent|Mark size|38|10|85
mx|Position X|78|0|100
my|Position Y|78|0|100
rim|Mark border|3|0|10
material|Content|0|Letter/Image/Blank"""),
("Details", """letter|Initial|0|letter
label|Letter color|0xffffff|hex
tilt|Mark angle|45|0|360
balance|Split point|50|0|100
arc|Orbit arc|245|20|360
strength|Mark opacity|100|0|100
hub|Center size|24|8|55
stroke|Stroke color|0x15162b|hex""")]
ids=[]; rows=[]
for page,group in pages:
    assert len(group.splitlines())==8
    for line in group.splitlines():
        key,title,default,kind,*rest=line.split('|')
        ids.append('D_'+key.upper())
        opts=''
        if kind in ('hex','letter'):
            lo,hi,typ=0,0xffffff if kind=='hex' else 65535,kind.upper()
        elif rest:
            lo,hi,typ=int(kind),int(rest[0]),'INT'
        else:
            lo,hi,typ=0,len(kind.split('/'))-1,'ENUM'
            opts=kind.replace('/',r'\0" L"')
        rows.append(f'    {{ "{key}", L"{title}", {default}, {lo}, {hi}, PARAM_{typ}, L"{opts}" }},')
assert len(ids)==64
Path('src/design.h').write_text('#pragma once\n'+'enum {\n'+''.join('    '+i+',\n' for i in ids)+'''    D_COUNT
};
typedef struct { int v[D_COUNT]; ULONGLONG locks; } Design;
typedef struct { const char *key; const WCHAR *title; int initial, low, high, kind; const WCHAR *choices; } Parameter;
enum { PARAM_INT, PARAM_HEX, PARAM_ENUM, PARAM_LETTER };
extern const Parameter g_spec[D_COUNT];
extern const WCHAR *const g_pages[8];
''')
Path('src/parameters.inc').write_text('const WCHAR *const g_pages[8] = {'+', '.join('L"'+p+'"' for p,_ in pages)+'};\nconst Parameter g_spec[D_COUNT] = {\n'+'\n'.join(rows)+'\n};\n')
