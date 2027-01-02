"""Genera src/Amoleds3orugabasz/fuentes.h (letras suavizadas, 4 bits por pixel).

Uso: python generar_fuentes.py Montserrat.ttf fuentes.h     (necesita Pillow)
Fuente: Montserrat, licencia SIL Open Font License 1.1
https://github.com/google/fonts/tree/main/ofl/montserrat
"""
import sys
from PIL import Image, ImageDraw, ImageFont

TEXTO = ''.join(chr(c) for c in range(32, 127)) + '¡¿°·ÁÉÍÓÚÑáéíóúñ'
CIFRAS = ' %-.:0123456789'
FUENTES = [  # nombre, tamano, grosor, caracteres
    ('F_CHICA', 20, 500, TEXTO),
    ('F_MEDIA', 25, 600, TEXTO),
    ('F_GRANDE', 34, 700, TEXTO),
    ('F_CIFRA', 58, 700, CIFRAS),
    ('F_RELOJ', 84, 700, CIFRAS),
]

ttf, salida = sys.argv[1:3]
out = ['// Generado por herramientas/generar_fuentes.py: no editar a mano.',
       '// Fuente Montserrat, licencia SIL Open Font License 1.1', '#pragma once',
       '#include "lienzo.h"', '']
for nombre, tam, grosor, chars in FUENTES:
    f = ImageFont.truetype(ttf, tam)
    f.set_variation_by_axes([grosor])
    bits, glifos = bytearray(), []
    for ch in sorted(set(chars)):
        x0, y0, x1, y1 = f.getbbox(ch, anchor='ls')
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        if ch == ' ':
            w = h = 0
        glifos.append((ord(ch), len(bits), w, h, x0, y0, round(f.getlength(ch))))
        if not w or not h:
            continue
        im = Image.new('L', (w, h))
        ImageDraw.Draw(im).text((-x0, -y0), ch, font=f, fill=255, anchor='ls')
        px = [(v * 15 + 127) // 255 for v in im.tobytes()]
        if len(px) % 2:
            px.append(0)
        bits += bytes(px[i] << 4 | px[i + 1] for i in range(0, len(px), 2))
    mayus = -f.getbbox('0', anchor='ls')[1]
    out.append(f'static const uint8_t {nombre}_BITS[] = {{')
    out += ['  ' + ','.join(map(str, bits[i:i + 32])) + ',' for i in range(0, len(bits), 32)]
    out.append('};')
    out.append(f'static const Glifo {nombre}_GLIFOS[] = {{')
    out += ['  {%d,%d,%d,%d,%d,%d,%d},' % g for g in glifos]
    out.append('};')
    out.append(f'static const Fuente {nombre} = {{{nombre}_GLIFOS, {len(glifos)}, {nombre}_BITS, {mayus}}};\n')
    print(nombre, len(glifos), 'glifos', len(bits), 'bytes')
open(salida, 'w', encoding='utf-8', newline='\n').write('\n'.join(out))
