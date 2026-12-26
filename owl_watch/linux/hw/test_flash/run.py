#!/usr/bin/env python3
"""Tests of the flash code without a watch:  python3 run.py  [restore | store]

Needs gcc-arm-none-eabi and unicorn (pip install unicorn). Builds everything in a temporary folder, uses a made up flash image,
and never opens a real port. It proves that tool, helper and flash rules fit together, not that the real watch behaves the same."""
import os, shutil, sys, tempfile, time
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.realpath(__file__)))


def main():
    want = sys.argv[1:] or ['restore', 'store']
    if set(want) - {'restore', 'store'}: print(__doc__); return 2
    try: import unicorn                                          # noqa: only to give a clear message
    except ImportError: print('unicorn is missing:  pip install unicorn'); return 2
    if not shutil.which('arm-none-eabi-gcc'): print('The ARM compiler is missing:  apt install gcc-arm-none-eabi'); return 2
    import sim, t_restore, t_store
    total, wrong, t0 = 0, [], time.time()
    with tempfile.TemporaryDirectory(prefix='owl_flash_') as tmp:
        img = sim.image()
        if 'restore' in want: sim.sh(['sh', sim.HW + '/flash_build.sh'], OUT=tmp)
        for part, m in (('restore', t_restore), ('store', t_store)):
            if part not in want: continue
            print(f'{m.__doc__}')
            for name, f in m.cases(tmp, img):
                t, more = time.time(), ''
                try: ok, line, *rest = f(); more = rest[0] if rest else ''
                except Exception as e: ok, line = False, f'{type(e).__name__}: {e}'
                total += 1; print(f'  {"ok  " if ok else "FAIL"}  {name:42s} {time.time() - t:5.1f} s   {line}', flush=True)
                if not ok: wrong.append(name); more and print('        ' + more.strip().replace('\n', '\n        '))
    print(f'\n{total - len(wrong)} of {total} cases passed in {time.time() - t0:.0f} s.' + (f' FAILED: {", ".join(wrong)}' if wrong else ''))
    return 1 if wrong else 0


if __name__ == '__main__': sys.exit(main())
