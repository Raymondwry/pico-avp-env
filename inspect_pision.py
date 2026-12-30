from pathlib import Path
import subprocess, sys, re, zipfile
def adb(*args):
    return subprocess.check_output(['platform-tools/adb',*args],text=True).strip()
packages=adb('shell','pm','list','packages').replace('package:','').splitlines()
matches=[p for p in packages if 'pision' in p.lower()]
if len(sys.argv)>1:
    matches=[sys.argv[1]]
if len(matches)!=1 or matches[0] not in packages:
    sys.exit('Check package name: '+str(matches))
p=matches[0]
out=Path('source')/p
out.mkdir(parents=True,exist_ok=True)
with (out/'inventory.tsv').open('w') as report:
    for line in adb('shell','pm','path',p).splitlines():
        remote=line.split(':',1)[1]
        dest=out/Path(remote).name
        adb('pull',remote,str(dest))
        with zipfile.ZipFile(dest) as apk:
            for f in sorted(apk.infolist(),key=lambda x:-x.file_size):
                print(dest.name,f.file_size,f.filename,sep='\t',file=report)
print(out)
