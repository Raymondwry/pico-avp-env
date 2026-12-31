"""Build the single on-demand distribution from a renderer base and local packs."""
import argparse, os, shutil, subprocess, tempfile, zipfile
from pathlib import Path
from horizon_parts import generate

ROOT=Path(__file__).resolve().parent
SDK=ROOT.parent/'sdk'
TOOLS=SDK/'android-15'
ANDROID=SDK/'android-35/android.jar'
BUILTIN=('Wolf','Yak')

def run(*args):
    subprocess.run(args,check=True,cwd=ROOT)

def build(base,packs,output,package):
    os.environ['JAVA_HOME']=str(SDK/'amazon-corretto-17.jdk/Contents/Home')
    os.environ['PATH']=os.environ['JAVA_HOME']+'/bin:'+str(TOOLS)+':'+os.environ['PATH']
    with tempfile.TemporaryDirectory(dir=ROOT) as tmp:
        work=Path(tmp)
        classes=work/'classes'
        classes.mkdir()
        run('javac','--release','8','-classpath',ANDROID,'-d',classes,*ROOT.glob('*.java'))
        run('d8','--lib',ANDROID,'--min-api','29','--output',work,*classes.rglob('*.class'))
        run('aapt2','compile','--dir','res','-o',work/'compiled.zip')
        raw,aligned,signed=(work/f'{name}.apk' for name in ('raw','aligned','signed'))
        run('aapt2','link','--manifest','AndroidManifest.xml','--rename-manifest-package',package,
            '-I',ANDROID,'-o',raw,work/'compiled.zip')
        with zipfile.ZipFile(raw,'a') as out,zipfile.ZipFile(base) as src:
            out.write(work/'classes.dex','classes.dex')
            out.writestr('assets/catalog.txt',generate(packs))
            for item in src.infolist():
                name=item.filename
                if not name.startswith(('assets/','lib/')) or name.startswith(('assets/maps/','assets/scene/','assets/catalog.txt')):
                    continue
                out.writestr(name,src.read(item))
            for key in BUILTIN:
                with zipfile.ZipFile(packs/f'Horizon-{key}.zip') as pack:
                    for item in pack.infolist():
                        if not item.filename.startswith((f'assets/maps/{key}/',f'assets/scene/{key}/')):raise ValueError(item.filename)
                        with pack.open(item) as reader,out.open(item.filename,'w') as writer:
                            shutil.copyfileobj(reader,writer,1024*1024)
        run('zipalign','-P','16','4',raw,aligned)
        run('apksigner','sign','--ks',ROOT/'local.jks','--ks-pass','env:HORIZON_KS_PASS','--out',signed,aligned)
        run('apksigner','verify',signed)
        run('zipalign','-c','-P','16','4',signed)
        signed.replace(output)
    print(output,output.stat().st_size)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('base',type=Path)
    p.add_argument('--packs',type=Path,default=ROOT/'v35/packs')
    p.add_argument('--output',type=Path,default=ROOT/'Horizon.apk')
    p.add_argument('--package',default='local.pico.horizon.vulkan')
    a=p.parse_args()
    build(a.base,a.packs,a.output,a.package)
