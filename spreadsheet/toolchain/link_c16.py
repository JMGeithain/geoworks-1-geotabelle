from pathlib import Path
import subprocess,sys,json
from build_core import SOURCES
r=Path(__file__).resolve().parent;work=r.parent.parent;out=r/'app-objects';rt=r/'c16-runtime'
entry=sys.argv[1] if len(sys.argv)>1 else '_app_init'
s=['format dos','option quiet','option nodefaultlibs','option packcode=60000','option start='+entry,'option map='+str(out/'sheet-core.map'),'name '+str(out/'sheet-core.exe')]
app_objects=[out/(Path(source).parent.name+'-'+Path(source).stem+'.obj') for source in SOURCES]
if len(set(app_objects)) != len(app_objects):
 raise SystemExit('Native source modules must have unique object filenames.')
for p in app_objects:
 if not p.is_file(): raise SystemExit('Missing compiled native module: '+str(p))
s+=['file '+str(p) for p in sorted(app_objects)]
objects=[rt/x for x in ['fdmath.obj','memset.obj','minimal.obj']]+[rt/x['object'] for x in json.loads((rt/'selected-members.json').read_text())]
s+=['file '+str(p) for p in objects]
(out/'sheet-core.lnk').write_text('\n'.join(s)+'\n')
x=subprocess.run([str(work/'pm-backport/toolchain-research/qemu-i386-static'),str(work/'pm-backport/toolchain-research/watcom/binl/wlink'),'@'+str(out/'sheet-core.lnk')],capture_output=True,text=True)
(out/'sheet-core-link.log').write_text(x.stdout+x.stderr);print(x.stdout+x.stderr);sys.exit(x.returncode)
