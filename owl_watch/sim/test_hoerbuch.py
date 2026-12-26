#!/usr/bin/env python3
"""Tests tools/hoerbuch.py with sounds and pictures that are made here, and writes two small books for the page (page/owl-books.js) and for sim/test.c
(build/test_liste.bin). Needs ffmpeg. The tunes are old folk songs. Nothing here comes from a real audiobook."""
import array, base64, contextlib, glob, io, json, math, os, random, re, shutil, struct, subprocess, sys, tempfile, wave, zlib
sys.dont_write_bytecode = True
ROOT = os.path.join(os.path.dirname(os.path.realpath(__file__)), '..'); sys.path.insert(0, os.path.join(ROOT, 'tools'))
import hoerbuch as h
R, bad = 16000, 0


def check(ok, what):
    global bad
    if not ok: bad += 1; print('FAIL', what)


def melodie(noten, schlag=.42):
    """a soft music box. noten: "c d e2", a digit is the number of beats"""
    H = dict(zip('c d e f g a h C D E'.split(), (262, 294, 330, 349, 392, 440, 494, 523, 587, 659))); out = array.array('h')
    for n in noten.split():
        s = int(R * schlag * float(n[1:] or 1)); f = H.get(n[0], 0)
        out.extend(int(9000 * min(1, i / 150) * math.exp(-i / R * 2.2) * min(1, (s - i) / 200) * (math.sin(2 * math.pi * f * i / R) + .35 * math.sin(4 * math.pi * f * i / R) + .12 * math.sin(6 * math.pi * f * i / R))) if f else 0 for i in range(s))
    return out


def gemurmel(sek, seed):
    """sounds like somebody who tells something in the next room"""
    z = random.Random(seed); out = array.array('h'); V = ((730, 1090), (270, 2290), (300, 870), (530, 1840), (570, 840))
    while len(out) < sek * R:
        for _ in range(z.randint(3, 8)):
            n, f, (a, b) = int(R * z.uniform(.1, .26)), z.uniform(170, 230), z.choice(V); T = [(k * f, 1 / (1 + ((k * f - a) / 100) ** 2) + .5 / (1 + ((k * f - b) / 150) ** 2)) for k in range(1, 14)]
            out.extend(int(9000 * min(1, i / 300, (n - i) / 300) * sum(g * math.sin(2 * math.pi * q * i / R) for q, g in T if g > .02)) for i in range(n)); out.extend([0] * int(R * z.uniform(.02, .07)))
        out.extend([0] * int(R * z.uniform(.2, .6)))
    return out


def wav(pfad, d):
    os.makedirs(os.path.dirname(pfad), exist_ok=True)
    with wave.open(pfad, 'wb') as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(R); w.writeframes(d.tobytes())


def png(pfad, farbe):
    n = 200; roh = b''.join(b'\0' + bytes(c for x in range(n) for c in farbe(x, y)) for y in range(n)); t = lambda k, d: struct.pack('>I', len(d)) + k + d + struct.pack('>I', zlib.crc32(k + d))
    open(pfad, 'wb').write(b'\x89PNG\r\n\x1a\n' + t(b'IHDR', struct.pack('>IIBBBBB', n, n, 8, 2, 0, 0, 0)) + t(b'IDAT', zlib.compress(roh)) + t(b'IEND', b''))


