#!/usr/bin/env python3
"""Builds the watch without each part of core/teile.h, and without all of them, and lets sim/test_teile.c walk through it. No warnings, no errors of the sanitizers.
  python3 sim/test_teile.py [HOEREN ...]"""
import os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
os.nice(19); ROOT = os.path.join(os.path.dirname(os.path.realpath(__file__)), '..')
ALL = re.findall(r'#ifndef MIT_(\w+)\n', open(os.path.join(ROOT, 'core/teile.h')).read())
CC = 'gcc -std=c99 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wextra -Wno-misleading-indentation -Wno-sign-compare -Icore'.split()


def one(job):
    name, off = job
    with tempfile.TemporaryDirectory() as d:
        r = subprocess.run([*CC, *[f'-DMIT_{x}=0' for x in off], 'sim/test_teile.c', 'core/gfx.c', 'core/font.c', 'core/inhalt.c', '-lm', '-o', d + '/t'], cwd=ROOT, capture_output=True, text=True)
        if r.returncode or r.stderr: return name, False, r.stderr[:600]
        r = subprocess.run([d + '/t'], cwd=ROOT, capture_output=True, text=True, env={**os.environ, 'LD_LIBRARY_PATH': ''}); return name, not r.returncode, (r.stdout + r.stderr)[:900].strip()


jobs = [('ohne ' + x, [x]) for x in ALL if not sys.argv[1:] or x in sys.argv[1:]] + ([] if sys.argv[1:] else [('mit allem', []), ('ohne alles', ALL), ('nur das Wichtigste', [x for x in ALL if x not in ('TELEFON', 'WECKER')])])
with ThreadPoolExecutor(int(os.environ.get('JOBS', 4))) as pool: res = list(pool.map(one, jobs))
for n, ok, t in res: print('ok  ' if ok else 'FAIL', n + ':', t)
sys.exit(not all(ok for _, ok, _ in res))
