"""Create an explicitly derived small fixture without rewriting WK1 records.

Keep original rows1..6 in full, plus C7/D7/J7, the transitive numeric inputs
of the retained N6/O6 formulas. Every non-cell record is copied unchanged.
No header/version, formula tokens, cache, coordinate or label is rewritten.
"""
from pathlib import Path
import hashlib
import struct

root = Path(__file__).resolve().parent
source = root / "KSBASE.WK1"
data = source.read_bytes()
assert hashlib.sha256(data).hexdigest() == "08280f2d38c48f332a011b59f61c0775c747c6f4175de845c7bde0d3ccec5a6a"
assert data[:6] == bytes.fromhex("000002000604")
output = bytearray()
at = 0
kept = []
removed = []
while at < len(data):
    kind, length = struct.unpack_from("<HH", data, at)
    end = at + 4 + length
    assert end <= len(data)
    keep = True
    if 0x0C <= kind <= 0x10:
        assert length >= 5
        col, row = struct.unpack_from("<HH", data, at + 5)
        keep = row <= 5 or (row == 6 and col in (2, 3, 9))
        (kept if keep else removed).append((row, col))
    if keep:
        output.extend(data[at:end])
    at = end
assert len(kept) == 85 and len(removed) == 1165
target = root / "KSSUB.WK1"
target.write_bytes(output)
print(target.name, len(output), hashlib.sha256(output).hexdigest())
