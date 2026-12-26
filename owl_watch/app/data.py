# SPDX-License-Identifier: GPL-3.0-or-later
"""What the files of the watch mean: the saved block with notes, painted face and memos (stock/speicher.h, fields.json), the list and the covers of the books, sound. No window here."""
import base64, json, os, shutil, struct, subprocess, sys, time, zlib
HERE = os.path.dirname(os.path.realpath(__file__)); FIELDS = list(json.load(open(HERE + '/fields.json')).values())
SAVE_MAGIC = 0x53574C4F                                                       # P_MAGIC in stock/speicher.h
MONTHS = 'Januar Februar März April Mai Juni Juli August September Oktober November Dezember'.split()


def png(w, h, rgb):
    """24 bit colours as a PNG file"""
    raw = b''.join(b'\0' + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h)); c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    return b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(raw, 9)) + c(b'IEND', b'')


def block(files):
    """the newest whole one of UHR.A and UHR.B (bytes or None), as stock/speicher.h chooses it. Gives (fields, block) or None"""
    best = None
    for d in files:
        if not d or len(d) < 16: continue
        magic, size, count, want = struct.unpack_from('<4I', d); s = 0
        if magic != SAVE_MAGIC or len(d) != 16 + size or size % 4: continue
        for x in struct.unpack(f'<{size // 4}I', d[16:]): s = ((s << 5 | s >> 27) + x) & 0xFFFFFFFF
        if s == want and (best is None or 0 < (count - best[0]) & 0xFFFFFFFF < 1 << 31): best = count, d[16:]
    if not best: return None
    for f in FIELDS:
        if f['size'] + 3 & ~3 == len(best[1]) and struct.unpack_from('<I', best[1])[0] == f['magic']: return f, best[1]
    raise ValueError('Diese Uhr hat eine Software, deren gespeicherte Daten diese App noch nicht kennt.')


def picture(d, at, w, h, bits, colours, zoom=4):
    """points of 2 or 4 bits, the first one in the low bits, as in core/owl.c points()"""
    per, mask, rows = 8 // bits, (1 << bits) - 1, []; rgb = [struct.pack('>I', c)[1:] for c in colours]
    for y in range(h):
        row = b''.join(rgb[(d[at + (y * w + x) // per] >> (y * w + x) % per * bits & mask) % len(rgb)] * zoom for x in range(w)); rows.append(row * zoom)
    return png(w * zoom, h * zoom, b''.join(rows))


def drawings(f, d):
    """[(title, file name, png)] of the notes that are not empty, and of the painted clock face"""
    out, n = [], f['note']
    for i in range(n['count']):
        at = n['at'] + i * n['each']
        if any(d[at:at + n['each']]): out.append((f'Notiz {i + 1}', f'Notiz {i + 1}', picture(d, at, n['width'], n['height'], n['bits'], n['colours'])))
    p = f['paint']
    if d[p['painted']]: out.append(('Gemaltes Zifferblatt', 'Zifferblatt', picture(d, p['at'], p['width'], p['height'], p['bits'], p['colours'])))
    return out


def memos(f, d):
    """[{slot, secs, when, name}], the newest first as on the watch"""
    m, out = f['memo'], []
    for i in range(m['count']):
        v = {k: d[m['at'] + i * m['each'] + m[k]] for k in ('used', 'secs', 'slot', 'hour', 'minute', 'day', 'month')}
        if v['used'] == 1 and v['month'] < 12: out.append({'slot': v['slot'], 'secs': v['secs'], 'when': f'{v["day"]}. {MONTHS[v["month"]]}, {v["hour"]}:{v["minute"]:02}', 'name': f'Sprachmemo {v["month"] + 1:02}-{v["day"]:02} {v["hour"]:02}.{v["minute"]:02}'})
    return out


# ---------- books
def cover(b):
    """16 colours of 16 bits, then 5000 bytes with two points each, the left one in the low half (tools/hoerbuch.py). Gives 100 x 100 points with 3 bytes, or None"""
    if len(b) != 5032: return None
    pal = [bytes((v >> 8 & 0xF8, v >> 3 & 0xFC, v << 3 & 0xF8)) for v in struct.unpack('<16H', b[:32])]; return b''.join(pal[x & 15] + pal[x >> 4] for x in b[32:])


def prepared(folder):
    """the books that tools/hoerbuch.py has made on this computer: [{folder, name, minutes, size, cover}]"""
    out = []
    for f in sorted(os.listdir(folder)) if os.path.isdir(folder) else ():
        try: b = json.load(open(os.path.join(folder, f, 'BUCH.TXT'), encoding='utf8')); out.append({'folder': f, 'name': b['name'], 'minutes': sum(b['ms']) / 60000, 'size': sum(b['bytes']), 'cover': bytes.fromhex(b['bild'])})
        except (OSError, ValueError, KeyError): pass
    return sorted(out, key=lambda b: b['name'].casefold())


def listed(d):
    """what LISTE.BIN of the watch names: {folder: title}"""
    w = struct.unpack(f'<{len(d) // 4}I', d) if len(d) >= 40 and len(d) % 4 == 0 else (0,)
    if w[0] != 0x484C574F or w[1] != len(d) or w[2] != zlib.adler32(d[12:]): return {}
    text = lambda a: d[a:d.index(b'\0', a)].decode('utf8', 'replace'); return {text(q[1]): text(q[0]) for i in range(w[4]) for q in [w[(w[5] + 32 * i) // 4:][:8]]}


# ---------- sound
def ffmpeg():
    for p in (os.environ.get('FFMPEG'), shutil.which('ffmpeg'), *sorted((os.path.join(d, x) for d in [os.path.expanduser('~/.cache/owl-tools/ffm/imageio_ffmpeg/binaries')] if os.path.isdir(d) for x in os.listdir(d) if x.startswith('ffmpeg')), reverse=True)):
        if p and os.path.exists(p): return p


def wav(amr, to):
    """a memo as a WAV file that every program can play. False if neither ffmpeg nor GStreamer can do it"""
    f = ffmpeg()
    if f and subprocess.run([f, '-y', '-v', 'error', '-i', amr, to], capture_output=True).returncode == 0: return True
    g = shutil.which('gst-launch-1.0')
    return bool(g) and subprocess.run([g, '-q', 'filesrc', f'location={amr}', '!', 'decodebin', '!', 'audioconvert', '!', 'wavenc', '!', 'filesink', f'location={to}'], capture_output=True).returncode == 0


def when(day, hour):
    """the time of a file in a FAT file system, as seconds. 0: none"""
    try: return time.mktime((1980 + (day >> 9), day >> 5 & 15, day & 31, hour >> 11, hour >> 5 & 63, (hour & 31) * 2, 0, 0, -1)) if day else 0
    except (ValueError, OverflowError): return 0
