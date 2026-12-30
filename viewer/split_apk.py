"""Build matching base and per-environment APKs from a signed 0.31 build."""
import argparse
from pathlib import Path
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parent
SDK = ROOT.parent / 'sdk'
TOOLS = SDK / 'android-15'


def run(tool, *args):
    subprocess.run([TOOLS / tool, *args], check=True)


def build(source, output, only, replacements):
    output.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(source) as apk, tempfile.TemporaryDirectory() as work:
        tmp = Path(work)
        scenes = {p.split('/')[2] for p in apk.namelist() if p.startswith('assets/maps/')}
        groups = {name: [] for name in ['base', *sorted(scenes)]}
        for entry in apk.infolist():
            path = entry.filename
            if path.startswith('META-INF/'):
                continue
            parts = path.split('/')
            scene = parts[2] if len(parts) > 3 and parts[:2] in (
                ['assets', 'scene'], ['assets', 'maps']) else None
            groups[scene if scene in scenes else 'base'].append(entry)
        if only and only not in groups:
            raise ValueError(only)
        selected = [e for name, entries in groups.items() if not only or name == only for e in entries]
        unknown = set(replacements) - {e.filename for e in selected}
        if unknown:
            raise ValueError(f'Not in selected APK: {unknown}')
        for name, entries in groups.items():
            if only and only != name:
                continue
            raw = tmp / 'raw.apk'
            if name != 'base':
                manifest = tmp / 'AndroidManifest.xml'
                manifest.write_text(
                    '<manifest xmlns:android="http://schemas.android.com/apk/res/android" '
                    f'package="local.pico.horizon.vulkan" split="scene.{name}" android:versionCode="31">'
                    '<application android:hasCode="false"/></manifest>')
                run('aapt2', 'link', '-I', SDK / 'android-35/android.jar', '--manifest', manifest,
                    '-o', tmp / 'manifest.apk')
            with zipfile.ZipFile(raw, 'w') as target:
                if name != 'base':
                    with zipfile.ZipFile(tmp / 'manifest.apk') as m:
                        target.writestr('AndroidManifest.xml', m.read('AndroidManifest.xml'))
                for entry in entries:
                    data = (ROOT / entry.filename).read_bytes() if entry.filename in replacements else apk.read(entry)
                    target.writestr(entry.filename, data, entry.compress_type)
            aligned = tmp / 'aligned.apk'
            run('zipalign', '-f', '-P', '16', '4', raw, aligned)
            dest = output / f'{name}.apk'
            run('apksigner', 'sign', '--ks', ROOT / 'local.jks', '--ks-pass', 'pass:android',
                '--out', dest, aligned)
            run('apksigner', 'verify', dest)
            with zipfile.ZipFile(dest) as result:
                for entry in entries:
                    if entry.filename in replacements:
                        if result.read(entry.filename) != (ROOT / entry.filename).read_bytes():
                            raise ValueError(entry.filename)
                    elif result.getinfo(entry.filename).CRC != entry.CRC:
                        raise ValueError(entry.filename)
            print(name, dest.stat().st_size, flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--only')
    parser.add_argument('--replace', nargs='+', default=[], help='Updated viewer-relative APK entries')
    args = parser.parse_args()
    build(args.source, args.output, args.only, args.replace)
