"""Builds the plugin and assembles the release:

    python make_release.py             # build + assemble
    python make_release.py --no-build  # reuse build\\MenuSongs.asi

Output: dist\\SRTT-MenuSongs_v<version>\\ and dist\\SRTT-MenuSongs_v<version>.zip
(version from VERSION in src\\MenuSongs.cpp).
"""
import os
import re
import shutil
import subprocess
import sys
import zipfile

ROOT = os.path.dirname(os.path.abspath(__file__))


def version():
    src = open(os.path.join(ROOT, 'src', 'MenuSongs.cpp'), encoding='utf-8').read()
    return re.search(r'#define VERSION "([^"]+)"', src).group(1)


def main():
    ver = version()
    asi = os.path.join(ROOT, 'build', 'MenuSongs.asi')
    if '--no-build' not in sys.argv:
        subprocess.check_call(['cmd', '/c', os.path.join(ROOT, 'build.bat')], cwd=ROOT)
    if not os.path.exists(asi):
        raise SystemExit('build\\MenuSongs.asi missing -- run build.bat')

    name = f'SRTT-MenuSongs_v{ver}'
    out = os.path.join(ROOT, 'dist', name)
    if os.path.exists(out):
        shutil.rmtree(out)
    os.makedirs(os.path.join(out, 'game_folder'))

    def put(src, dst):
        shutil.copyfile(os.path.join(ROOT, src), os.path.join(out, dst))

    for f in ['README.md', 'CHANGELOG.md']:
        put(f, f)
    put('LICENSE', 'LICENSE.txt')
    put(asi, os.path.join('game_folder', 'MenuSongs.asi'))

    zpath = out + '.zip'
    with zipfile.ZipFile(zpath, 'w', zipfile.ZIP_DEFLATED) as z:
        for root, dirs, files in os.walk(out):
            dirs.sort()
            for f in sorted(files):
                full = os.path.join(root, f)
                z.write(full, os.path.join(name, os.path.relpath(full, out)))
    print(f'release: {out}\nzip:     {zpath} ({os.path.getsize(zpath) // 1024} KB)')


if __name__ == '__main__':
    main()
