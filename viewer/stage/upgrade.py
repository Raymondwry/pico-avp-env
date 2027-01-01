"""Preserve the bundled environments before replacing Stage 650."""
import argparse
from pathlib import Path
import re
import subprocess
import zipfile

PACKAGE = 'local.pico.horizon.stage56'
DIGEST = '179842b03307f263f7646485ff1380bd29dde2cd0c77e19e2105e12a57c24089'
BACKUP = f'/sdcard/Android/data/{PACKAGE}/files/stage650.backup'


def adb(*args):
    return subprocess.check_output(['adb', *args], text=True).strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('apk', type=Path)
    apk = parser.parse_args().apk
    info = adb('shell', 'dumpsys', 'package', PACKAGE)
    match = re.search(r'versionCode=(\d+)', info)
    if not match or int(match[1]) < 650:
        raise SystemExit('无法识别旧版，已停止升级')
    if int(match[1]) == 650:
        with zipfile.ZipFile(apk) as z:
            if not any(DIGEST.encode() in z.read(n) for n in z.namelist()
                       if re.fullmatch(r'classes\d*\.dex', n)):
                raise SystemExit('目标 APK 未包含迁移功能')
        source = adb('shell', 'pm', 'path', PACKAGE).splitlines()[0].split(':', 1)[1]
        if adb('shell', 'sha256sum', source).split()[0] != DIGEST:
            raise SystemExit('未知 650 构建，已停止升级')
        free = int(adb('shell', 'df', '-k', '/data').splitlines()[-1].split()[3])
        if free < 9 * 1024**2:
            raise SystemExit('请预留 9 GiB 空间')
        adb('shell', 'mkdir', '-p', BACKUP.rsplit('/', 1)[0])
        if adb('shell', 'if [ -e '+BACKUP+' ]; then echo found; fi') != 'found':
            adb('shell', 'cp', source, BACKUP+'.partial')
            if adb('shell', 'sha256sum', BACKUP+'.partial').split()[0] != DIGEST:
                raise SystemExit('备份不完整，未更新')
            adb('shell', 'mv', BACKUP+'.partial', BACKUP)
        if adb('shell', 'sha256sum', BACKUP).split()[0] != DIGEST:
            raise SystemExit('备份校验失败，未更新')
    print(adb('install', '-r', str(apk.resolve())))
    print(adb('shell', 'am', 'start', '-n', PACKAGE+'/local.pico.horizon.HorizonStage'))


if __name__ == '__main__':
    main()
