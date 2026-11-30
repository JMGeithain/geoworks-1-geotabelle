from pathlib import Path
import subprocess, sys
r=Path(__file__).resolve().parent;s=r/'sysroot';out=r/'build-gcc32';(r/'bin').mkdir(exist_ok=True)
common=['gcc','-m32','-no-pie','-static-libgcc','--sysroot='+str(s),'-B'+str(s/'usr/lib32')+'/', '-B'+str(s/'usr/lib/gcc/x86_64-linux-gnu/13/32')+'/', '-L'+str(s/'usr/lib32'),'-Wl,--dynamic-linker=/lib32/ld-linux.so.2']
utils=sorted((out/'utils').glob('*.o'));compat=sorted((out/'compat').glob('*.o'))
failed = False
for app in ('glue','esp'):
 useutils=[p for p in utils if not(app=='esp' and p.stem=='malErr')]
 cmd=common+[str(p) for p in useutils+compat+sorted((out/app).glob('*.o'))]+['-lm','-o',str(r/'bin'/app)]
 x=subprocess.run(cmd,capture_output=True,text=True);(out/(app+'-link.log')).write_text(x.stderr+x.stdout);print(app,'link',x.returncode,x.stderr[:4500])
 failed = failed or bool(x.returncode)
 if x.returncode==0:
  try:
   x=subprocess.run([str(r.parent.parent/'pm-backport/toolchain-research/qemu-i386-static'),'-L',str(s),str(r/'bin'/app)],capture_output=True,text=True,timeout=10);print('smoke',x.returncode,x.stdout[:1000],x.stderr[:1500]);(out/(app+'-smoke.log')).write_text(x.stdout+x.stderr)
  except subprocess.TimeoutExpired:print('smoke timed out')
sys.exit(failed)
