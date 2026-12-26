#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests stock/speicher.h and memo.h inside the original software: settings and drawings come back after switching off, Owl Watch comes back after a fault but not for ever,
and what the recorder is asked for. The file system is the one of the original, on a made up chip (chip.py). There is no microphone here: recording itself is not tested.

  python3 speicher.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER [--only NAME,NAME]"""
import struct, sys
from home import *
from chip import Chip
sys.path.insert(0, str(HERE.parents[1] / 'tools'))
import fat16


def main():
    a = arguments(__doc__, (('--nm', dict(type=Path, required=True)), ('--only', dict(default='')))); image, brom, names = a.image[0].read_bytes(), a.brom.read_bytes(), names_of(a.nm); bad = []
    a.out.mkdir(exist_ok=True); empty = a.out / 'leer.img'; fat16.blank(empty)
    def say(*x): print(*x, flush=True)
    def check(t, ok, more=''): say(('  good  ' if ok else '  BAD   ') + t, more); ok or bad.append(t)
    def boot(new=None, img=image, gone=False, **k):
        w = Watch(img, brom, names, **k); w.exceptions = True; w.c = Chip(w, empty); w.c.new.update(new or {}); w.c.gone = gone; w.start(); w.tick(150)
        if w.screen() == ALARM: w.tap(45, 267); w.tick(60)
        w.g = lambda n: w.r32(names[n]); return w
    def by_itself(w, secs=14):
        t = w.ticks
        while w.ticks - t < secs * 217:
            if w.screen() == OWL: return round((w.ticks - t) / 216.7, 1)
            w.tick(20)
    def by_hand(w): w.stub(0x10408C6C, 0); w.mmi(0x1042E5C0); w.mmi(0x1042E540, 0); w.tick(60)
    def files(w): f = fat16.Volume(lambda q, n=1: b''.join(w.c.block(q + i) for i in range(n)), w.c.blocks); return {p: f.content(p) for p in f.files}
    def whole(d):
        m, n, c, s = struct.unpack_from('<4I', d); v = 0
        for x in struct.unpack(f'<{n // 4}I', d[16:16 + n]): v = ((v << 5 | v >> 27) + x) & 0xFFFFFFFF
        return (c, d[16:16 + n]) if m == 0x53574C4F and v == s and len(d) == 16 + n else None
    def newest(w): f = files(w); return max(x for x in (whole(f[p]) for p in f if p[-1].startswith('UHR.')) if x)
    def tries(w): f = files(w); d = f.get(('OWL', 'START')); return struct.unpack('<I', d[:4])[0] if d else None
    light = lambda w: w.r8(w.r32(0xF008C92C) + 3)
    def dark(w):
        for _ in range(200):
            if not light(w): break
            w.tick(100)
        w.tick(60)
    def lamp(w): w.mmi(0x1037A548, 1); w.tick(100)
    def block(w): return w.rd(names['sv'], w.mmi(names['os_save_size']))
    def digits(w, s): [w.tap(40 + 80 * ((int(c) - 1) % 3), 22 + 60 + 55 * ((int(c) - 1) // 3)) for c in s]
    def parents(w, pin='1234'): w.button_down(); w.tick(480); w.button_up(); w.tick(20); digits(w, pin); w.tick(10)

    def comes_back():
        w = boot(); t = by_itself(w); check('switched on: it opens by itself', t is not None, f'{t} s'); check('an empty chip: read, nothing there', w.g('p_state') == 1 and not any(p[0] == 'OWL' for p in files(w)))
        parents(w); check('the PIN opens the parents\' page', w.g('screen') not in (0, names.get('PIN', -1)), w.g('screen')); w.tap(45, 22 + 214); w.tick(10); digits(w, '7391'); w.tick(20); w.png(a.out / 'pin.png')
        w.tap(120, 0); [w.press() for _ in range(6) if w.g('screen')]
        w.menu(); w.tap(180, 202); w.tick(20); w.png(a.out / 'werkzeug.png'); w.tap(120, 22 + 110); w.tick(20);
        s0 = block(w); note = None
        for i in range(20): w.pen(40 + 6 * i, 70 + 4 * i, 0 if not i else 2); w.tick(4)
        w.pen(154, 146, 1); w.tick(30); s1 = block(w); check('something was drawn', sum(x != y for x, y in zip(s0, s1)) > 20, f'{sum(x != y for x, y in zip(s0, s1))} bytes, page {w.g("screen")}'); page = w.g('screen'); w.png(a.out / 'notiz_vorher.png')
        dark(w); check('dark: written once', w.g('p_saved') == 1 and w.g('p_bad') == 0, w.g('p_saved')); c, d = newest(w); check('the file is whole, and it is the block of the core', d[:len(s1)][-400:] == block(w)[-400:] and c == 1, f'{len(d)} bytes'); check('still the same page in the dark', w.g('screen') == page)
        n = len(w.c.log); lamp(w); check('light: the same page again', w.g('screen') == page and w.same_picture(), w.g('screen')); w.png(a.out / 'notiz_licht.png'); dark(w); check('second time: the other file', sorted(p[-1] for p in files(w) if p[0] == 'OWL') == ['UHR.A', 'UHR.B'], w.g('p_saved'))
        w.tick(217 * 310); check('after five minutes of dark: the clock', w.g('screen') == 0); new = dict(w.c.new); old = newest(w)[1]
        v = boot(new); t = by_itself(v); check('switched off and on: read again', t is not None and v.g('p_state') == 1); k = block(v); same = sum(x == y for x, y in zip(k, old)); check('drawing and settings are there', same > len(k) - 60, f'{len(k) - same} of {len(k)} bytes are different (clock and counters)')
        parents(v, '1234'); one = v.g('screen'); [v.press() for _ in range(4) if v.g('screen')]; parents(v, '7391'); check('the new PIN counts, the old one does not', v.g('screen') != one, (one, v.g('screen')))
        # the newest file is damaged: the older one counts
        def spoil(c): q = c.find('OWL\\' + ('UHR.A' if whole(files(w)[('OWL', 'UHR.A')])[0] > whole(files(w)[('OWL', 'UHR.B')])[0] else 'UHR.B'))[0]; c.spoil(q[9], lambda b: b.__setitem__(7, b[7] ^ 1))
        spoil(w.c); v = boot(dict(w.c.new)); by_itself(v); k = block(v); same = sum(x == y for x, y in zip(k, old)); check('the newest file is damaged: the older one counts', v.g('p_state') == 1 and same > len(k) - 60, f'{len(k) - same} different')
    def no_chip():
        w = boot(gone=True); t = by_itself(w); check('no chip: it opens all the same', t is not None); w.tick(400); check('and waits for the chip', w.g('p_state') == 0); dark(w); check('nothing written', w.g('p_saved') == 0); lamp(w); w.menu(); check('and it goes on', w.screen() == OWL and w.g('screen') != 0)
        w = boot(gone=True, restarted=True); check('no chip after a fault: the original stays, nobody can count', by_itself(w, 20) is None); by_hand(w); check('the list of games opens it', w.screen() == OWL)
    def fault():
        w = boot(restarted=True); t = by_itself(w); check('after a fault it comes back by itself', t is not None, f'{t} s after the home screen'); check('counted on the chip', tries(w) == 1, tries(w)); w.menu(); w.tick(217 * 78); check('a minute without a fault: the counter is 0', tries(w) == 0, tries(w)); w.png(a.out / 'nach_fehler.png')
    def many():
        img = broken(image, names['draw_memo'], bytes.fromhex('fee7')); new, turns = {}, []
        for n in range(8):
            w = None
            try:
                w = Watch(img, brom, names, restarted=n > 0); w.exceptions = True; w.c = Chip(w, empty); w.c.new.update(new); w.start(); w.tick(150)
                if w.screen() == ALARM: w.tap(45, 267); w.tick(60)
                if by_itself(w) is None: turns.append('stays'); break
                turns.append(('without' if w.r32(names['p_state']) == 2 else 'opens') + f' {tries(w)}'); w.menu(); w.menu(); w.w32(names['screen'], 26); w.w32(names['dirty'], 1); w.tick(1500); turns.append('no crash?')
            except (Restart, Stuck, AssertionError) as x: pass
            new = dict(w.c.new)
        say('  ', turns); check('a fault every time: five tries, then the original stays', turns == ['opens None', 'opens 1', 'opens 2', 'opens 3', 'without 4', 'without 5', 'stays'], len(turns)); by_hand(w); check('from the list of games it still opens', w.screen() == OWL)
        w = boot(dict(w.c.new)); check('switched off and on: by itself again', by_itself(w) is not None)
    def memos():
        w = boot(); by_itself(w); asked = []; REC, STOP, PLAY, QUIET = 0x10375962, 0x10375894, 0x1036EF02, 0x10378708
        def wide(p): s = ''; [s := s + chr(w.r16(p + 2 * i)) for i in range(60) if '\0' not in s and w.r16(p + 2 * i)] ; return s.split('\0')[0]
        def text16(p):
            s = ''
            while len(s) < 60 and (c := w.r16(p)): s += chr(c); p += 2
            return s
        w.stub(REC, lambda m: asked.append(('rec', text16(m.arg(0)), m.arg(1), m.arg(2), m.arg(3), m.arg(4))) or 0); w.stub(STOP, lambda m: asked.append(('stop',)) or 0); w.stub(PLAY, lambda m: asked.append(('play', text16(m.arg(0)), m.arg(1), m.arg(3), m.arg(4))) or 0)
        w.menu(); w.w32(names['screen'], 26); w.w32(names['dirty'], 1); w.tick(30); check('the page of the memos', w.g('screen') == 26); w.png(a.out / 'memo.png'); w.tap(120, 82); w.tick(20); check('a tap: the recorder is asked', asked[-1:] and asked[-1][:4] == ('rec', 'e:\\OWL\\MEMO\\0.AMR', 3, 0), asked); w.png(a.out / 'memo_laeuft.png')
        check('the folder is there', w.g('m_on') == 1); w.tick(700); w.tap(120, 82); w.tick(20); check('a second tap: stopped, one memo', asked[-1] == ('stop',) and w.g('voice') == 0, asked[-1]); w.png(a.out / 'memo_eins.png'); n = len(asked)
        w.tap(94, 232); w.tick(20); check('no file (this recorder wrote none): said, nothing hangs', len(asked) == n and w.g('voice') == 0 and w.g('memo_bad') == 1); w.png(a.out / 'memo_fehlt.png')
        w.stub(0x100BB4DC, 0x20); w.tap(94, 232); w.tick(20); check('with a file: it is played once', asked[-1][:3] == ('play', 'e:\\OWL\\MEMO\\0.AMR', 2), asked[-1]); f, tok = asked[-1][3:5]; w.mmi(f, 0xFFFFDCD3, tok); w.tick(20); check('"end" from the original', w.g('voice') == 0 and w.g('m_on') == 0 and w.g('memo_bad') == 0)
        w.tap(120, 82); w.tick(20); r = asked[-1]; w.mmi(r[4], 0xFFFFDCD5, r[5]); w.tick(20); check('the chip is full while it records: said, nothing kept', w.g('voice') == 0 and w.g('memo_bad') == 1, r[1])
        w.tap(120, 82); w.tick(300); w.mmi(0x1042B084); w.tick(60); check('covered while it records: stopped', asked[-1] == ('stop',) and w.screen() != OWL)
    def recorder():
        """the real recorder of the original up to its message to the media task"""
        w = boot(); by_itself(w); w.menu(); w.w32(names['screen'], 26); w.w32(names['dirty'], 1); w.tick(30); place = []; w.at(0x10090FB8, lambda: place.append(w.lr & ~1))
        try: w.tap(120, 82); w.tick(300)
        except Stuck: pass
        check('it has started, and waits for the signal processor, which is not played here (0x10092E3A: 20 looks, then it gives up)', place == [0x10092E48], [hex(x) for x in place])

    tests = dict(comes_back=comes_back, no_chip=no_chip, fault=fault, many=many, memos=memos, recorder=recorder)
    for n, f in tests.items():
        if a.only and n not in a.only.split(','): continue
        say(n)
        try: f()
        except Exception as x:
            import traceback; check(f'{n} came to its end', False, traceback.format_exc()[-500:])
    say('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__': sys.exit(main())
