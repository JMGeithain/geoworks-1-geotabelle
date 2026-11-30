from pathlib import Path
import concurrent.futures, subprocess, json, sys
r=Path(__file__).resolve().parent;s=r/'sysroot';src=r/'source/Tools';out=r/'build-gcc32';out.mkdir(exist_ok=True)
common=['gcc','-m32','-g','-O0','-fcommon','-fgnu89-inline','-Dstrnicmp=strncasecmp','-Dstrnlen_s=strnlen','-fno-builtin','-fno-strict-aliasing','-Uunix','-U__unix','-U__unix__','-D_LINUX','-DO_BINARY=0','-DO_TEXT=0','-DS_IREAD=0400','-DS_IWRITE=0200','-DYYDEBUG=1','-DLEXDEBUG=1','--sysroot='+str(s),'-I'+str(s/'usr/include/x86_64-linux-gnu'),'-I'+str(src/'include'),'-I'+str(src/'utils'),'-I/usr/include','-I/usr/include/x86_64-linux-gnu','-w']
files=[]
for part in ('utils','compat','glue','esp'):
 for p in sorted((src/part).glob('*.c')):
  if part=='esp' and p.stem in ('printobj','printsls'):continue
  files.append(p)
def build(p):
 obj=out/p.parent.name/(p.stem+'.o');obj.parent.mkdir(exist_ok=True)
 x=subprocess.run(common+['-I'+str(p.parent),'-c',str(p),'-o',str(obj)],capture_output=True,text=True)
 obj.with_suffix('.log').write_text(x.stderr+x.stdout)
 return {'source':str(p.relative_to(src)), 'object':str(obj),'returncode':x.returncode,'output':x.stderr+x.stdout}
with concurrent.futures.ThreadPoolExecutor(8) as pool:rows=list(pool.map(build,files))
(out/'compile-results.json').write_text(json.dumps(rows,indent=2))
fails=[x for x in rows if x['returncode']];print('compiled',len(rows),'failed',len(fails))
for x in fails:print(x['source'],x['output'][:1500])
sys.exit(bool(fails))
