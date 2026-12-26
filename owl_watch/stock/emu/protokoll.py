#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Tests stock/protokoll.h inside the original software: the trail, the log after a fault in a known place, five faults in a row, a full log, a torn trail, no chip, the time of the start,
and that an update keeps settings and drawings. The entries are read with app/logbook.py, as the app does it.

  python3 protokoll.py IMAGE --brom brom.bin --nm ../../build/stock/owl.nm --out FOLDER [--old IMAGE_1_0 --oldnm NM_1_0] [--only NAME,NAME]"""
import struct, sys
from home import *
from chip import Chip
sys.path[:0] = [str(HERE.parents[1] / 'tools'), str(HERE.parents[1] / 'app')]
import fat16, logbook as L


class Counted(Chip):
    """also remembers how many blocks each writing had"""
    def __init__(s, w, p): s.puts = []; super().__init__(w, p)
    def write(s, d, first, n, at): s.puts.append((s.w.ticks, n)); return super().write(d, first, n, at)


def main():
    a = arguments(__doc__, (('--nm', dict(type=Path, required=True)), ('--only', dict(default='')), ('--old', dict(type=Path)), ('--oldnm', dict(type=Path)))); image, brom, names = a.image[0].read_bytes(), a.brom.read_bytes(), names_of(a.nm); bad = []
    a.out.mkdir(exist_ok=True); empty = a.out / 'leer.img'; fat16.blank(empty)
    def say(*x): print(*x, flush=True)
    def check(t, ok, more=''): say(('  good  ' if ok else '  BAD   ') + t, more); ok or bad.append(t)
    def boot(new=None, img=image, nm=names, gone=False, **k):
        w = Watch(img, brom, nm, **k); w.exceptions = True; w.c = Counted(w, empty); w.c.new.update(new or {}); w.c.gone = gone; w.start(); w.tick(150)
        if w.screen() == ALARM: w.tap(45, 267); w.tick(60)
        w.g = lambda n: w.r32(nm[n]); return w
    def by_itself(w, secs=14):
        t = w.ticks
        while w.ticks - t < secs * 217:
            if w.screen() == OWL: return round((w.ticks - t) / 216.7, 1)
            w.tick(20)
    def files(w): f = fat16.Volume(lambda q, n=1: b''.join(w.c.block(q + i) for i in range(n)), w.c.blocks); return {p[-1]: f.content(p) for p in f.files if p[0] == 'OWL'}
    def log(w): d = files(w).get('PROTOKOL.DAT', b''); return [L.entry(x) for x in L.entries(d)], len(d)
    def spur(w): d = files(w).get('SPUR', b''); return L.trail(d) if L.good(d, L.TRAIL) else None
    def notes(w): w.menu(); w.tick(80); w.tap(180, 202); w.tick(80); w.tap(120, 132); w.tick(80)
    def put(new, name, d):
        """a file on the chip, as if the watch had written it"""
        p = a.out / 'gemacht.img'; fat16.blank(p); f = fat16.File(p, True); [f.write(q, x) for q, x in new.items()]; v = fat16.Volume(f.read, f.blocks); fat16.carry_out(fat16.Plan(v, {('OWL', name): d}, 1.79e9), f.write); f.close()
        x, y = open(p, 'rb'), open(empty, 'rb'); out = {}; i = 0
        while (b := x.read(1 << 20)):
            c = y.read(1 << 20)
            if b != c: out.update({i + k // 512: b[k:k + 512] for k in range(0, len(b), 512) if b[k:k + 512] != c[k:k + 512]})
            i += len(b) // 512
        return out
    def crash(img, new, restarted, do=None, secs=9):
        w = Watch(img, brom, names, restarted=restarted); w.exceptions = True; w.c = Counted(w, empty); w.c.new.update(new); w.start(); w.tick(150)
        if w.screen() == ALARM: w.tap(45, 267); w.tick(60)
        w.g = lambda n: w.r32(names[n])
        if by_itself(w) is None: return w, 'stays'
        w.tick(217 * 4)
        try: (do or notes)(w); w.tick(217 * secs)
        except (Restart, Stuck, AssertionError): return w, 'fault'
        return w, 'no fault'
    hangs = broken(image, names['draw_note'], bytes.fromhex('fee7'))

    def normal():
        w = boot(); t = by_itself(w); w.tick(217 * 5); e, n = log(w); check('switched on: one entry, no trail in it', len(e) == 1 and e[0]['kind'] == L.HAND and not e[0]['old'] and n == 512 and e[0]['version'] == 0x101, (len(e), n)); s = spur(w); check('the trail has begun', s and s['number'] == 1 and s['steps'][-1]['where'] == 0 and not s['ended'], s and len(s['steps']))
        w.tick(217 * 2); w.c.puts.clear(); w.menu(); w.tick(217 * 2); one = list(w.c.puts); check('a tap opens the menu: written once', spur(w)['steps'][-1]['where'] == 1, f'{len(one)} writings with {sum(n for _, n in one)} blocks of 512 bytes'); w.png(a.out / 'menue.png')
        w.c.puts.clear(); w.tick(217 * 8); check('nothing changes: nothing is written', not w.c.puts, w.c.puts); b = w.rd(names['d_slow'], 32); say('   longest calls here in ms:', dict((L.SLOW[i], v) for i, v in enumerate(struct.unpack('<16H', b)) if v and L.SLOW[i]))
        w.button_down(); w.tick(541); w.button_long(); w.tick(217 * 6); check('held for 8 seconds: a proper end', spur(w)['ended'] == 1); new = dict(w.c.new)
        w = boot(new); by_itself(w); w.tick(217 * 5); e, n = log(w); check('switched on again: the second entry, still no trail', [x['kind'] for x in e] == [L.HAND, L.HAND] and not e[1]['old'] and e[1]['restarts'] == 0 and n == 1024)
        new = dict(w.c.new); w = boot(new); by_itself(w); w.tick(217 * 5); e, _ = log(w); check('the battery was taken out: said, with the trail', e[-1]['kind'] == L.CUT and e[-1]['old'] and e[-1]['restarts'] == 0, L.lines(e[-1]))
        w.tick(217 * 2); w.button_down(); w.tick(541); w.button_long(); w.tick(217 * 6); w = boot(dict(w.c.new), restarted=True); by_itself(w); w.tick(217 * 5); e, _ = log(w); check('restarted after a proper end (cable): not counted', e[-1]['kind'] == L.CABLE and e[-1]['restarts'] == 0 and not e[-1]['old'], L.head(e[-1]))
    def fault():
        w, how = crash(hangs, {}, False); s = spur(w); check('the page of the notes hangs, the watch restarts', how == 'fault'); check('it was in the trail before it was drawn', s and s['steps'][-1]['where'] == 25, s and [x['where'] for x in s['steps']])
        w = boot(dict(w.c.new), restarted=True); t = by_itself(w); w.tick(217 * 5); e, _ = log(w); x = e[-1]; check('back by itself, and the log says why', x['kind'] == L.FAULT and x['old'] and x['old']['steps'][-1]['where'] == 25 and x['restarts'] == 1 and x['row'] == 1, t); say('   ' + '\n   '.join([L.head(x), *L.lines(x), *L.way(x)]))
        check('the core knows the number', w.g('restarts') == 1 and w.g('restarts_since') != 0); w.menu(); w.w32(names['screen'], 18); w.w32(names['setpage'], 7); w.w32(names['dirty'], 1); w.tick(20); w.png(a.out / 'akku.png'); w.tick(217 * 62); check('a minute later the next fault counts anew', files(w)['START'][:4] == b'\0\0\0\0'); (a.out / 'PROTOKOL.DAT').write_bytes(files(w)['PROTOKOL.DAT']); (a.out / 'SPUR').write_bytes(files(w)['SPUR'])
    def many():
        new, turns, w = {}, [], None
        for n in range(8):
            w, how = crash(hangs, new, n > 0, secs=7); new = dict(w.c.new); turns.append(how)
            if how == 'stays': break
        w.tick(217 * 3); e, _ = log(w); check('six faults, then it stays closed', turns == ['fault'] * 6 + ['stays'], turns); check('the log has the first three with their trail, and the end', [x['kind'] for x in e] == [L.HAND, L.FAULT, L.FAULT, L.FAULT, L.SHUT] and all(x['old'] for x in e[1:4]) and e[-1]['restarts'] == 6, [(x['kind'], x['row'], x['restarts']) for x in e])
        w = boot(dict(w.c.new)); check('switched off and on: by itself again', by_itself(w) is not None); w.tick(217 * 5); e, _ = log(w); check('nothing is counted twice', e[-1]['kind'] == L.HAND and e[-1]['restarts'] == 6 and len(e) == 6, (e[-1]['kind'], e[-1]['restarts']))
    def seal(b):
        s = 0; b = bytearray(b)
        for x in struct.unpack_from('<126I', b, 8): s = ((s << 5 | s >> 27) + x) & 0xFFFFFFFF
        struct.pack_into('<I', b, 4, s ^ 0xFFFFFFFF); return bytes(b)
    def full():
        made = {n: seal(struct.pack('<7IH3B', L.ENTRY, 0, n, 0x101, 851000000 + n * 3600, 7, 850000000, 0, 0, 80, 0).ljust(512, b'\0')) for n in range(66, 130)}
        d = b''.join(made[n] for k in range(64) for n in made if n % 64 == k); new = put({}, 'PROTOKOL.DAT', d); new = put(new, 'SPUR', b'\xFF' * 512); w = boot(new); by_itself(w); w.tick(217 * 6); e, n = log(w)
        check('64 entries, and the trail is torn: the log itself knows how to go on', len(e) == 64 and e[-1]['number'] == 130 and e[-1]['restarts'] == 7 and e[-1]['since'] == 850000000 and e[-1]['first'] == 1, (len(e), e[-1]['number'], e[-1]['restarts'])); check('the oldest one made room, the file has not grown', n == 32768 and e[0]['number'] == 67, (n, e[0]['number'])); say('   reading all of it: tick of', round(w.g('longest') * 1000 / 32768), 'ms here')
    def fast():
        """a child that taps without a pause, and a chip that needs long"""
        w = boot(); by_itself(w); w.tick(217 * 5); w.c.puts.clear(); t = w.ticks
        for _ in range(25): w.menu(); w.tick(10); w.press(); w.tick(10)
        secs = (w.ticks - t) / 216.7; check('50 pages in a row: written at most three times a second', len(w.c.puts) <= 2 * (secs * 3.4 + 2), f'{len(w.c.puts) // 2} writings in {secs:.0f} s'); w.w32(names['l_pause'], 9000); w.w32(names['l_gap'], 1800); w.tick(217 * 2); w.c.puts.clear(); w.menu(); check('the chip was slow the last time: the page opens without waiting for it', w.g('screen') == 1 and not w.c.puts)
    def nochip():
        w = boot(gone=True); t = by_itself(w); w.tick(217 * 8); check('no chip: it opens and works', t is not None and w.screen() == OWL and w.g('l_begun') == 0 and not w.c.puts); notes(w); w.tick(100); check('and pages open', w.g('screen') == 25)
        w = boot(); by_itself(w); w.tick(217 * 5); w.c.gone = True; w.menu(); w.tick(217 * 7); w.tap(180, 202); w.tick(217 * 7); check('the chip goes away in the middle: nothing hangs', w.screen() == OWL and w.g('screen') == 3, (w.g('l_off'), w.g('screen')))
        w = boot(); by_itself(w); w.tick(217 * 5); w.c.write = lambda *x: -101; w.stub(0x102CCEE4, lambda m: -101); w.tick(217); w.menu(); w.tick(217 * 7); check('writing fails: the log stays off, the watch goes on', w.g('l_off') == 1 and w.screen() == OWL and w.g('screen') == 1, w.g('l_off'))
    def update():
        old, onm = a.old.read_bytes(), names_of(a.oldnm); w = boot(img=old, nm=onm); t0 = by_itself(w); w.menu(); w.tap(180, 202); w.tick(20); w.tap(120, 132); w.tick(20)
        for i in range(20): w.pen(40 + 6 * i, 70 + 4 * i, 0 if not i else 2); w.tick(4)
        w.pen(154, 146, 1); w.tick(20); w.button_down(); w.tick(480); w.button_up(); w.tick(20); [w.tap(40 + 80 * ((int(c) - 1) % 3), 82 + 55 * ((int(c) - 1) // 3)) for c in '1234']; w.tick(10); w.tap(45, 236); w.tick(10); [w.tap(40 + 80 * ((int(c) - 1) % 3), 82 + 55 * ((int(c) - 1) // 3)) for c in '7391']; w.tick(20)
        light = lambda: w.r8(w.r32(0xF008C92C) + 3); [w.tick(100) for _ in range(200) if light()]; w.tick(200); n = w.mmi(onm['os_save_size']); before = w.rd(onm['sv'], n); check('version 1.0 has saved a note and the PIN 7391', 'UHR.A' in files(w), n)
        v = boot(dict(w.c.new)); t1 = by_itself(v); m = v.mmi(names['os_save_size']); after = v.rd(names['sv'], m); d = sum(x != y for x, y in zip(before, after)); check('version 1.1 has them all', m == n and d < 60, f'{d} of {n} bytes are different (clock and counters)'); v.tick(217 * 5); e, _ = log(v); check('and begins its log', len(e) == 1 and e[0]['first'] == 1)
        u = boot(dict(w.c.new), restarted=True); by_itself(u); u.tick(217 * 5); e, _ = log(u); check('restarted by the cable after the update: no fault is counted', e[-1]['kind'] == L.CABLE and e[-1]['restarts'] == 0, L.head(e[-1]))
        check('the start takes as long as before', abs(t1 - t0) <= .2, f'{t0} s with 1.0, {t1} s with 1.1'); say('   longest call since the start, in this emulator:', round(w.g('longest') * 1000 / 32768) if False else '', round(v.g('longest') * 1000 / 32768), 'ms')

    tests = dict(normal=normal, fault=fault, many=many, full=full, fast=fast, nochip=nochip, update=update)
    for n, f in tests.items():
        if a.only and n not in a.only.split(',') or n == 'update' and not a.old: continue
        say(n)
        try: f()
        except Exception as x:
            import traceback; check(f'{n} came to its end', False, traceback.format_exc()[-600:])
    say('GOOD' if not bad else 'BAD: ' + ', '.join(bad)); return bool(bad)


if __name__ == '__main__': sys.exit(main())
