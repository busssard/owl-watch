#!/usr/bin/env python3
"""Macht aus Hörbüchern und Musik kleine Dateien für die Uhr. Braucht Python 3 und ffmpeg, für Titelbilder aus einer PDF auch pdftoppm.

  python3 tools/hoerbuch.py QUELLE [--stufe klein|mittel|gut] [--ziel ORDNER]

QUELLE ist eine Datei (mp3, m4a, m4b, ogg, wav, flac), der Ordner eines Buches oder ein Ordner mit vielen Büchern. In der Quelle wird nie etwas geändert.
Ordner eines Buches, alles außer dem Ton darf fehlen:
  ... komplett.mp3       der Ton. Fehlt so eine Datei, werden alle Tondateien im Ordner nacheinander genommen, jede ist ein Kapitel
  ... Kapitel/           01 Name.mp3, 02 Name.mp3: daraus kommen Namen und Längen der Kapitel. Sonst gelten Kapitel, die in der Datei stehen
  ... Cover.pdf          oder .jpg, .png: das Titelbild
Heraus kommt ZIEL/LISTE.BIN mit Titeln, Kapiteln und Bildern und für jedes Buch ein Ordner mit 001.MP3, 002.MP3 und so weiter.
Auf die Uhr bringt sie linux/buecher (nach E:\\OWL\\HOEREN), siehe docs/BOOKS.md. Ohne QUELLE wird nur die Liste neu gebaut, zum Beispiel wenn ein Ordner gelöscht wurde.

Why pieces: the player of the original software finds a place by walking through the file from its beginning, frame by frame. In a book of 45 minutes that
is 20 MB of reading. So a chapter above 6 minutes is cut into pieces of at most 5 minutes, always at the quietest moment nearby.
Why MP3: the decoder of the original software was run on the PC with files of all nine sampling rates and gave the same sound as ffmpeg.
"""
import argparse, array, json, math, os, re, shutil, struct, subprocess, sys, tempfile, unicodedata, zlib
from concurrent.futures import ThreadPoolExecutor
sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.realpath(__file__)); sys.path.insert(0, HERE)
from inhalt import fonts, place

STUFEN = {'klein': (22050, 32), 'mittel': (32000, 64), 'gut': (44100, 96)}      # sampling rate, kbit/s, always one channel
LAUT, SPITZE = -18.0, 0.708                                  # the same loudness for every book (LUFS), and no peak above -3 dB: made for the ears of children
LANG, STUECK, SUCHE = 360, 300, 20                           # seconds: a longer chapter is cut, into pieces of this size, the quiet place is looked for this far
BILD, FARBEN = 100, 16                                       # the picture: 100 x 100 points, 16 colours, 4 bits for a point
TON, FOTO = ('.mp3', '.m4a', '.m4b', '.ogg', '.oga', '.opus', '.wav', '.flac'), ('.jpg', '.jpeg', '.png')
MAX_BUCH, MAX_KAPITEL, MAX_STUECK = 24, 99, 400              # core/hoeren.h knows the same numbers
STAND = 2                                                    # one more here makes all books again


class Fehler(Exception):
    pass


# ---------- programs from outside ----------
def finde_ffmpeg():
    p = os.environ.get('FFMPEG') or shutil.which('ffmpeg')
    if not p:
        try:
            import imageio_ffmpeg
            p = imageio_ffmpeg.get_ffmpeg_exe()
        except Exception:
            raise Fehler('Es fehlt ffmpeg: entweder "sudo apt install ffmpeg", oder ohne Rechte "uv pip install --target ~/ffm imageio-ffmpeg" und dann mit PYTHONPATH=~/ffm starten.')
    return p


def ff(*args, ein=None, text=False):
    r = subprocess.run([FF, '-nostdin' if ein is None else '-hide_banner', '-hide_banner', *map(str, args)], capture_output=True, **({'stdin': subprocess.DEVNULL} if ein is None else {'input': ein}))
    if r.returncode and not text:
        raise Fehler('ffmpeg: ' + (r.stderr.decode('utf8', 'replace').strip().split('\n') or ['?'])[-1])
    return r.stderr.decode('utf8', 'replace') if text else r.stdout


