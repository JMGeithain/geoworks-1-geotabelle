#!/bin/sh
# Rebuild GeoTabelle (GEOTAB.GEO) from this workspace. See spreadsheet/LIESMICH-BAUEN.txt.
set -eu
cd "$(dirname "$0")"
python3 spreadsheet/toolchain/build_core.py >/dev/null
python3 spreadsheet/native/objects/build_icon_proposal.py >/dev/null
python3 spreadsheet/native/objects/build_document_scaffold.py pm-backport/target-original/GWSVGA \
    spreadsheet/native/objects/document-process-scaffold --controller-resource 13 --toolbar >/dev/null
python3 spreadsheet/native/objects/validate_object_scaffold.py spreadsheet/native/objects/document-process-scaffold \
    --report spreadsheet/native/objects/document-process-scaffold/static-validation.json >/dev/null
python3 spreadsheet/native/build_bridge.py >/dev/null
python3 spreadsheet/toolchain/build_host_tests.py
echo "Gebaut: spreadsheet/native/GEOTAB.GEO"
