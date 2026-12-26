#!/usr/bin/env python3
"""How many bytes does each part need in the program inside the original software? Builds like stock/build.sh, once with everything and once without each part
of core/teile.h. The numbers are what the program gets smaller, so what two parts share is not counted for either. Needs gcc-arm-none-eabi.

  python3 tools/groessen.py                    all parts
  python3 tools/groessen.py HOEREN FARBCODE    only these, and all of these together"""
import os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
os.nice(19); ROOT = os.path.join(os.path.dirname(os.path.realpath(__file__)), '..'); CORE = os.path.join(ROOT, 'core'); STOCK = os.path.join(ROOT, 'stock')
sh = open(os.path.join(STOCK, 'build.sh')).read(); ROOM = sum(int(x, 16) for x in re.search(r'program \{len\(code\)\} of \{0x([0-9A-F]+)\} and \{len\(more\)\} of \{0x([0-9A-F]+)\}', sh).groups())      # the program lies in two rooms
OFF = re.search(r'OFF="([^"]*)"', sh)[1].split()      # build.sh leaves these out: they are measured by putting them in
CC = 'arm-none-eabi-gcc'; F = [x for x in re.search(r'F="([^"]*)"', sh)[1].split() if '$' not in x and x not in ('-Wall', '-Wextra')] + ['-w', '-I' + CORE]


def size(flags):
    """program and memory in bytes"""
    flags = flags + [f'-DMIT_{n}=0' for n in OFF if not any(f'MIT_{n}=' in x for x in flags)]
    with tempfile.TemporaryDirectory() as o:
        run = lambda *a: subprocess.run(a, check=True, cwd=STOCK)
        for f, more in (('owl', []), ('font', []), ('inhalt', []), ('gfx', ['-O2'])): run(CC, *F, *more, *flags, '-c', f'{CORE}/{f}.c', '-o', f'{o}/{f}.o')
        open(f'{o}/port_.c', 'w').write(open('port.c' if os.getcwd() == STOCK else f'{STOCK}/port.c').read().replace('../core/owl.h', 'owl.h'))
        run(CC, *F, *flags, '-I.', '-c', f'{o}/port_.c', '-o', f'{o}/port.o')
        run(CC, *F, '-nostdlib', '-nostartfiles', '-Wl,-T,port.ld', '-Wl,--no-check-sections,--noinhibit-exec', *[f'{o}/{x}.o' for x in ('port', 'owl', 'gfx', 'font', 'inhalt')], '-lgcc', '-o', f'{o}/owl.elf')
        s = {l.split()[0]: int(l.split()[1]) for l in subprocess.run(['arm-none-eabi-size', '-A', f'{o}/owl.elf'], capture_output=True, text=True, check=True).stdout.split('\n') if len(l.split()) == 3 and l[0] == '.'}
        return s['.code'] + s['.more'], s['.bss'] + s['.data']


def main(names):
    every = re.findall(r'#ifndef MIT_(\w+)\n#define MIT_\w+ 1 *(?:/\* (.*?) \*/)?', open(os.path.join(CORE, 'teile.h')).read()); text = dict(every)
    for n in names:
        if n not in text: sys.exit(f'No part {n}. There are: ' + ' '.join(text))
    todo = names or [n for n, _ in every]
    with ThreadPoolExecutor(int(os.environ.get('JOBS', 4))) as pool:
        full, *less = pool.map(size, [[]] + [[f'-DMIT_{n}={int(n in OFF)}'] for n in todo] + [[f'-DMIT_{n}=0' for n in todo]])
    print(f'as stock/build.sh makes it: {full[0]} of {ROOM} bytes, {(ROOM - full[0]) / 1024:.1f} KB left')
    for n, s in sorted(zip(todo, less), key=lambda q: -abs(full[0] - q[1][0])): print(f'{abs(full[0] - s[0]):7} {n:10} {text[n]}' + ('  (not in here now)' if n in OFF else ''))
    print(f'{full[0] - less[-1][0]:7} all of these together, then {less[-1][0]} are left')


if __name__ == '__main__': main(sys.argv[1:])