def laenge(pfad):
    m = re.search(r'Duration: (\d+):(\d+):([\d.]+)', ff('-i', pfad, text=True))
    if not m:
        raise Fehler(f'{os.path.basename(pfad)} ist keine Tondatei, die ffmpeg versteht.')
    return int(m[1]) * 3600 + int(m[2]) * 60 + float(m[3])


# ---------- names ----------
def schoen(s):
    """a name as the watch can show it: Latin 1, a colon instead of a dash, no space before a mark"""
    s = unicodedata.normalize('NFC', s).replace('_', ' ')
    for a, b in (('\u2026', '...'), ('\u2019', "'"), ('\u2018', "'"), ('\u201a', "'"), ('\u201d', '\u201c'), ('\u00bb', '\u201c'), ('\u00ab', '\u201e'), ('\u2010', '-'), ('\u2011', '-')):
        s = s.replace(a, b)
    s = re.sub(r'\s+[-\u2013\u2014]\s+', ': ', s); s = re.sub(r'[\u2013\u2014]', '-', s); s = re.sub(r'\s+([!?.,:;])', r'\1', s)
    s = ''.join(c if place(c) is not None else ''.join(d for d in unicodedata.normalize('NFKD', c) if place(d) is not None) for c in s)
    return re.sub(r'\s+', ' ', s).strip(' :-') or 'Ohne Namen'


def kapitelname(datei):
    return schoen(re.sub(r'^\s*\d{1,3}\s*[-.)_]*\s+', '', os.path.splitext(os.path.basename(datei))[0]))


F = fonts()
def breite(s, font): return sum(F[font][place(c) or 0] for c in s)
def zeilen(s, font, w):
    """as many lines as wrap() in core/gfx.c makes, and whether every word fits"""
    n, line = 1, ''
    for word in s.split(' '):
        neu = (line + ' ' + word).strip()
        if line and breite(neu, font) > w: n, line = n + 1, word
        else: line = neu
    return n, all(breite(x, font) <= w for x in s.split(' '))
def passend(s, n, w):
    """a title that does not fit into the n lines of its page gets shorter"""
    worte = []
    for x in s.split(' '):
        while breite(x, 'F14') > w: x = x[:-2] + '.' if x.endswith('.') else x[:-1] + '.'
        worte.append(x)
    s = ' '.join(worte)
    while zeilen(s, 'F14', w)[0] > n and ' ' in s: s = re.sub(r'[ .,:;!?]*\s\S+$', '', s[:-3] if s.endswith('...') else s) + '...'
    return s
def buchtitel(s): return passend(s, 4, 122)                  # beside the picture
def kapiteltitel(s): return passend(s, 1, 232)               # one line below it


def schluessel(titel): return zlib.crc32(('owl' + unicodedata.normalize('NFC', titel).casefold()).encode()) | 1
def ordnername(titel, key):
    """short, only A to Z and digits, always the same for the same title: KATZE3A7"""
    s = unicodedata.normalize('NFC', titel).casefold()
    for a, b in (('ä', 'ae'), ('ö', 'oe'), ('ü', 'ue'), ('ß', 'ss')): s = s.replace(a, b)
    w = [x for x in re.findall('[a-z]+', unicodedata.normalize('NFKD', s).encode('ascii', 'ignore').decode()) if x not in ('der', 'die', 'das', 'ein', 'eine', 'und', 'von', 'mit')]
    return (''.join(w) or 'buch')[:5].upper() + '%03X' % (key >> 4 & 0xFFF)


# ---------- what is in the folder of a book ----------
def zahl(p): return [int(x) if x.isdigit() else x.casefold() for x in re.split(r'(\d+)', os.path.basename(p))]
def dateien(ordner, arten): return sorted((os.path.join(ordner, f) for f in os.listdir(ordner) if f.lower().endswith(arten) and not f.startswith('.')), key=zahl)


