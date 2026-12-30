"""Build a standalone Lite APK from the split base without changing Full."""
import argparse
import copy
import hashlib
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import zipfile
import zlib

BUILTIN = ('Wolf', 'Yak')
DOWNLOAD = ('Starfish', 'Jellyfish', 'Beluga', 'Hippo', 'Ibis', 'Jaguar',
            'Lobster', 'Mole', 'Moose')
ROOT = Path(__file__).resolve().parent


def release_dex(data):
    # This distribution's signed base already has the native scene installer
    # and progress UI. Keep its DEX string offsets and all method bodies intact.
    old = b'https://github.com/Raymondwry/pico-horizon-releases/releases/download/v0.32/'
    new = b'https://github.com:443/Raymondwry/pico-avp-env/releases/download/v0.33-lite/'
    if len(old) != len(new) or data.count(old) != 2 or not data.startswith(b'dex\n'):
        raise ValueError('Expected the v0.32 scene downloader base')
    data = bytearray(data.replace(old, new))
    data[12:32] = hashlib.sha1(data[32:]).digest()
    struct.pack_into('<I', data, 8, zlib.adler32(data[12:]))
    return data


def assemble(base, packs, raw):
    with zipfile.ZipFile(base) as src, zipfile.ZipFile(raw, 'w') as out:
        if any(n.startswith('assets/maps/') for n in src.namelist()):
            raise ValueError('Use the base, not a merged APK')
        for item in src.infolist():
            if item.filename.startswith('META-INF/'):
                continue
            data = src.read(item)
            if item.filename == 'classes.dex':
                data = release_dex(data)
            out.writestr(copy.copy(item), data)
        for key in BUILTIN + DOWNLOAD:
            with zipfile.ZipFile(packs / f'Horizon-{key}.zip') as pack:
                required = {f'assets/scene/{key}/scene.json',
                            f'assets/maps/{key}/{"Day" if key == "Starfish" else "Sky"}.ktx'}
                if key != 'Jellyfish':
                    required.add(f'assets/maps/{key}/Night.ktx')
                if not required.issubset(pack.namelist()):
                    raise ValueError(f'Incomplete scene: {key}')
                for item in pack.infolist():
                    name = item.filename
                    if not name.startswith((f'assets/scene/{key}/', f'assets/maps/{key}/')) or '..' in name:
                        raise ValueError(name)
                    if key in BUILTIN:
                        with pack.open(item) as reader, out.open(name, 'w') as writer:
                            shutil.copyfileobj(reader, writer, 1024 * 1024)
                if key in DOWNLOAD and pack.testzip() is not None:
                    raise ValueError(f'Bad CRC: {key}')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('base', type=Path)
    parser.add_argument('--packs', type=Path, default=ROOT / 'v35/packs')
    args = parser.parse_args()
    sdk = ROOT.parent / 'sdk/android-15'
    output = ROOT / 'v35/Horizon-Lite.apk'
    with tempfile.TemporaryDirectory(dir=output.parent) as folder:
        raw, aligned, signed = (Path(folder) / f'{s}.apk' for s in ('raw', 'aligned', 'signed'))
        assemble(args.base, args.packs, raw)
        subprocess.run([sdk / 'zipalign', '-P', '16', '4', raw, aligned], check=True)
        subprocess.run([sdk / 'apksigner', 'sign', '--ks', ROOT / 'local.jks',
                        '--ks-pass', 'env:HORIZON_KS_PASS', '--out', signed, aligned], check=True)
        subprocess.run([sdk / 'apksigner', 'verify', signed], check=True)
        subprocess.run([sdk / 'zipalign', '-c', '-P', '16', '4', signed], check=True)
        subprocess.run([sdk / 'dexdump', '-c', signed], check=True)
        signed.replace(output)
    print(output, output.stat().st_size)


if __name__ == '__main__':
    main()
