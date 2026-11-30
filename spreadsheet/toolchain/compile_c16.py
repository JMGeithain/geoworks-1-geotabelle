from pathlib import Path
import subprocess,os,sys,json
r=Path(__file__).resolve().parent;work=r.parent.parent;watcom=work/'pm-backport/toolchain-research/watcom';qemu=work/'pm-backport/toolchain-research/qemu-i386-static'
out=r/'app-objects';out.mkdir(exist_ok=True)
env=dict(os.environ,WATCOM=str(watcom),INCLUDE=str(watcom/'h'))
files=[Path(x).resolve() for x in sys.argv[1:]]
rows=[]
for p in files:
 obj=out/(p.parent.name+'-'+p.stem+'.obj')
 cmd=[str(qemu),str(watcom/'binl/wcc'),'-zq','-ml','-zu','-ecc','-fpc','-s','-os','-dSHEET_NO_LIBM','-dSHEET_MAX_EVAL_DEPTH=12','-dSHEET_MAX_PARSE_DEPTH=16','-fo='+str(obj),str(p)]
 x=subprocess.run(cmd,env=env,capture_output=True,text=True);obj.with_suffix('.log').write_text(x.stdout+x.stderr);print(str(p.relative_to(work)),x.returncode,x.stdout+x.stderr)
 rows.append({'source':str(p),'object':str(obj),'returncode':x.returncode,'command':cmd})
(out/'compile-results.json').write_text(json.dumps(rows,indent=2)+'\n')
if any(x['returncode'] for x in rows):sys.exit(1)