def lesen(pfad):
    """gives title, sound files, chapters as (name, seconds or None), picture"""
    if os.path.isfile(pfad):
        laenge(pfad)
        t = re.search(r'^\s+title\s*: (.+)$', ff('-i', pfad, text=True).split('Stream #')[0].split('Chapter')[0], re.M)
        return schoen(t[1] if t else os.path.splitext(os.path.basename(pfad))[0]), [pfad], eingebaut(pfad), pfad
    ton = dateien(pfad, TON); ganz = [f for f in ton if 'komplett' in os.path.basename(f).casefold()]
    unter = [os.path.join(pfad, d) for d in sorted(os.listdir(pfad)) if 'kapitel' in d.casefold() and os.path.isdir(os.path.join(pfad, d))]
    kap = dateien(unter[0], TON) if unter else []
    if len(ganz) > 1: raise Fehler('Es gibt mehr als eine Datei mit "komplett" im Namen.')
    if not ton and kap: ton = kap                            # only single chapters: they are the book
    if not ton: raise Fehler('Hier ist keine Tondatei.')
    ton = ganz or ton
    if len(ton) == 1: k = [(kapitelname(f), laenge(f), f) for f in kap] if kap else eingebaut(ton[0])
    else: k = [(kapitelname(f), None, f) for f in ton]
    bild = [f for f in dateien(pfad, ('.pdf',) + FOTO)]; bild.sort(key=lambda f: 'cover' not in os.path.basename(f).casefold())
    return schoen(os.path.basename(os.path.normpath(pfad))), ton, k, bild[0] if bild else ton[0]


def eingebaut(pfad):
    """chapters inside of an m4b or mp3"""
    t = ff('-v', 'error', '-i', pfad, '-f', 'ffmetadata', '-').decode('utf8', 'replace'); out = []
    for c in t.split('[CHAPTER]')[1:]:
        g = lambda k, d: (re.search(rf'^{k}=(.*)$', c, re.M) or [0, d])[1]
        a, _, b = g('TIMEBASE', '1/1000').partition('/')
        out.append((schoen(re.sub(r'\\(.)', r'\1', g('title', f'Kapitel {len(out) + 1}'))), (int(g('END', 0)) - int(g('START', 0))) * int(a) / int(b), None))
    return out


# ---------- sound ----------
def pcm(pfad, rate, filter_='anull'): return array.array('h', ff('-v', 'error', '-i', pfad, '-map', '0:a:0', '-af', filter_, '-ac', 1, '-ar', rate, '-f', 's16le', '-'))
def lautheit(t):
    m = re.findall(r'I:\s+(-?[\d.]+|-inf|nan) LUFS', t); return float(m[-1]) if m and m[-1] not in ('-inf', 'nan') else -70.0


