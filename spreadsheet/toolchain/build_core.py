#!/usr/bin/env python3
"""Rebuild the current native spreadsheet C resources, without a DOS CRT."""
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
WORKSPACE = ROOT.parent.parent
SOURCES = [
    'spreadsheet/engine/sheet.c', 'spreadsheet/engine/sheet_edit.c', 'spreadsheet/wq1/wq1.c',
    'spreadsheet/wq1/wq1_formula.c', 'spreadsheet/chart/chart.c',
    'spreadsheet/chart/chart_sheet.c', 'spreadsheet/app/native_file.c',
    'spreadsheet/app/app.c', 'spreadsheet/app/app_edit.c', 'spreadsheet/viewer/eps.c',
    'spreadsheet/app/locale_de.c', 'spreadsheet/app/info_de.c',
]

def main():
    subprocess.run([sys.executable, str(ROOT / 'compile_c16.py')] + SOURCES,
                   cwd=WORKSPACE, check=True)
    subprocess.run([sys.executable, str(ROOT / 'link_c16.py')],
                   cwd=WORKSPACE, check=True)
    subprocess.run([sys.executable, str(ROOT / 'mz_to_geos.py'),
                    str(ROOT / 'app-objects/sheet-core.exe'),
                    str(ROOT / 'app-objects/sheet-core.map'),
                    str(ROOT / 'app-resources')], cwd=WORKSPACE, check=True)


if __name__ == '__main__':
    main()
