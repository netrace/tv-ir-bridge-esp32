#!/usr/bin/env bash
# Builds the screen previews: tools/preview/out/screens.png
# Needs g++, python3 with Pillow and qrcode, and the PlatformIO libraries
# (run "pio run" once so .pio/libdeps exists).
set -euo pipefail
cd "$(dirname "$0")"
ROOT=../..
LIBS=$(ls -d $ROOT/.pio/libdeps/*/ | head -1)
GFX="$LIBS/Adafruit GFX Library/src"
mkdir -p out build
g++ -std=c++17 -O1 -w -DARDUINO=100 -Ishim -I"$GFX" -I"$LIBS/HomeSpan/src" -I$ROOT/src \
  preview.cpp $ROOT/src/screens.cpp "$GFX/Adafruit_GFX.cpp" -o build/preview
./build/preview payload > build/payload.txt
python3 - <<'PY'
import qrcode
p = open('build/payload.txt').read().strip()
q = qrcode.QRCode(error_correction=qrcode.constants.ERROR_CORRECT_M, border=0)
q.add_data(p); q.make(fit=True)
open('build/qr.txt', 'w').write('\n'.join(''.join('1' if v else '0' for v in row) for row in q.get_matrix()))
PY
rm -f out/*.pbm
./build/preview build/qr.txt out
python3 - <<'PY'
import glob, os
from PIL import Image, ImageDraw, ImageFont
CAPTIONS = {
    '01_avvio': 'Avvio', '02_wifi_setup': 'Configurazione WiFi', '03_wifi_connessione': 'Connessione WiFi',
    '04_abbinamento_casa': 'Abbinamento a Casa', '05_tv_da_configurare': 'TV da configurare',
    '06_spento': 'Amplificatore spento', '07_autorizza_tv': 'Autorizzazione sulla TV', '08_volume': 'Volume della TV',
    '09_volume_max': 'Volume massimo', '10_muto': 'Muto', '11_acceso_da_casa': 'Acceso da Casa',
    '12_wifi_perso': 'WiFi perso'}
def font(size):
    for f in ['/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', '/System/Library/Fonts/Helvetica.ttc', 'C:/Windows/Fonts/arial.ttf']:
        if os.path.exists(f):
            return ImageFont.truetype(f, size)
    return ImageFont.load_default()
files = sorted(glob.glob('out/*.pbm'))
scale, pad, label = 2, 28, 40
cols = 4
rows = (len(files) + cols - 1) // cols
cell = 200 * scale
sheet = Image.new('RGB', (cols * (cell + pad) + pad, rows * (cell + pad + label) + pad), (238, 236, 230))
d = ImageDraw.Draw(sheet)
f = font(22)
for i, path in enumerate(files):
    name = os.path.basename(path)[:-4]
    img = Image.open(path).convert('L').resize((cell, cell), Image.NEAREST)
    x = pad + (i % cols) * (cell + pad)
    y = pad + (i // cols) * (cell + pad + label)
    d.text((x, y + 6), CAPTIONS.get(name, name), fill=(50, 50, 50), font=f)
    paper = Image.merge('RGB', [img.point(lambda v: 34 if v < 128 else 244)] * 3)
    sheet.paste(paper, (x, y + label))
    d.rectangle([x - 1, y + label - 1, x + cell, y + label + cell], outline=(150, 150, 145))
    img.save(path[:-4] + '.png')
sheet.save('out/screens.png', optimize=True)
print('out/screens.png')
PY
