#!/usr/bin/env python3
"""Package the tested enhanced native release, preserving the0.1 download."""
from pathlib import Path
import hashlib
import json
import shutil
import subprocess
import sys
import zipfile

ROOT=Path(__file__).resolve().parents[1]
SHEET=ROOT/'spreadsheet'
OUT=ROOT/'output'
NAME='GeoSheet-PCGEOS1-v02'
STAGE=OUT/NAME

def copy(src,dest):
    src=ROOT/src
    dest=STAGE/dest
    dest.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(src,dest)

def source(src):
    copy(src,Path('source')/src)

def main():
    app=SHEET/'native/GEOSHEET.GEO'
    digest=hashlib.sha256(app.read_bytes()).hexdigest()
    runtime=json.loads((SHEET/'v02-runtime-validation.json').read_text())
    assert runtime['application_sha256']==digest, 'Runtime report must identify the final geode'
    assert runtime.get('release_ready') is True, 'Native acceptance must pass before release packaging'
    bridge=json.loads((SHEET/'toolchain/native-bridge-validation.json').read_text())
    assert bridge['native_geode_sha256']==digest, 'Bridge report must identify the final geode'
    if STAGE.exists(): shutil.rmtree(STAGE)
    STAGE.mkdir(parents=True)
    for name in ['README.txt','RUNNING.txt','VALIDATION.txt','LICENSE.txt','DEVELOPMENT-v02.md','v02-runtime-validation.json']:
        copy(Path('spreadsheet')/name,name)
    copy(Path('spreadsheet/native/GEOSHEET.GEO'),'application/GEOSHEET.GEO')
    copy(Path('spreadsheet/native/GEOSHEET.json'),'application/GEOSHEET.json')
    for name in ['DEMO.GSS','SHOWCASE.GSS','README.txt']:
        copy(Path('spreadsheet/examples')/name,Path('examples')/name)
    copy(Path('spreadsheet/wq1/examples/DEMO.WQ1'),'examples/DEMO.WQ1')
    copy(Path('spreadsheet/wq1/tests/wk1-fixtures/KSSUB.WK1'),'examples/KSSUB.WK1')
    for name in ['BUDGET.EPS','BALANCE.EPS','BUDGET.WQ1','LOAN.WQ1']:
        copy(Path('pm-backport/target-original/GWSVGA/DOCUMENT/QUATTRO')/name,Path('examples')/name)
    for name in ['EDITED48.GSS','EDITED48.WQ1']:
        copy(Path('spreadsheet/runtime/accepted-features48/GWSVGA/DOCUMENT')/name,Path('validation-output')/name)
    copy(Path('spreadsheet/validation-output-README.txt'),'validation-output/README.txt')

    suffixes={'.c','.h','.py','.md','.txt','.json','.inc'}
    for directory in ['engine','app','chart','viewer','wq1','examples']:
        for path in sorted((SHEET/directory).rglob('*')):
            if path.is_file() and '__pycache__' not in path.parts and 'references' not in path.relative_to(SHEET/directory).parts and (
                path.suffix in suffixes or path.name=='Makefile' or
                ('wk1-fixtures' in path.parts and path.suffix.lower()=='.wk1')):
                source(path.relative_to(ROOT))
    for path in ['spreadsheet/examples/DEMO.GSS','spreadsheet/examples/SHOWCASE.GSS','spreadsheet/wq1/examples/DEMO.WQ1']:
        source(Path(path))
    for path in sorted((SHEET/'upstream/geocalc').rglob('*')):
        if path.is_file() and '__pycache__' not in path.parts: source(path.relative_to(ROOT))
    for path in sorted((SHEET/'native/objects').rglob('*')):
        if path.is_file() and '__pycache__' not in path.parts and path.suffix in {'.py','.md'}:
            source(path.relative_to(ROOT))
    for directory in ['document-process-scaffold','icon-proposal']:
        for path in sorted((SHEET/'native/objects'/directory).iterdir()):
            if path.suffix in {'.bin','.json'}: source(path.relative_to(ROOT))
    for name in ['build_native_scaffold.py','build_bridge.py','bridge.asm.in','audit_native_boundaries.py','BUILD.txt','GEOSHEET.json']:
        source(Path('spreadsheet/native')/name)
    for path in sorted((SHEET/'native/readonly-dialog-audit').iterdir()):
        if path.is_file() and path.suffix in {'.txt','.md','.json'}:
            source(path.relative_to(ROOT))
    for name in ['README.txt','LICENSE.txt','DEVELOPMENT-v02.md','package_v02.py','validation-output-README.txt']:
        source(Path('spreadsheet')/name)
    source(Path('spreadsheet/baseline-v01/BASELINE.json'))
    for path in sorted((SHEET/'viewer-research').iterdir()):
        if path.suffix in {'.py','.md','.txt','.json'}: source(path.relative_to(ROOT))
    for name in ['prepare_runtime.py','run_headless.py','VIEWER-FEATURE-MATRIX.md','VIEWER-INVENTORY.json','V02-RUNTIME-RESULTS.md','V02-INVESTIGATION.md','FEATURES48-RESULTS.json','FEATURES48-RESULTS.md']:
        source(Path('spreadsheet/runtime')/name)
    feature_report=json.loads((SHEET/'runtime/FEATURES48-RESULTS.json').read_text())
    for row in feature_report['action_transcripts']:
        path=Path(row['path'])
        assert hashlib.sha256((ROOT/path).read_bytes()).hexdigest()==row['sha256'], 'Feature action evidence changed'
        source(path)
    for row in runtime['reproduction']:
        path=Path(row['path'])
        assert hashlib.sha256((ROOT/path).read_bytes()).hexdigest()==row['sha256'], 'Native reproduction evidence changed'
        source(path)
    for row in json.loads((SHEET/'toolchain/source-package-manifest.json').read_text())['files']:
        source(Path(row['path']))
    source(Path('spreadsheet/toolchain/source-package-manifest.json'))
    c_manifest=SHEET/'toolchain/app-resources/c-resources.json'
    source(c_manifest.relative_to(ROOT))
    for row in json.loads(c_manifest.read_text())['resources']:
        source(Path('spreadsheet/toolchain/app-resources')/('resource-%s.bin'%row['resource']))
    for name in ['WORLD/EXTRAS/BOUNCE.GEO','WORLD/NOTEPAD.GEO','WORLD/VIEWER.GEO']:
        source(Path('pm-backport/target-original/GWSVGA')/name)
    source(Path('pm-backport/native-binary/inspect_geodes.py'))
    copy(Path('spreadsheet/toolchain/licenses/OpenWatcom.txt'),'licenses/OpenWatcom.txt')
    copy(Path('spreadsheet/upstream/geocalc/originals/LICENSE.txt'),'licenses/PCGEOS-Apache-2.0.txt')
    copy(Path('spreadsheet/upstream/geocalc/NOTICE.txt'),'licenses/GeoCalc-NOTICE.txt')

    ready=STAGE/'ready-to-run'
    subprocess.run([sys.executable,str(SHEET/'runtime/prepare_runtime.py'),str(app),str(ready),'--startup','GeoManager'],check=True)
    for name in ['DEMO.GSS','SHOWCASE.GSS']:
        shutil.copy2(SHEET/'examples'/name,ready/'GWSVGA/DOCUMENT'/name)
    shutil.copy2(SHEET/'wq1/examples/DEMO.WQ1',ready/'GWSVGA/DOCUMENT/DEMO.WQ1')
    shutil.copy2(SHEET/'wq1/tests/wk1-fixtures/KSSUB.WK1',ready/'GWSVGA/DOCUMENT/KSSUB.WK1')
    # Prepared profile contains only the supplied runtime and the tested geode.
    ini=(ready/'GWSVGA/GEOS.INI').read_bytes()
    assert b'\r\n' in ini and b'\n' not in ini.replace(b'\r\n',b'')
    shots=json.loads((SHEET/'release-screenshots-v02.json').read_text())
    for row in shots:
        assert hashlib.sha256((ROOT/row['source']).read_bytes()).hexdigest()==row['sha256'], 'Screenshot evidence changed'
        copy(Path(row['source']),Path('screenshots')/row['name'])
    (STAGE/'screenshots/README.json').write_text(json.dumps(shots,indent=2)+'\n')
    manifest=[]
    for path in sorted(STAGE.rglob('*')):
        if path.is_file(): manifest.append({'path':str(path.relative_to(STAGE)),'bytes':path.stat().st_size,'sha256':hashlib.sha256(path.read_bytes()).hexdigest()})
    (STAGE/'SHA256-MANIFEST.json').write_text(json.dumps(manifest,indent=2)+'\n')
    archive=OUT/(NAME+'.zip')
    with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for path in sorted(STAGE.rglob('*')):
            if path.is_file(): z.write(path,path.relative_to(OUT))
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        assert z.read(NAME+'/application/GEOSHEET.GEO')==app.read_bytes()
    print(json.dumps({'file':str(archive),'bytes':archive.stat().st_size,'sha256':hashlib.sha256(archive.read_bytes()).hexdigest(),'application_sha256':digest,'manifest_files':len(manifest)},indent=2))

if __name__=='__main__': main()
