#!/usr/bin/env python3
"""Copy the pinned PC/GEOS originals used by the GeoSheet source port.

Reads only the selected git checkout; never changes its checkout or remotes.
"""
from pathlib import Path
import hashlib
import json
import subprocess
import sys

COMMIT = 'caa9b436a7e870ca405c68c0a1ac1091f929f2a1'
URL = 'https://github.com/bluewaysw/pcgeos'
SOURCES = [
    'LICENSE.txt', 'README.md',
    'Appl/GeoCalc/UI/uiEdit.ui', 'Appl/GeoCalc/UI/uiTool.ui',
    'Appl/GeoCalc/UI/uiFormat.ui',
    'Appl/GeoCalc/UI/uiGeoCalcEditBar.asm',
    'Appl/GeoCalc/Art/mkrSmallGeoCalc.ui',
    'Appl/GeoCalc/Art/mkrGeoCalc.ui',
    'Appl/GeoCalc/Art/mkrSSTool.ui',
    'Library/Spreadsheet/Spreadsheet/spreadsheetPaste.asm',
    'Library/Spreadsheet/Spreadsheet/spreadsheetCutCopy.asm',
    'Library/Spreadsheet/Spreadsheet/spreadsheetMethodStyle.asm',
    'Library/Spreadsheet/Spreadsheet/spreadsheetRowColumn.asm',
    'Library/Spreadsheet/UI/uiWidth.asm',
    'Library/Spreadsheet/UI/uiEditBar.asm',
    'Library/Parse/parseEval.asm', 'Library/Parse/parseScanner.asm',
    'Library/Parse/parseFormat.asm',
    'Library/Chart/Series/seriesColumn.asm',
    'Library/Chart/Series/seriesLine.asm',
    'Library/Chart/Series/seriesArea.asm',
    'Library/Chart/Series/seriesPie.asm',
    'Library/Chart/Series/seriesScatter.asm',
]
SOURCES += ['Library/Spreadsheet/Art/mkr%s.ui' % name for name in (
    'Column', 'Bar', 'Line', 'Area', 'Pie', 'Scatter', 'SortAscend',
    'SortDescend', 'Recalc', 'InsertRow', 'InsertColumn', 'DeleteRow',
    'DeleteColumn', 'Numeric', 'Alphabetic', 'Backspace')]


def extract(checkout, output):
    records = []
    for name in SOURCES:
        data = subprocess.check_output(['git', '-C', str(checkout),
                                        'show', COMMIT + ':' + name])
        target = output / 'originals' / name
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
        records.append({'path': name, 'bytes': len(data),
                        'sha256': hashlib.sha256(data).hexdigest(),
                        'git_blob': subprocess.check_output(
                            ['git', '-C', str(checkout), 'rev-parse',
                             COMMIT + ':' + name], text=True).strip()})
    report = {'repository': URL, 'commit': COMMIT,
              'license': 'Apache-2.0; original copyright headers retained',
              'files_are_unmodified': True, 'files': records}
    (output / 'UPSTREAM-MANIFEST.json').write_text(
        json.dumps(report, indent=2) + '\n')
    print('Extracted %d pinned source/asset files.' % len(records))


if __name__ == '__main__':
    if len(sys.argv) != 2:
        raise SystemExit('Usage: extract_upstream.py /path/to/pcgeos')
    extract(Path(sys.argv[1]), Path(__file__).resolve().parent)
