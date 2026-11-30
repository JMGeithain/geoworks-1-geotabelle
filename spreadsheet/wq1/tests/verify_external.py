"""Check independently imported WQ1 results without a spreadsheet API dependency.

First import tests/output/*.WQ1 into LibreOffice and export each to XLSX in a
separate output folder, then pass that folder as this script's sole argument.
This deliberately inspects the result of another implementation rather than
parsing our own WQ1 output with our own decoder.
"""
import hashlib
import json
from pathlib import Path
import sys
from zipfile import ZipFile
import xml.etree.ElementTree as ET

NS = {"s": "http://schemas.openxmlformats.org/spreadsheetml/2006/main"}


def imported_cells(filename):
    with ZipFile(filename) as workbook:
        strings = []
        if "xl/sharedStrings.xml" in workbook.namelist():
            root = ET.fromstring(workbook.read("xl/sharedStrings.xml"))
            strings = ["".join(i.itertext()) for i in root.findall("s:si", NS)]
        root = ET.fromstring(workbook.read("xl/worksheets/sheet1.xml"))
    cells = {}
    for cell in root.findall(".//s:c", NS):
        value = cell.findtext("s:v", default="", namespaces=NS)
        if cell.get("t") == "s":
            value = strings[int(value)]
        cells[cell.get("r")] = {
            "type": cell.get("t", "n"),
            "value": value,
            "formula": cell.findtext("s:f", default=None, namespaces=NS),
        }
    return cells


def main():
    folder = Path(sys.argv[1])
    report = {"reader": "LibreOffice WQ1 import, followed by XLSX export", "files": {}}
    expected_counts = {"DEMO": (17, 8), "ROUND1": (71, 15),
                       "ROUND2": (85, 7), "ROUND3": (69, 10), "ROUND4": (103, 16)}
    for name, (count, formulas) in expected_counts.items():
        cells = imported_cells(folder / (name + ".xlsx"))
        formula_count = sum(c["formula"] is not None for c in cells.values())
        assert len(cells) == count, (name, "cell count", len(cells), count)
        assert formula_count == formulas, (name, "formula count", formula_count, formulas)
        fixture = Path(__file__).resolve().parent / "output" / (name + ".WQ1")
        report["files"][name] = {
            "sha256": hashlib.sha256(fixture.read_bytes()).hexdigest(),
            "bytes": fixture.stat().st_size,
            "imported_cells": len(cells),
            "imported_formulas": formula_count,
        }

    demo = imported_cells(folder / "DEMO.xlsx")
    formulas = {
        "B4": ("SUM(B2:B3)", 300.75),
        "B5": ("AVERAGE(B2:B3)", 150.375),
        "B6": ("IF(B4>250,B4*1.1,0)", 330.825),
        "B7": ("AND(TRUE(),NOT(FALSE()))", 1),
        "B8": ("-2^2", -4),
        "B9": ("2^-2", 0.25),
        "B10": ("INT(-2.25)", -3),
        "B11": ("MOD(-7,3)", 2),
    }
    for address, (formula, number) in formulas.items():
        assert demo[address]["formula"] == formula, (address, demo[address])
        assert abs(float(demo[address]["value"]) - number) < 1e-10, (address, demo[address])
    for address, text in {"A1": "Month", "C2": "00123", "C3": "=literal", "C4": "x" * 127}.items():
        assert demo[address]["type"] == "s", (address, demo[address])
        assert demo[address]["value"] == text, (address, demo[address])
    assert float(demo["U21"]["value"]) == 99

    loan = imported_cells(folder / "ROUND1.xlsx")
    assert loan["D32"]["formula"] == "PMT(D25,D26/12,D33)", loan["D32"]
    assert abs(float(loan["D32"]["value"]) - 932.13119) < 1e-8
    assert loan["B41"]["formula"] == "DATE(+D30,D29,1)", loan["B41"]
    assert loan["B42"]["formula"] == "IF(MONTH(B41)<12,DATE(YEAR(B41),MONTH(B41)+1,1),DATE(YEAR(B41)+1,1,1))", loan["B42"]
    report["checks"] = "All expected cell counts, formula counts, DEMO expressions/values/text and LOAN raw PMT/date formulas passed."
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
