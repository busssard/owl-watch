#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Asks the C compiler where drawings, notes and memos lie in the saved block of the watch (Save in core/owl.c), and writes the answer to fields.json. Nothing here is
counted by hand. Run it whenever Save changes; test/test_data.py says when that was forgotten. Older blocks stay in the file, so notes of a watch with an older version can
still be read. A block is recognised by its size and its first word.

  python3 app/fields.py            needs gcc"""
import json, os, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.realpath(__file__)); ROOT = os.path.dirname(HERE)
C = r'''
#include "core/owl.c"
#include <stddef.h>
#include <stdio.h>
#define O(x) (int)offsetof(Save, x)
int main(void)
{
	printf("{\"magic\": %u, \"size\": %d, \"width\": %d, \"height\": %d, \"top\": %d,\n", MAGIC, (int)sizeof(Save), FP, FPH, TOP);
	printf("\"note\": {\"at\": %d, \"each\": %d, \"count\": %d, \"width\": %d, \"height\": %d, \"bits\": 2, \"colours\": [", O(note), (int)sizeof sv.note[0], NNOTE, NW, NH);
	for (int i = 0; i < 4; i++) printf("%s%u", i ? ", " : "", NCOL[i]);
	printf("]},\n\"paint\": {\"at\": %d, \"painted\": %d, \"width\": %d, \"height\": %d, \"bits\": 4, \"colours\": [", O(paint), O(painted), FP, FPH);
	for (int i = 0; i < 8; i++) printf("%s%u", i ? ", " : "", PALETTE[i]);
	printf("]},\n\"memo\": {\"at\": %d, \"each\": %d, \"count\": %d, \"used\": %d, \"secs\": %d, \"slot\": %d, \"hour\": %d, \"minute\": %d, \"day\": %d, \"month\": %d}}\n", O(memo), (int)sizeof(Memo), NMEMO,
		(int)offsetof(Memo, used), (int)offsetof(Memo, secs), (int)offsetof(Memo, slot), (int)offsetof(Memo, h), (int)offsetof(Memo, m), (int)offsetof(Memo, d), (int)offsetof(Memo, mo));
	return 0;
}
'''


def ask():
    with tempfile.TemporaryDirectory() as t:
        open(t + '/f.c', 'w').write(C)
        subprocess.run(['gcc', '-std=gnu99', '-w', '-I' + ROOT, '-I' + ROOT + '/core', t + '/f.c', *[f'{ROOT}/core/{x}.c' for x in ('gfx', 'font', 'inhalt')], '-lm', '-o', t + '/f'], check=True)
        return json.loads(subprocess.run([t + '/f'], capture_output=True, text=True, check=True).stdout)


def main():
    path = HERE + '/fields.json'; f = ask()
    try: old = json.load(open(path))
    except (OSError, ValueError): old = {}
    new = {**old, f'{f["magic"]:#x} {f["size"]}': f}; json.dump(new, open(path, 'w'), indent=1); open(path, 'a').write('\n'); print(f'{len(new)} kinds of blocks, this one: {f["size"]} bytes')


if __name__ == '__main__': main()
