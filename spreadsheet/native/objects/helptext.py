#!/usr/bin/env python3
"""Text and formatting runs for a real GeoWorks 1 help window: a
GenTextDisplay with a character attribute array, character runs, a
paragraph attribute array and paragraph runs, laid out as in
"Nacht der Amateure" (AMATEUR.GEO). Taken over from GeoZeit
(JMGeithain/geoworks-1-geozeit) and Zeichensatz Tabelle.

Input lines (UTF-8): "H " heading, "T " text, "B " bullet, "C " continuation
of a bullet or text, "S " highlighted line, empty = paragraph end, "#" comment.
The text object wraps the lines itself."""
import os
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
BERKELEY = 0x0202
BLACK, BLUE = 0, 1
# element offsets in the char array (6 + 18 * index)
E_BODY, E_TITLE, E_HEAD, E_HIGH = 0x60, 0x2a, 0x3c, 0x4e
ELEMS = [  # (offset, size, colour)
    (0x06, 12, BLACK), (0x18, 12, BLACK), (0x2a, 18, BLUE), (0x3c, 14, BLUE),
    (0x4e, 12, BLUE), (0x60, 12, BLACK), (0x72, 12, BLACK)]
P_TITLE, P_HEAD, P_TEXT, P_SHORT, P_BULLET = 0x13, 0x0d, 0x0f, 0x11, 0x12


def build(source, title, chunk_cel, chunk_pel):
    """Return dict txt/crun/cel/prun/pel of chunk payloads."""
    paras = [(P_TITLE, E_TITLE, title)]
    cur = None
    for line in open(source, encoding='utf-8'):
        line = line.rstrip('\n')
        if line.startswith('#'):
            continue
        if not line.strip():
            if cur:
                paras.append(cur)
            cur = None
            continue
        k, t = line[0], line[2:].strip()
        if k in 'HS':
            if cur:
                paras.append(cur)
            cur = None
            paras.append((P_HEAD, E_HEAD, t) if k == 'H' else (P_SHORT, E_HIGH, t))
        elif k == 'B':
            if cur:
                paras.append(cur)
            cur = (P_BULLET, E_BODY, '•\t' + t)
        elif k in 'CT':
            if cur and (k == 'C' or cur[0] == P_TEXT):
                cur = (cur[0], cur[1], cur[2] + ' ' + t)
            else:
                if cur:
                    paras.append(cur)
                cur = (P_TEXT, E_BODY, t)
        else:
            raise ValueError('bad help line: ' + line)
    if cur:
        paras.append(cur)
    text = b''
    crun, prun, refc = [], [], {}
    for pid, ce, t in paras:
        pos = len(text)
        prun.append((pos, pid))
        if not crun or crun[-1][1] != ce:
            crun.append((pos, ce))
            refc[ce] = refc.get(ce, 0) + 1
        text += t.encode('mac_roman') + b'\r'
    text = text[:-1] + b'\0'

    def runs(chunk, items):
        return (struct.pack('<5H', chunk, 0, 0, 0, 0) +
                b''.join(struct.pack('<HH', p, k) for p, k in items) +
                struct.pack('<HH', 0x8000, 0))

    cel = struct.pack('<3H', len(ELEMS), 0x3c, 0)
    for off, size, col in ELEMS:
        cel += struct.pack('<HHHBHBBB6x', max(refc.get(off, 0), 1), 0, BERKELEY, 0, size, 0, col, 0x60)
    pel = bytes.fromhex(open(os.path.join(HERE, 'help_para_elems.hex')).read().strip())
    return {'txt': text, 'crun': runs(chunk_cel, crun), 'cel': cel,
            'prun': runs(chunk_pel, prun), 'pel': pel, 'paragraphs': len(paras)}
