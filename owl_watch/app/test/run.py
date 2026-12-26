#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The app from the first to the last page against pretend watches: the real helper, the real tools, the real programs for the watch in an emulator. No password, no real watch,
nothing on the screen of the person at the computer:

  BROM=brom.bin app/test/headless.sh python3 app/test/run.py FOLDER PROJECT        PROJECT: the folder with the private backup/images, only read. Pictures of all pages go to FOLDER"""
import glob, os, pty, struct, subprocess, sys, threading, time, traceback, tty
HERE = os.path.dirname(os.path.realpath(__file__)); APP = os.path.dirname(HERE); ROOT = os.path.dirname(APP); HW = ROOT + '/linux/hw'; sys.dont_write_bytecode = True
OUT, REAL = map(os.path.abspath, sys.argv[1:3]); os.makedirs(OUT, exist_ok=True); sys.path[:0] = [APP, HERE, HW, HW + '/test_flash', ROOT + '/tools']; TOP = OUT + '/project'; bad = []
sys.argv = ['test_buecher.py', OUT, '-']
from importlib.machinery import SourceFileLoader
from importlib.util import module_from_spec, spec_from_loader
_l = SourceFileLoader('test_buecher', HW + '/test_buecher.py'); tb = module_from_spec(spec_from_loader('test_buecher', _l))
try: _l.exec_module(tb)
except SystemExit: pass
os.environ.setdefault('FFMPEG', next(iter(glob.glob(os.environ.get('OWL_HOME', '~') + '/.cache/owl-tools/ffm/imageio_ffmpeg/binaries/ffmpeg-*')), ''))
import data, fat16, fields, logbook, update, window
from picture import shot
from t_restore import Watch, Nor
from gi.repository import Adw, GLib, Gtk
OLD, NEW = 'v1_home.bin', 'v1_1_home.bin'


def check(t, ok, more=''): print(('  good  ' if ok else '  BAD   ') + t, more, flush=True); ok or bad.append(t)
def read(p): return open(p, 'rb').read()


def seal(b):
    b, s = bytearray(b.ljust(512, b'\0')), 0
    for x in struct.unpack_from('<126I', b, 8): s = ((s << 5 | s >> 27) + x) & 0xFFFFFFFF
    struct.pack_into('<I', b, 4, s ^ 0xFFFFFFFF); return bytes(b)
def made_log():
    """what a watch with one fault has on its chip (stock/protokoll.h): switched on, then restarted by itself while a memo was recorded"""
    t = 851612400; step = b''.join(struct.pack('<I5H2B', t + 60 * i, 60 * i, w, r, 1500, 14, 71 - i, 1) for i, (w, r) in enumerate(((0, 0), (3, 0), (26, 0), (26, 2))))
    slow = struct.pack('<16H', 0, 41, 9, 12, 733, 8, 0, 0, 0, 2210, 0, 0, 38, 0, 0, 0); trail = struct.pack('<8I6H4B', logbook.TRAIL, 0, 0x101, 1, 0, t, t, t + 180, 0, 187, 3, 9, 41, 3, 0, 4, 0, 0) + slow + step
    e = [struct.pack('<7IH3B', logbook.ENTRY, 0, 0, 0x101, t, 0, t, 0, 0, 72, 4), struct.pack('<7IH3B', logbook.ENTRY, 0, 1, 0x101, t + 201, 1, t, 1, 2, 68, 0).ljust(40, b'\0') + trail]; return b''.join(map(seal, e)), seal(trail)


def prepare():
    for d in ('images', 'uhr2'): os.makedirs(f'{TOP}/backup/{d}', exist_ok=True)
    for f in glob.glob(REAL + '/backup/images/*.bin*') + glob.glob(REAL + '/backup/firmware_original.bin*') + glob.glob(REAL + '/backup/uhr2/firmware_original.bin*'):
        t = TOP + f[len(REAL):]; os.path.lexists(t) or os.symlink(f, t)
    for f in glob.glob(TOP + '/backup/images/v1_2*') + glob.glob(TOP + '/backup/uhrprotokoll/*'): os.remove(f)
    H = TOP + '/hoerbuch'; tb.make_books(H); import hoerbuch, json, zlib; d = read(H + '/LISTE.BIN'); w = struct.unpack(f'<{len(d) // 4}I', d); text = lambda a: d[a:d.index(b'\0', a)].decode()
    for i in range(w[4]):                                                     # the sheets that tools/hoerbuch.py writes, for the made up books. The real ones are only shown
        q = w[(w[5] + 32 * i) // 4:][:8]; at = H + '/' + text(q[1]); n = q[6]; json.dump({'name': text(q[0]), 'key': q[2], 'kapitel': [[text(w[(w[7] + 8 * (q[3] + k)) // 4]), w[(w[7] + 8 * (q[3] + k)) // 4 + 1]] for k in range(q[4])], 'ms': list(w[w[9] // 4 + q[5]:][:n]), 'bytes': [os.path.getsize(f'{at}/{k + 1:03}.MP3') for k in range(n)], 'bild': d[q[7]:q[7] + 5032].hex() if q[7] else '', 'stufe': 'mittel'}, open(at + '/BUCH.TXT', 'w'))
    for f in glob.glob(REAL + '/hoerbuch/*/BUCH.TXT'): os.symlink(os.path.dirname(f), H + '/' + os.path.basename(os.path.dirname(f)))
    B = OUT + '/block'; os.makedirs(B, exist_ok=True)
    subprocess.run(['gcc', '-std=gnu99', '-w', '-I' + ROOT, HERE + '/block.c', *[f'{ROOT}/core/{x}.c' for x in ('gfx', 'font', 'inhalt')], '-lm', '-o', B + '/block'], check=True); subprocess.run([B + '/block', B], check=True)
    f = data.ffmpeg(); amr = {}
    for i in range(2): p = f'{B}/{i}.amr'; subprocess.run([f, '-y', '-v', 'error', '-f', 'lavfi', '-i', f'sine=frequency={440 + 220 * i}:duration={3 + 2 * i}', '-ar', '8000', '-ac', '1', '-c:a', 'libopencore_amrnb', p]); amr[i] = read(p) if os.path.exists(p) and os.path.getsize(p) else b'#!AMR\n' + bytes([0x3C]) + bytes(31)
    chip = tb.fresh('chip'); c = fat16.File(chip, True); v = fat16.Volume(c.read, c.blocks); fat16.carry_out(fat16.Plan(v, {('OWL', 'UHR.A'): read(B + '/UHR.A'), ('OWL', 'UHR.B'): read(B + '/UHR.B'), ('OWL', 'PROTOKOL.DAT'): made_log()[0], ('OWL', 'SPUR'): made_log()[1], ('OWL', 'MEMO', '0.AMR'): amr[0], ('OWL', 'MEMO', '1.AMR'): amr[1]}, 1.79e9), c.write); c.close(); return chip, B, amr


def main():
    chip, B, amr = prepare(); first = read(REAL + '/backup/uhr2/firmware_original.bin'); flash = first[:0xA000] + read(f'{REAL}/backup/images/{OLD}')[0xA000:0x3D5000] + first[0x3D5000:]; new = read(f'{REAL}/backup/images/{NEW}')
    pieces = sum(flash[a:a + 4096] != new[a:a + 4096] for a in range(0xA000, 0x3D5000, 4096)); nor = Nor(flash, jid=0xEF4016); w = Watch(nor); m, sl = pty.openpty(); tty.setraw(m); tty.setraw(sl); go = threading.Event()
    def serve():
        go.wait()
        try: w.serve(m)
        except Exception as e: w.res = repr(e)
    threading.Thread(target=serve, daemon=True).start()
    f = subprocess.Popen(['nice', '-n', '15', sys.executable, HW + '/fake_writer.py', chip], stdout=subprocess.PIPE, text=True); port = f.stdout.readline().strip(); before = tb.look(chip)[1]
    app = window.App({'ports': f'{os.ttyname(sl)},{port}', 'project': TOP, 'save': OUT + '/saved'}); win = lambda: app.win; seen = []

    def until(what, secs=60):
        end = time.time() + secs
        while time.time() < end:
            if what(): return True
            yield 40
        return False
    def pic(n): yield 700; check(f'picture {n}', shot(win(), f'{OUT}/{n}.png'))
    def press(text):
        """a button of the panel, as a finger does it"""
        k = win().panel.keys.get_first_child()
        while k and k.get_label() != text: k = k.get_next_sibling()
        check(f'button "{text}" is there', bool(k)); k and k.emit('clicked')
    head = lambda: win().panel.head.get_text()

    def story():
        yield 900; W = win(); yield from pic('1_uhr'); check('newest version', W.newest == NEW, W.newest)
        W.start_software(W.newest); yield from until(lambda: head() == 'Warte auf die Uhr'); yield from pic('2_warten'); press('Abbrechen'); ok = yield from until(lambda: not W.task, 15); check('waiting can be cancelled', ok)
        W.start_software(W.newest); yield from until(lambda: head() == 'Warte auf die Uhr'); go.set(); ok = yield from until(lambda: 'ist bereit' in head()); check('compared, the version is known', ok and W.w['watch'] == 2 and W.w['pieces'] == pieces, W.w); yield from pic('3_gefunden')
        check('nothing written before the question', nor.er == nor.pp == 0); press('Version 1.1 jetzt schreiben'); yield from until(lambda: 'geschrieben' in head() and W.panel.bar.get_fraction() > .4); check('cannot be closed while it writes', W.closing() is True); W.stop.__self__.helper.send(do='stop'); yield from pic('4_schreiben')
        ok = yield from until(lambda: 'schau auf die Uhr' in head(), 90); d = bytes(nor.d); check('written: the program is the new one, bootloaders and the area with the IMEI as before', ok and d[0xA000:0x3D5000] == new[0xA000:0x3D5000] and d[:0xA000] == flash[:0xA000] and d[0x3D5000:] == flash[0x3D5000:] and not nor.bad); yield from pic('5_geschrieben'); press('Ja, alles gut'); yield 200; W.panel.hide()
        W.start_storage(); ok = yield from until(lambda: W.chip and not W.task and head() == 'Gelesen' or not W.task and W.chip and len(W.sound) == 2, 60); check('storage read', ok, (len(W.draw), len(W.memo), len(W.photos), W.chip and W.chip['books'])); check('memos came over whole', W.sound == {f'OWL/MEMO/{i}.AMR': amr[i] for i in amr}); W.panel.hide(); yield from pic('6_von_der_uhr')
        W.save_all(); yield from until(lambda: len(glob.glob(OUT + '/saved/Sprachmemos/*.wav')) == 2, 20); got = sorted(os.path.relpath(x, OUT + '/saved') for x in glob.glob(OUT + '/saved/*/*')); check('notes, painted face and memos are saved', len(got) == 7, got)
        W.get_photos(); ok = yield from until(lambda: not W.task and len(glob.glob(OUT + '/saved/Fotos/*')) > 0, 60); n = len([p for p in before if p[0] == 'PHOTOS']); check('old photos are saved', len(glob.glob(OUT + '/saved/Fotos/*')) == n, n); W.panel.hide()
        W.stack.set_visible_child_name('buecher'); [c.set_active(True) for n, c in W.check.items() if not os.path.islink(f'{TOP}/hoerbuch/{n}')]; yield from pic('7_buecher'); W.copy(); ok = yield from until(lambda: 'Bücher' in head() and W.panel.bar.get_fraction() > .2 and W.panel.bar.get_visible(), 60); yield from pic('8_kopieren')
        yield from until(lambda: not W.task, 90); ok = head() == 'Die Bücher sind auf der Uhr'; check('books copied', ok, head()); W.panel.hide(); W.stack.set_visible_child_name('uhr'); yield from pic('9_uhr_danach')
        q = OUT + '/Mein Buch'; os.makedirs(q, exist_ok=True); [subprocess.run([data.ffmpeg(), '-y', '-v', 'error', '-f', 'lavfi', '-i', f'sine=frequency={300 + 90 * i}:duration=12', f'{q}/{i + 1:02} Kapitel {i + 1}.mp3']) for i in range(2)]
        W.add_book(q); ok = yield from until(lambda: W.add.get_sensitive(), 60); check('a folder with sound files becomes a book', ok and any(b['name'] == 'Mein Buch' for b in W.books) and '· ready' in open(W.log.path).read(), [b['name'] for b in W.books][-3:])
        Adw.StyleManager.get_default().set_color_scheme(Adw.ColorScheme.FORCE_LIGHT); yield 4500; W.stack.set_visible_child_name('buecher'); yield from pic('9_hell'); Adw.StyleManager.get_default().set_color_scheme(Adw.ColorScheme.DEFAULT)
        W.stack.set_visible_child_name('software'); W.old.set_expanded(True); yield from pic('10_software'); W.go_back('mvp3_mastermind.bin'); yield 700; check('an unsafe version needs a tick', not W.dialog.yes.get_sensitive()); check('the warning says what is really on', len(W.risks('mvp3_mastermind.bin')[0]) == 3 and W.risks('mvp5_neu_home.bin') == ([], True), (W.risks('mvp3_mastermind.bin'), W.risks('mvp5_neu_home.bin'))); shot(W.dialog, OUT + '/11_nicht_sicher.png'); W.dialog.close()
        W.helper.send(do='software', image='mvp3_mastermind.bin'); W.task = 'software'; W.want = 'mvp3_mastermind.bin'; ok = yield from until(lambda: not W.task, 20); check('the helper itself refuses it too', 'unerwünschte' in W.panel.text.get_text(), W.panel.text.get_text())
        W.helper.send(do='software', image='../../../etc/passwd'); W.task = 'software'; yield from until(lambda: not W.task, 20); check('a path is no image', 'no such image' in W.panel.text.get_text()); W.panel.hide()
        update.pack('v1_2', OUT + '/v1_2.owl'); W.take_update(OUT + '/v1_2.owl'); ok = yield from until(lambda: 'v1_2_home.bin' in W.dates, 60); check('a new version is built here from our parts and the own backup', ok and W.newest == 'v1_2_home.bin' and read(TOP + '/backup/images/v1_2_home.bin') == new, W.newest); yield from pic('12_neue_version'); W.panel.hide()
        d = bytearray(read(OUT + '/v1_2.owl')); d[len(d) // 2] ^= 1; open(OUT + '/kaputt.owl', 'wb').write(d); W.take_update(OUT + '/kaputt.owl'); ok = yield from until(lambda: 'nicht angenommen' in head(), 30); check('a damaged file is refused', ok, W.panel.text.get_text()); W.panel.hide()
        W.stack.set_visible_child_name('log'); yield from pic('13_protokoll'); f = glob.glob(TOP + '/backup/uhrprotokoll/*.owlg'); check('the log of the watch is kept on the computer', len(f) == 1 and read(f[0]) == made_log()[0]); logbook.keep(os.path.dirname(f[0]), os.path.basename(f[0])[:-5], made_log()[0]); check('nothing twice', read(f[0]) == made_log()[0])
        p = W.save_faults(*next((n, 'Uhr ' + n[:4]) for n in W.known)); x = open(p, encoding='utf8').read(); check('as text: once by itself, while a memo was recorded, and what took long', 'Ein Mal von selbst neu gestartet' in x and 'Zuletzt offen: Sprachmemo, eine Aufnahme lief' in x and 'Aufnahme 2,2 s' in x, x.split('\n')[4:10])

    s = story()
    def step():
        try: ms = next(s)
        except StopIteration: app.quit(); return False
        except Exception: check('the story came to its end', False, traceback.format_exc()[-900:]); app.quit(); return False
        GLib.timeout_add(ms or 40, step); return False
    GLib.idle_add(step); GLib.timeout_add_seconds(290, lambda: (check('in time', False), app.quit())); app.run([]); app.win and app.win.helper.close(); time.sleep(.5); f.terminate(); f.wait()

    names = list(app.win.sent); [os.remove(f'{TOP}/hoerbuch/{d}/BUCH.TXT') for d in names]; tb.right(chip, before, TOP + '/hoerbuch', names, 'chip'); bad.extend(tb.bad)
    # the pictures against what the glass showed
    x = data.block([read(B + '/UHR.A'), read(B + '/UHR.B')]); check('the damaged newer block is left out', bool(x) and x[1] == read(B + '/UHR.A')[16:])
    def points(png):
        import zlib; at, raw = 8, b''
        while at < len(png): n, = struct.unpack_from('>I', png, at); raw += png[at + 8:at + 8 + n] if png[at + 4:at + 8] == b'IDAT' else b''; at += 12 + n
        d = zlib.decompress(raw); return [d[y * 4 * 1441 + 1 + x * 12:y * 4 * 1441 + 4 + x * 12] for y in range(142) for x in range(120)]
    if x:
        for title, raw in (('Notiz 1', 'note1'), ('Zifferblatt', 'paint')):
            p = points(next(d for _, n, d in data.drawings(*x) if n == title)); g = struct.unpack('<68160H', read(f'{B}/{raw}.raw')); same = sum(((a[0] >> 3) << 11 | (a[1] >> 2) << 5 | a[2] >> 3) == g[(i // 120) * 2 * 240 + i % 120 * 2] for i, a in enumerate(p)); check(f'{title}: every point as on the glass', same == 17040, same)
    check('fields.json fits to core/owl.c', list(fields.ask().values())[1] in [k['size'] for k in data.FIELDS] and fields.ask() in data.FIELDS)
    log = ''.join(open(p, encoding='utf8').read() for p in glob.glob(TOP + '/backup/installer/*.txt')); check('no home folder and no chip number in the log', os.path.expanduser('~') not in log and '9d000000' not in log, f'{len(log.splitlines())} lines')
    print('GOOD' if not bad else 'BAD: ' + ', '.join(bad), flush=True); os._exit(bool(bad))                    # PyGObject of Ubuntu 22.04 falls over its own feet when a picture was taken


if __name__ == '__main__': sys.exit(main())
