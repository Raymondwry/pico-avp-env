"""Generate a signed-in-APK index and optionally export content for the scene-data branch."""
import argparse, hashlib, zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parent
def generate(packs,output=None):
    lines=[]
    for key in 'Starfish Jellyfish Beluga Hippo Ibis Jaguar Lobster Mole Moose'.split():
        path=packs/f'Horizon-{key}.zip'
        with zipfile.ZipFile(path) as z:
            size=sum(i.file_size for i in z.infolist())
            assert f'assets/scene/{key}/scene.json' in z.namelist()
            night=int(f'assets/maps/{key}/Night.ktx' in z.namelist())
        fields=[key,str(size),str(night)]
        with path.open('rb') as f:
            while chunk:=f.read(48*1024*1024):
                digest=hashlib.sha256(chunk).hexdigest()
                fields.append(str(len(chunk))+':'+digest)
                if output:
                    dest=output/'v1'/key/digest
                    dest.parent.mkdir(exist_ok=True,parents=True)
                    dest.write_bytes(chunk)
        lines.append(' '.join(fields))
    return '\n'.join(lines)+'\n'
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--packs',type=Path,default=ROOT/'v35/packs')
    p.add_argument('--export',type=Path)
    p.add_argument('--index',type=Path,default=ROOT/'assets/catalog.txt')
    a=p.parse_args()
    a.index.write_text(generate(a.packs,a.export))
