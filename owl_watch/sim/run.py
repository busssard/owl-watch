#!/usr/bin/env python3
"""All tests, some side by side. No sound, no browser. Gentle to the computer: the lowest priority and four at a time, JOBS=8 for more.
  python3 sim/run.py                all with -O2
  python3 sim/run.py san            all with the sanitizers for wrong memory and numbers
  python3 sim/run.py san 6 klang    only some: numbers of the parts in sim/test.c, klang, spiele
sim/test_teile.py tests the watch without each part of core/teile.h. Pictures of all pages are in build/*.ppm afterwards."""
import glob, os, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
os.nice(19); ROOT = os.path.join(os.path.dirname(os.path.realpath(__file__)), '..'); os.chdir(ROOT); os.makedirs('build', exist_ok=True)
san = 'san' in sys.argv; want = [x for x in sys.argv[1:] if x != 'san']; tag = 'san' if san else 'o2'
W = '-Wall -Wextra -Wno-misleading-indentation -Wno-sign-compare -Icore'.split(); O = '-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined'.split() if san else ['-O2']
CORE = 'core/gfx.c core/font.c core/inhalt.c -lm'.split()
for a in ([], ['--test', 'build/test_inhalt.bin', 'build/test_alt.bin']): subprocess.run([sys.executable, 'tools/inhalt.py', *a], check=True, stdout=subprocess.DEVNULL)
jobs = [str(i) for i in range(1, 14)] + ['klang', 'spiele']; jobs = [j for j in jobs if not want or j in want]
src = {'klang': 'klang', 'spiele': 'test_spiele'}; bins = sorted({src.get(j, 'test') for j in jobs})


def build(b):
    r = subprocess.run(['gcc', '-std=gnu99', *O, *W, f'sim/{b}.c', *CORE, '-o', f'build/{b}_{tag}'], capture_output=True, text=True); return b, r.returncode, r.stderr


def run(j):
    e = {**os.environ, 'LD_LIBRARY_PATH': ''}; a = []; t = time.time()
    if j == 'klang': e['QUICK'] = '1'
    elif j == 'spiele': a = ['400' if san else '1000']
    else: e['TEIL'] = j
    r = subprocess.run([f'build/{src.get(j, "test")}_{tag}', *a], env=e, capture_output=True, text=True, errors='replace'); open(f'build/log_{tag}_{j}.txt', 'w').write(r.stdout + r.stderr)
    return j, r.returncode, time.time() - t, [l for l in (r.stdout + r.stderr).split('\n') if 'FAIL' in l or 'ERROR' in l or 'runtime error' in l or 'smash' in l][:8]


if not want and not san:
    for f in glob.glob('build/*.ppm'): os.remove(f)
bad = 0
with ThreadPoolExecutor(int(os.environ.get('JOBS', 4))) as pool:
    for b, c, err in pool.map(build, bins):
        if c or err: bad += 1; print(b, 'does not build cleanly:\n', err[:1500])
    if not bad:
        for j, c, t, lines in pool.map(run, jobs):
            print(f'{"ok  " if not c else "FAIL"} {j:7} {t:5.0f} s'); bad += c != 0
            for l in lines: print('       ', l[:260])
print('all tests passed' if not bad else f'{bad} FAILED'); sys.exit(bad > 0)
