#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""A new version travels as OUR parts only. The finished image is made on the computer of the owner, from these parts and the backup of the own watch: an image contains the
software of the maker, so it is never published, sent or fetched. The app itself has no way into the internet, the file comes on a stick, by mail or from a download.

  python3 app/update.py pack VERSION FILE.owl       after stock/build.sh: our parts from build/stock into one file. VERSION like mvp8
  python3 app/update.py build FILE.owl              checks the file and makes backup/images/VERSION_home.bin. The app does the same

In the file: the four parts of the program, their list of names, the list of steps (stock/image.json) and sums. NOT in it: the content packet, because it can hold names and
numbers. The one of this computer is taken (linux/bin/inhalt.bin), without one the watch asks the questions that are built into the program."""
import hashlib, json, os, re, subprocess, sys, tempfile, time, zipfile
HERE = os.path.dirname(os.path.realpath(__file__)); ROOT = os.path.dirname(HERE)
PARTS = ('owl_gate.bin', 'owl_code.bin', 'owl_more.bin', 'owl_data.bin', 'owl.nm', 'image.json'); MOST = 2_000_000
VERSION = re.compile(r'[a-z][a-z0-9_]{1,24}'); SEC, ROM, FILES, SIZE = 0x1000, 0xA000, 0x3D5000, 0x400000


class Refused(Exception): pass


def rank(name):
    """which version is newer: v1_1_home.bin is 1.1 and comes after every mvp. linux/installer has the same rule"""
    m = re.match(r'v(\d+)(?:_(\d+))?(?=_|\.|$)', name)
    if m: return 1, int(m[1]), int(m[2] or 0)
    m = re.match(r'mvp(\d+)', name); return 0, int(m[1]) if m else 0, 0


def pack(version, to):
    if not VERSION.fullmatch(version): raise Refused('Der Name der Version darf nur kleine Buchstaben, Ziffern und _ haben.')
    data = {n: open(os.path.join(ROOT, 'stock' if n == 'image.json' else 'build/stock', n), 'rb').read() for n in PARTS}
    info = {'kind': 'owl-parts', 'version': version, 'made': time.strftime('%Y-%m-%d'), 'sha256': {n: hashlib.sha256(d).hexdigest() for n, d in data.items()}}
    with zipfile.ZipFile(to, 'w', zipfile.ZIP_DEFLATED) as z:
        z.writestr('parts.json', json.dumps(info, indent=1))
        for n, d in data.items(): z.writestr(n, d)
    return info


def look(path):
    """(info, parts) of such a file, after all sums were checked"""
    try:
        with zipfile.ZipFile(path) as z:
            if sorted(z.namelist()) != sorted((*PARTS, 'parts.json')) or any(i.file_size > MOST for i in z.infolist()): raise Refused('Das ist keine Datei mit einer neuen Version.')
            info = json.loads(z.read('parts.json')); data = {n: z.read(n) for n in PARTS}
    except (OSError, zipfile.BadZipFile, ValueError, KeyError) as e: raise Refused(f'Die Datei lässt sich nicht lesen: {e}')
    if info.get('kind') != 'owl-parts' or not VERSION.fullmatch(str(info.get('version'))): raise Refused('Das ist keine Datei mit einer neuen Version.')
    if any(hashlib.sha256(d).hexdigest() != info['sha256'].get(n) for n, d in data.items()): raise Refused('Die Datei ist beschädigt, eine Prüfsumme stimmt nicht.')
    return info, data


def build(path, top):
    """the image for this computer. Gives its name. stock/patch.py keeps its rules, afterwards everything is looked at once more"""
    info, data = look(path); name = info['version'] + '_home.bin'; out = os.path.join(top, 'backup/images', name); backup = os.path.join(top, 'backup/firmware_original.bin')
    if os.path.exists(out): raise Refused(f'{info["version"]} gibt es hier schon.')
    if not os.path.exists(backup): raise Refused('Die Sicherung der eigenen Uhr fehlt (backup/firmware_original.bin). Ohne sie lässt sich nichts bauen.')
    with tempfile.TemporaryDirectory(dir=os.path.join(top, 'backup')) as t:
        os.makedirs(t + '/stock'); os.makedirs(t + '/build/stock'); own = os.path.join(ROOT, 'linux/bin/inhalt.bin')
        for n, d in data.items(): open(t + ('/stock/' if n == 'image.json' else '/build/stock/') + n, 'wb').write(d)
        open(t + '/build/stock/inhalt.bin', 'wb').write(open(own, 'rb').read() if os.path.exists(own) else bytes(16))
        r = subprocess.run([sys.executable, os.path.join(ROOT, 'stock/patch.py'), 'build', backup, t + '/stock/image.json', '-o', t + '/' + name], capture_output=True, text=True, env={**os.environ, 'PYTHONDONTWRITEBYTECODE': '1'})
        if r.returncode: raise Refused('Die neue Version passt nicht zur Sicherung dieser Uhr: ' + (r.stderr or r.stdout).strip()[-300:])
        c = subprocess.run([sys.executable, os.path.join(ROOT, 'stock/check_safe.py'), t + '/' + name], capture_output=True, text=True)
        if c.returncode or 'BAD' in c.stdout: raise Refused('In dieser Version sind unerwünschte Funktionen des Originals noch an. Sie wird nicht angenommen.')
        new, old = open(t + '/' + name, 'rb').read(), open(backup, 'rb').read()
        if len(new) != SIZE or new[:ROM] != old[:ROM] or new[FILES:] != old[FILES:]: raise Refused('Die neue Version würde einen geschützten Bereich ändern. Sie wird nicht angenommen.')
        os.chmod(t + '/' + name, 0o400); os.rename(t + '/' + name + '.sha256', out + '.sha256') if os.path.exists(t + '/' + name + '.sha256') else open(out + '.sha256', 'w').write(hashlib.sha256(new).hexdigest() + f'  {name}\n'); os.rename(t + '/' + name, out)
    return name


if __name__ == '__main__':
    a = sys.argv[1:]
    try:
        if len(a) == 3 and a[0] == 'pack': print(json.dumps(pack(a[1], a[2]), indent=1))
        elif len(a) == 2 and a[0] == 'build':
            sys.path.insert(0, HERE); from client import project; print(build(a[1], project()))
        else: print(__doc__); sys.exit(1)
    except Refused as e: sys.exit(f'Abgelehnt: {e}')