def note_bild(x, y):
    if (x - 62) ** 2 + ((y - 142) * 1.3) ** 2 < 24 ** 2 or (x - 136) ** 2 + ((y - 128) * 1.3) ** 2 < 24 ** 2 or (78 < x < 87 and 50 < y < 142) or (152 < x < 161 and 36 < y < 128) or (78 < x < 161 and 0 < y - 50 + (x - 78) * .17 < 20): return 27, 26, 58
    return (255, 194, 46) if (x // 25 + y // 25) % 2 else (247, 168, 196)


def pdf(pfad):
    """two pages: the first one with a lot of words, the second one is the red front"""
    def strom(s): return b'<< /Length %d >>\nstream\n' % len(s) + s + b'\nendstream'
    o = [b'<< /Type /Catalog /Pages 2 0 R >>', b'<< /Type /Pages /Kids [3 0 R 4 0 R] /Count 2 >>'] + [b'<< /Type /Page /Parent 2 0 R /MediaBox [0 0 300 300] /Contents %d 0 R /Resources << /Font << /F 7 0 R >> >> >>' % k for k in (5, 6)]
    o += [strom(b'0 0 1 rg 0 0 300 300 re f 1 g BT /F 12 Tf 20 250 Td (1 Es war einmal 2 Der Wald 3 Das Fest 4 Ende gut) Tj ET'), strom(b'0.9 0.1 0.1 rg 0 0 300 300 re f'), b'<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>']; d, wo = b'%PDF-1.4\n', []
    for i, x in enumerate(o, 1): wo.append(len(d)); d += b'%d 0 obj\n' % i + x + b'\nendobj\n'
    n = len(d); open(pfad, 'wb').write(d + b'xref\n0 %d\n0000000000 65535 f \n' % (len(o) + 1) + b''.join(b'%010d 00000 n \n' % x for x in wo) + b'trailer << /Size %d /Root 1 0 R >>\nstartxref\n%d\n%%%%EOF\n' % (len(o) + 1, n))


def tool(*args):
    out, alt = io.StringIO(), sys.argv; sys.argv = ['hoerbuch.py', *map(str, args)]
    try:
        with contextlib.redirect_stdout(out): r = h.main()
    except h.Fehler as e: r, _ = 1, out.write(str(e))
    finally: sys.argv = alt
    return r, out.getvalue()


def bilanz(info): return [sum(info['ms'][:p]) / 1000 for _, p in info['kapitel']]


def messen(ordner):
    t = h.ff('-i', 'concat:' + '|'.join(sorted(glob.glob(ordner + '/*.MP3'))), '-af', 'ebur128=peak=true:framelog=quiet', '-f', 'null', '-', text=True)
    return h.lautheit(t), float(re.findall(r'Peak:\s+(-?[\d.]+)', t)[-1])


def main():
    try: h.FF = h.finde_ffmpeg()
    except h.Fehler as e: print(e, '\nThe test of the audiobook tool is left out.'); return 0
    with tempfile.TemporaryDirectory() as tmp:
        q, z = os.path.join(tmp, 'Quelle'), os.path.join(tmp, 'Ziel')
        jakob = [('01 Bruder Jakob!.wav', melodie('c d e c c d e c e f g2 e f g2 g.5 a.5 g.5 f.5 e c g.5 a.5 g.5 f.5 e c c g c2 c g c2 p')), ('02 Alle meine Entchen – im Teich.wav', melodie('c d e f g2 g2 a a a a g4 a a a a g4 f f f f e2 e2 d d d d c4 p')), ('03 Morgen, Kinder….wav', melodie('c c g g a a g2 f f e e d d c2 g g f f e e d2 g g f f e e d2 c c g g a a g2 f f e e d d c2 p'))]
        for titel, kap, laut in (('Die Spieldose - drei kleine Lieder', jakob, 1), ('Käpt’n Knöpfchen erzählt', [('1 Hinter dem Deich.wav', gemurmel(26, 1)), ('2 Der große Wind.wav', gemurmel(20, 2)), ('10 Ende gut, alles gut !.wav', gemurmel(12, 3))], .12)):
            b = os.path.join(q, titel); ganz = array.array('h')
            for n, d in kap: d = array.array('h', (int(v * laut) for v in d)); wav(os.path.join(b, titel + ' - Kapitel', n), d); ganz.extend(d)
            wav(os.path.join(b, titel + ' - komplett.wav'), ganz)
        png(os.path.join(q, 'Die Spieldose - drei kleine Lieder', 'Cover.png'), note_bild); pdf(os.path.join(q, 'Käpt’n Knöpfchen erzählt', 'Heft - Cover.pdf'))
        vorher = {p: (os.path.getsize(p), os.path.getmtime(p)) for p in glob.glob(q + '/**', recursive=True)}
        r, t = tool(q, '--ziel', z, '--stufe', 'klein'); check(r == 0 and t.count('Kapitel passen') == 2, t)
        info = {os.path.basename(d): json.load(open(d + '/BUCH.TXT', encoding='utf8')) for d in glob.glob(z + '/*') if os.path.isdir(d)}; check(len(info) == 2, 'two books')
        for d, b in info.items():
            check(re.fullmatch('[A-Z0-9]{1,8}', d), d); fs = sorted(f for f in os.listdir(os.path.join(z, d)) if f.endswith('.MP3')); check(all(re.fullmatch(r'\d{3}\.MP3', f) for f in fs) and len(fs) == len(b['ms']) == 3, fs)
            soll = [sum(len(x) for _, x in jakob[:i]) / R for i in range(3)] if 'Spieldose' in b['name'] else None
            if soll: check(all(abs(a - s) < .3 for a, s in zip(bilanz(b), soll)), (bilanz(b), soll)); check([k[0] for k in b['kapitel']] == ['Bruder Jakob!', 'Alle meine Entchen: im Teich', 'Morgen, Kinder...'] and b['name'] == 'Die Spieldose: drei kleine Lieder', b['kapitel'])
            else: check([k[0] for k in b['kapitel']] == ['Hinter dem Deich', 'Der große Wind', 'Ende gut, alles gut!'] and b['name'] == "Käpt'n Knöpfchen erzählt", (b['name'], b['kapitel']))
            for i, n in enumerate(b['ms']): e = h.laenge(os.path.join(z, d, f'{i + 1:03}.MP3')); check(n / 1000 - .01 <= e < n / 1000 + .15, (d, i, n, e))
            l, s = messen(os.path.join(z, d)); check(abs(l - h.LAUT) < 1.6 and s < 0, (d, 'LUFS', l, 'peak', s))
            check(len(b['bild']) == 2 * 5032 or not shutil.which('pdftoppm'), (d, 'picture', len(b['bild'])))
            if b['bild'] and 'Knöpf' in b['name']: c = struct.unpack('<H', bytes.fromhex(b['bild'])[2 * (int(b['bild'][64:66], 16) & 15):][:2])[0]; check(c >> 11 > 24 and (c & 31) < 6, 'the red page of the PDF')
        check({p: (os.path.getsize(p), os.path.getmtime(p)) for p in vorher} == vorher, 'the source has changed'); check(open(z + '/.gitignore').read().strip().endswith('*'), '.gitignore')
        liste = open(z + '/LISTE.BIN', 'rb').read(); w = struct.unpack(f'<{len(liste) // 4}I', liste); check(w[0] == 0x484C574F and w[1] == len(liste) and w[2] == zlib.adler32(liste[12:]) and w[4] == 2, 'list')
        r, t = tool(q, '--ziel', z, '--stufe', 'klein'); check(r == 0 and t.count('war schon fertig') == 2, t)
        os.makedirs(os.path.join(ROOT, 'build'), exist_ok=True); open(os.path.join(ROOT, 'build/test_liste.bin'), 'wb').write(liste)
        files = {'LISTE.BIN': liste, **{f'{d}\\{i + 1:03}.MP3': open(os.path.join(z, d, f'{i + 1:03}.MP3'), 'rb').read() for d in info for i in range(3)}}
        with open(os.path.join(ROOT, 'page/owl-books.js'), 'w') as f: f.write('// Two small books for the simulator: folk songs and invented murmuring, made by sim/test_hoerbuch.py with tools/hoerbuch.py\nconst OWL_BOOKS = ' + json.dumps({k: base64.b64encode(v).decode() for k, v in files.items()}) + ';\n')
        print(f'page/owl-books.js: {sum(map(len, files.values())) // 1024} KB of sound and pictures')

        # ---- lengths that do not fit: eight seconds of something else in front. The chapters are found by their sound,
        # and a beginning shorter than half a minute belongs to the first one
        b = os.path.join(tmp, 'Anders'); vor = gemurmel(8, 9); ganz = array.array('h', vor)
        for n, d in jakob + [('04 Reden.wav', gemurmel(30, 4))]: wav(os.path.join(b, 'Kapitel', n), d); ganz.extend(d); ganz.extend([0] * int(R * 1.7))
        wav(os.path.join(b, 'x komplett.wav'), ganz); r, t = tool(b, '--ziel', os.path.join(tmp, 'z2'), '--stufe', 'klein'); check(r == 0 and 'am Klang gefunden' in t, t)
        i2 = json.load(open(glob.glob(os.path.join(tmp, 'z2/*/BUCH.TXT'))[0], encoding='utf8')); soll = [0] + [(len(vor) + sum(len(x) for _, x in jakob[:i])) / R + 1.7 * i for i in range(1, 4)]; ist = bilanz(i2)
        check(len(ist) == 4 and all(abs(a - s) < .35 for a, s in zip(ist, soll)), (ist, soll)); os.remove(glob.glob(b + '/Kapitel/02*')[0]); wav(os.path.join(b, 'Kapitel', '02 Fremd.wav'), gemurmel(40, 77)); r, t = tool(b, '--ziel', os.path.join(tmp, 'z2')); check(r == 1 and 'passt nicht' in t, t)

        # ---- one long file with pauses: cut into pieces, always inside of a pause
        lang = os.path.join(tmp, 'Lange Reise.mp3'); h.ff('-f', 'lavfi', '-i', 'aevalsrc=.3*sin(2*PI*220*t+3*sin(2*PI*5*t))*lt(mod(t\\,7)\\,6.2):s=22050:d=1500', '-b:a', '64k', '-y', lang)
        for stufe, (rate, kbit) in h.STUFEN.items():
            zz = os.path.join(tmp, 'l' + stufe); r, t = tool(lang, '--ziel', zz, '--stufe', stufe); d = [x for x in glob.glob(zz + '/*') if os.path.isdir(x)][0]; i3 = json.load(open(d + '/BUCH.TXT', encoding='utf8')); mb = sum(os.path.getsize(f) for f in glob.glob(d + '/*.MP3')) / 1e6 / (sum(i3['ms']) / 3.6e6)
            print(f'{stufe:7} {rate} Hz, {kbit} kbit/s: calculated {kbit * .45:.1f} MB per hour, measured {mb:.1f}'); check(abs(mb - kbit * .45) < .2 and max(i3['ms']) <= 341000 and len(i3['ms']) == 5, (mb, i3['ms']))
            for g in [sum(i3['ms'][:k]) / 1000 for k in range(1, 5)]: check(6.15 < (g + .16) % 7 < 7.05 or (g + .16) % 7 < .06, ('not in a pause', g % 7))
        # ---- things that are no book
        open(os.path.join(tmp, 'kaputt.mp3'), 'wb').write(b'kein Ton' * 99); r, t = tool(os.path.join(tmp, 'kaputt.mp3'), '--ziel', z); check(r == 1 and 'keine Tondatei' in t, t)
        wav(os.path.join(tmp, 'still.wav'), array.array('h', [0] * R * 3)); r, t = tool(os.path.join(tmp, 'still.wav'), '--ziel', z); check(r == 1 and 'still' in t, t); r, t = tool(os.path.join(tmp, 'gibtesnicht'), '--ziel', z); check(r == 1, t)
        shutil.rmtree(os.path.join(z, sorted(info)[0])); r, t = tool('--ziel', z); check(r == 0 and struct.unpack_from('<I', open(z + '/LISTE.BIN', 'rb').read(), 16)[0] == 1, 'list without the deleted book')
        for a, b in (('A – b', 'A: b'), ('Wo ? Da !!', 'Wo? Da!!'), ('été', 'été'), ('\u4e2d Pin\u0303ata', 'Pi\xf1ata'), ('„Ja”', '„Ja“')): check(h.schoen(a) == b, (a, h.schoen(a)))
        check(all(h.zeilen(h.buchtitel(x), 'F14', 122)[0] <= 4 and h.breite(h.kapiteltitel(x), 'F14') <= 232 for x in ('Der sehr lange Name eines Buches, der niemals auf die kleine Uhr passen wird', 'Donaudampfschifffahrtsgesellschaft', 'x' * 300)), 'long names')
    print(f'{bad} checks FAILED' if bad else 'audiobook tool: all checks passed'); return bool(bad)


if __name__ == '__main__': sys.exit(main())
