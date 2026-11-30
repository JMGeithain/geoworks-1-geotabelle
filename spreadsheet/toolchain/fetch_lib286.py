from pathlib import Path
import tarfile,urllib.request,json
r=Path(__file__).resolve().parent
j=json.loads((r/'watcom-release.json').read_text())
a=next(x for x in j['assets'] if x['name']=='ow-snapshot.tar.gz')
out=r/'watcom286';out.mkdir(exist_ok=True)
count=0;total=0
with urllib.request.urlopen(a['browser_download_url'],timeout=60) as resp:
 with tarfile.open(fileobj=resp,mode='r|gz') as tf:
  for m in tf:
   name=m.name.lstrip('./')
   # Snapshot prefix may be 'watcom/' or absent.
   parts=Path(name).parts
   if 'lib286' not in parts:continue
   rel=Path(*parts[parts.index('lib286'):])
   if '..' in rel.parts:raise ValueError('unsafe archive path')
   if not m.isfile():continue
   p=out/rel;p.parent.mkdir(parents=True,exist_ok=True)
   p.write_bytes(tf.extractfile(m).read());count+=1;total+=m.size
print(json.dumps({'files':count,'bytes':total,'root':str(out),'source':a['browser_download_url']}))
