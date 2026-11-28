"""Packt Lumen 8 (HTML) gzip-komprimiert in eine C-Header-Datei für die Rack-Firmware.
Aufruf: python3 tools/make_page_h.py app/lumen8.html firmware/lumen8_rack/lumen8_page.h"""
import gzip, sys

src, dst = sys.argv[1], sys.argv[2]
raw = open(src, 'rb').read()
gz = gzip.compress(raw, 9, mtime=0)
rows = [','.join(str(b) for b in gz[i:i + 24]) for i in range(0, len(gz), 24)]
with open(dst, 'w') as f:
    f.write('// Lumen 8, gzip-komprimiert. Automatisch erzeugt von tools/make_page_h.py, bitte nicht von Hand ändern.\n')
    f.write(f'// Original: {len(raw)} Bytes, komprimiert: {len(gz)} Bytes\n#pragma once\n#include <Arduino.h>\n')
    f.write('const uint8_t LUMEN_PAGE_GZ[] PROGMEM = {\n' + ',\n'.join(rows) + '\n};\n')
    f.write('const size_t LUMEN_PAGE_GZ_LEN = sizeof(LUMEN_PAGE_GZ);\n')
print(f'{dst}: {len(raw)} → {len(gz)} Bytes')
