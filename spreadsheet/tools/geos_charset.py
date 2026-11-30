#!/usr/bin/env python3
"""Replace non-ASCII characters in C sources by octal escapes in the GEOS 1.x
character set (upper half = Mac Roman). Run after editing German texts in
UTF-8; the result compiles identically on the host and with Watcom C/16."""
import sys
for path in sys.argv[1:]:
    text = open(path, encoding='utf-8').read()
    out = []
    for ch in text:
        if ord(ch) < 128:
            out.append(ch)
            continue
        code = ch.encode('mac_roman')[0]
        out.append('\\%03o' % code)
    new = ''.join(out)
    if new != text:
        open(path, 'w', encoding='ascii').write(new)
        print('converted', path)