def ton_machen(quellen, rate, tmp):
    """one channel, without the deepest tones that this speaker cannot play, quiet and loud places closer together, every book equally loud. Gives the file
    with the samples and the length of each source in samples"""
    a, b, c = (os.path.join(tmp, x) for x in ('a.raw', 'b.raw', 'c.raw')); roh = ('-f', 's16le', '-ar', rate, '-ac', 1); teile = []
    with open(a, 'wb') as f:
        for q in quellen:
            f.write(ff('-v', 'error', '-i', q, '-map', '0:a:0', '-af', f'aformat=channel_layouts=mono,highpass=f=90,volume=-3dB,aresample={rate}', *roh, '-')); teile.append(f.tell() // 2 - sum(teile))
    if not sum(teile): raise Fehler('In der Tondatei ist kein Ton.')
    messen = 'ebur128=framelog=quiet'
    i = lautheit(ff('-y', *roh, '-i', a, '-af', messen, '-f', 'null', '-', text=True))
    if i < -60: raise Fehler('Die Tondatei ist still.')
    i = lautheit(ff('-y', *roh, '-i', a, '-af', f'volume={-20 - i:.2f}dB,acompressor=threshold=-27dB:ratio=2.5:attack=15:release=300:knee=6,{messen}', *roh, b, text=True)); os.remove(a)
    ff('-v', 'error', '-y', *roh, '-i', b, '-af', f'volume={LAUT - i:.2f}dB,alimiter=limit={SPITZE}:attack=5:release=80:level=false', *roh, c); os.remove(b)
    return c, teile


class Samples:
    """the finished sound on the disk, read in small parts"""
    def __init__(self, pfad, rate): self.f, self.rate, self.n = open(pfad, 'rb'), rate, os.path.getsize(pfad) // 2
    def lesen(self, a, n):
        a = max(0, a); self.f.seek(2 * a); return self.f.read(2 * max(0, min(n, self.n - a)))
    def leise(self, a, n, block):
        """loudness (mean of the absolute values) of blocks"""
        d = array.array('h', self.lesen(a, n)); return [sum(map(abs, d[i:i + block])) / block for i in range(0, len(d) - block + 1, block)]


def raender(s):
    """first and last sample that is more than silence, with a little air"""
    b = s.rate // 50; an = 0; aus = s.n
    for a in range(0, s.n, s.rate * 10):
        l = [i for i, v in enumerate(s.leise(a, s.rate * 10, b)) if v > 60]
        if l: an = max(0, a + (l[0] - 8) * b); break
    for a in range((s.n - 1) // (s.rate * 10) * s.rate * 10, -1, -s.rate * 10):
        l = [i for i, v in enumerate(s.leise(a, s.rate * 10, b)) if v > 60]
        if l: aus = min(s.n, a + (l[-1] + 25) * b); break
    return an, aus


def ruhig(s, mitte, weit):
    """the quietest 0.4 seconds near a place"""
    b = s.rate // 50; a = max(0, mitte - weit); l = s.leise(a, 2 * weit, b)
    if len(l) < 21: return mitte
    summe = [sum(l[:20])]
    for i in range(20, len(l)): summe.append(summe[-1] + l[i] - l[i - 20])
    k = min(range(len(summe)), key=lambda i: (summe[i] * 1.0 + abs(i - len(summe) / 2) * .01)); return a + (k + 10) * b


# ---------- where the chapters begin ----------
def huelle(d, rate, schritt):
    """how the loudness goes up and down, one value for each step"""
    n = rate // schritt; return [math.log(sum(map(abs, d[i:i + n])) / n + 8) for i in range(0, len(d) - n + 1, n)]


def aehnlich(a, b):
    n = min(len(a), len(b)); ma, mb = sum(a[:n]) / n, sum(b[:n]) / n; x = y = z = 0.0
    for i in range(n): p, q = a[i] - ma, b[i] - mb; x += p * q; y += p * p; z += q * q
    return x / math.sqrt(y * z) if y * z > 1e-9 else 0.0


def nach_klang(ganz, kap, gesamt):
    """the lengths do not fit: look where the first 20 seconds of every chapter sound the same as the complete file. Gives the borders in seconds"""
    R = 4000; d = pcm(ganz, R); grob, out, ab = huelle(d, R, 10), [], 0.0
    for k, (name, sek, datei) in enumerate(kap):
        probe = pcm(datei, R, 'atrim=end=20'); p = huelle(probe, R, 10)
        if len(p) < 20: raise Fehler(f'Das Kapitel "{name}" ist zu kurz, um es zu finden.')
        von = int(ab * 10); bis = min(len(grob) - 20, int((ab + (300 if k else 120)) * 10)); best = max(((aehnlich(p, grob[i:i + len(p)]), -i) for i in range(von, bis + 1)), default=(0, 0)); wo = -best[1] / 10
        fein = huelle(probe, R, 100); a0 = max(0, int((wo - .3) * R)); q = huelle(d[a0:a0 + 21 * R], R, 100)
        b2, i = max((aehnlich(fein[:1500], q[i:i + 1500]), i) for i in range(0, min(61, max(1, len(q) - 100))))
        if max(best[0], b2) < .8: raise Fehler(f'Das Kapitel "{name}" passt nicht zur kompletten Datei. Bitte den Ordner der Kapitel prüfen.')
        out.append(a0 / R + i / 100); ab = out[-1] + max(1.0, sek * .5)
    return [0.0 if out[0] < 3 else out[0]] + out[1:]


def kapitelgrenzen(ganz, kap, gesamt):
    """gives the beginning of every chapter in seconds, and how it was found"""
    if not kap: return [0.0], 'keine Kapitel'
    summe = sum(k[1] for k in kap); weg = gesamt - summe
    if abs(weg) <= 1 + .1 * len(kap) or not all(k[2] for k in kap):
        f = gesamt / summe if summe else 1; t, out = 0.0, []
        for k in kap: out.append(t); t += k[1] * (f if abs(weg) <= 1 + .1 * len(kap) else 1)
        return [min(x, max(0, gesamt - 1)) for x in out], f'Kapitel passen, {abs(weg):.2f} s Unterschied'
    return nach_klang(ganz, kap, gesamt), f'Längen passen nicht ({weg:+.1f} s), Kapitel am Klang gefunden'


# ---------- the picture ----------
def seite_mit_titelbild(pdf):
    """the front of a booklet has the fewest words. It can also be the right half of a double page"""
    info = subprocess.run(['pdfinfo', '-l', '99', pdf], capture_output=True).stdout.decode('utf8', 'replace') if shutil.which('pdfinfo') else ''
    masse = [(float(a), float(b)) for a, b in re.findall(r'size:\s+([\d.]+) x ([\d.]+) pts', info)][:8]
    if not masse or not shutil.which('pdftotext'): return 1, ''
    wahl = []
    for p, (w, h) in enumerate(masse, 1):
        for x, teil in ((w / 2, 'crop=iw/2:ih:iw/2:0,'), (0, 'crop=iw/2:ih:0:0,')) if w > 1.6 * h else ((0, ''),):
            feld = ['-x', int(x), '-y', 0, '-W', int(w / 2 if teil else w), '-H', int(h)]
            wahl.append((len(subprocess.run(['pdftotext', '-f', str(p), '-l', str(p), *map(str, feld), pdf, '-'], capture_output=True).stdout.split()), len(wahl), p, teil))
    return min(wahl)[2:]


def bild_machen(pfad, tmp):
    """16 colours of 16 bits, then 5000 bytes, two points in a byte, the left one in the low half. None: the watch shows a big letter"""
    teil = ''
    if pfad.lower().endswith('.pdf'):
        if not shutil.which('pdftoppm'):
            print('  Für das Titelbild aus der PDF fehlt pdftoppm ("sudo apt install poppler-utils"), das Buch bekommt solange einen großen Buchstaben.'); return None
        seite, teil = seite_mit_titelbild(pfad); ziel = os.path.join(tmp, 'seite')
        subprocess.run(['pdftoppm', '-png', '-singlefile', '-scale-to', '800', '-f', str(seite), '-l', str(seite), pfad, ziel], capture_output=True); pfad = ziel + '.png'
        if not os.path.exists(pfad): return None
    f = f"[0:v]{teil}crop='min(iw,ih)':'min(iw,ih)',scale={BILD}:{BILD}:flags=lanczos,format=rgb24,elbg=codebook_length={FARBEN}:nb_steps=20:seed=1:pal8=1"
    try: d = ff('-v', 'error', '-i', pfad, '-filter_complex', f, '-frames:v', 1, '-f', 'rawvideo', '-')
    except Fehler: return None
    n = BILD * BILD
    if len(d) != n + 1024 or max(d[:n]) >= FARBEN: return None
    pal = [d[n + 4 * i + 2] >> 3 << 11 | d[n + 4 * i + 1] >> 2 << 5 | d[n + 4 * i] >> 3 for i in range(FARBEN)]
    return struct.pack(f'<{FARBEN}H', *pal) + bytes(d[i] | d[i + 1] << 4 for i in range(0, n, 2))


# ---------- one book ----------
def stempel(pfade): return [[os.path.basename(p), os.path.getsize(p), int(os.path.getmtime(p))] for p in pfade]


def buch(pfad, ziel, stufe, bildwunsch=None):
    titel, ton, kap, bild = lesen(pfad); bild = bildwunsch or bild
    key = schluessel(titel); name = ordnername(titel, key); ordner = os.path.join(ziel, name); zettel = os.path.join(ordner, 'BUCH.TXT')
    alles = [STAND, stufe, stempel(ton + [k[2] for k in kap if k[2]] + [bild])]
    try:
        alt = json.load(open(zettel, encoding='utf8'))
        if alt['quelle'] == alles and all(os.path.getsize(os.path.join(ordner, f'{i + 1:03}.MP3')) == n for i, n in enumerate(alt['bytes'])): return alt, True
    except (OSError, ValueError, KeyError): pass
    rate, kbit = STUFEN[stufe]
    with tempfile.TemporaryDirectory(prefix='hoerbuch') as tmp:
        roh, teile = ton_machen(ton, rate, tmp); s = Samples(roh, rate); gesamt = s.n / rate
        if len(ton) > 1: grenzen, wie = [sum(teile[:i]) / rate for i in range(len(teile))], f'{len(ton)} Dateien nacheinander'
        else: grenzen, wie = kapitelgrenzen(ton[0], kap, gesamt)
        namen = [k[0] for k in kap] or [titel]
        if len(namen) > MAX_KAPITEL: raise Fehler(f'Das sind {len(namen)} Kapitel, mehr als {MAX_KAPITEL} kann die Uhr nicht.')
        an, aus = raender(s); anfang = [max(an, min(aus, round(g * rate))) for g in grenzen]; anfang[0] = an if grenzen[0] * rate < an + rate * 30 else anfang[0]
        schnitte, kapitel = [], []
        if anfang[0] > an: anfang.insert(0, an); namen.insert(0, 'Anfang')
        for i, a in enumerate(anfang):
            e = anfang[i + 1] if i + 1 < len(anfang) else aus; kapitel.append([namen[i], len(schnitte)])
            n = math.ceil((e - a) / rate / STUECK) if e - a > LANG * rate else 1
            c = [a] + [ruhig(s, a + (e - a) * k // n, SUCHE * rate) for k in range(1, n)] + [e]
            schnitte += [(c[k], c[k + 1]) for k in range(n)]
        if len(schnitte) > MAX_STUECK: raise Fehler(f'Das Buch ist zu lang: {gesamt / 3600:.0f} Stunden.')
        neu = os.path.join(tmp, 'neu'); os.mkdir(neu)
        def eins(i):
            d = s_lesen(schnitte[i])
            with open(os.path.join(neu, f'{i + 1:03}.MP3'), 'wb') as f:
                f.write(ff('-v', 'error', '-f', 's16le', '-ar', rate, '-ac', 1, '-i', '-', '-c:a', 'libmp3lame', '-b:a', f'{kbit}k', '-compression_level', 2, '-write_xing', 0, '-id3v2_version', 0, '-map_metadata', -1, '-f', 'mp3', '-', ein=d)); return f.tell()
        def s_lesen(x):
            with open(roh, 'rb') as f: f.seek(2 * x[0]); return f.read(2 * (x[1] - x[0])) or b'\0' * 2
        with ThreadPoolExecutor(min(8, os.cpu_count() or 2)) as p: groesse = list(p.map(eins, range(len(schnitte))))
        s.f.close(); b = bild_machen(bild, tmp)
        info = {'name': titel, 'key': key, 'kapitel': kapitel, 'ms': [round((e - a) * 1000 / rate) for a, e in schnitte], 'bytes': groesse, 'bild': b.hex() if b else '', 'wie': wie, 'stufe': stufe, 'quelle': alles}
        shutil.rmtree(ordner, ignore_errors=True); shutil.move(neu, ordner)
    with open(zettel, 'w', encoding='utf8') as f: json.dump(info, f, ensure_ascii=False)
    return info, False


# ---------- the list for the watch ----------
def liste(buecher):
    """32 bit numbers, little endian: OWLH, size, check sum (Adler 32 from byte 12), 1, then count and place of books, chapters and pieces.
    book: title, folder, key, first chapter, chapters, first piece, pieces, picture (0: none). chapter: name, first piece in this book. piece: milliseconds"""
    buecher = sorted(buecher, key=lambda x: x[1]['name'].casefold())[:MAX_BUCH]
    nk, ns = sum(len(b['kapitel']) for _, b in buecher), sum(len(b['ms']) for _, b in buecher)
    pb = 40; pk = pb + 32 * len(buecher); ps = pk + 8 * nk; pp = ps + 4 * ns; bilder = b''.join(bytes.fromhex(b['bild']) for _, b in buecher); texte, wo = bytearray(), {}
    def t(s):
        if s not in wo: wo[s] = pp + len(bilder) + len(texte); texte.extend(s.encode() + b'\0')
        return wo[s]
    kopf, kap, st, bild = [], [], [], pp
    for ordner, b in buecher:
        kopf += [t(buchtitel(b['name'])), t(ordner), b['key'], len(kap) // 2, len(b['kapitel']), len(st), len(b['ms']), bild if b['bild'] else 0]; bild += len(b['bild']) // 2
        for n, erstes in b['kapitel']: kap += [t(kapiteltitel(n)), erstes]
        st += b['ms']
    texte.extend(b'\0' * (-len(texte) % 4 or 4)); z = [1, len(buecher), pb, nk, pk, ns, ps, *kopf, *kap, *st]
    rumpf = struct.pack(f'<{len(z)}I', *z) + bilder + texte
    return struct.pack('<4sII', b'OWLH', len(rumpf) + 12, zlib.adler32(rumpf)) + rumpf


def main():
    global FF
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('quelle', nargs='?'); a.add_argument('--stufe', choices=STUFEN, default='mittel'); a.add_argument('--bild', help='ein anderes Titelbild, nur bei einem einzelnen Buch')
    a.add_argument('--ziel', default=os.path.normpath(os.path.join(HERE, '../../hoerbuch'))); a = a.parse_args()
    FF = finde_ffmpeg(); fehler = 0
    os.makedirs(a.ziel, exist_ok=True)
    if not os.path.exists(os.path.join(a.ziel, '.gitignore')): open(os.path.join(a.ziel, '.gitignore'), 'w').write('# private copies, never into git\n*\n')
    if a.quelle:
        if not os.path.exists(a.quelle): raise Fehler(f'{a.quelle} gibt es nicht.')
        q = os.path.abspath(a.quelle); viele = os.path.isdir(q) and not dateien(q, TON) and not any('kapitel' in d.casefold() for d in os.listdir(q))
        quellen = [os.path.join(q, d) for d in sorted(os.listdir(q)) if os.path.isdir(os.path.join(q, d)) and d != 'System Volume Information' and not d.startswith('.')] if viele else [q]
        if not quellen: raise Fehler('Hier ist kein Hörbuch.')
        for p in quellen:
            try:
                b, war_da = buch(p, a.ziel, a.stufe, a.bild if len(quellen) == 1 else None)
                print(f'{b["name"]}: {"war schon fertig" if war_da else b["wie"]}, {len(b["kapitel"])} Kapitel in {len(b["ms"])} Dateien{"" if b["bild"] else ", ohne Bild"}', flush=True)
            except Fehler as e: print(f'{os.path.basename(p)}: {e}'); fehler = 1
    alle = []
    for d in sorted(os.listdir(a.ziel)):
        try: alle.append((d, json.load(open(os.path.join(a.ziel, d, 'BUCH.TXT'), encoding='utf8'))))
        except (OSError, ValueError): pass
    if len(alle) > MAX_BUCH: print(f'Auf die Uhr passen {MAX_BUCH} Bücher, {len(alle) - MAX_BUCH} fehlen in der Liste.')
    d = liste(alle); open(os.path.join(a.ziel, 'LISTE.BIN'), 'wb').write(d)
    print(f'\n{"Buch":42} {"Minuten":>8} {"MB":>7} {"MB je Stunde":>13}  Stufe'); sm = sb = 0
    for _, b in alle:
        m, g = sum(b['ms']) / 60000, sum(b['bytes']) / 1e6; sm += m; sb += g
        print(f'{b["name"][:42]:42} {m:8.1f} {g:7.1f} {g / m * 60:13.1f}  {b["stufe"]}')
    if alle: print(f'{"Zusammen":42} {sm:8.1f} {sb:7.1f} {sb / sm * 60:13.1f}\nListe: {len(d)} Bytes. Auf die Uhr damit:  sudo ./linux/buecher schreiben  (sie gehören nach E:\\OWL\\HOEREN).')
    return fehler


if __name__ == '__main__':
    try: sys.exit(main())
    except Fehler as e: print(e); sys.exit(1)
    except KeyboardInterrupt: sys.exit(130)
