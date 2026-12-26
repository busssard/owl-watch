# SPDX-License-Identifier: GPL-3.0-or-later
"""The window: five pages, and below them one panel that leads through whatever is going on with the watch. All that touches the watch goes through the helper."""
import base64, glob, os, re, subprocess, sys, tempfile, threading, time
import gi
gi.require_version('Gtk', '4.0'); gi.require_version('Adw', '1')
from gi.repository import Adw, Gdk, Gio, GLib, Gtk, Pango
HERE = os.path.dirname(os.path.realpath(__file__)); ROOT = os.path.dirname(HERE); sys.path.insert(0, HERE)
import client, data, logbook, pictures, update

RATE = 150_000                                                                # bytes a second, measured on a real watch on 26 December 2026
CSS = '''
.panel { background: #ffc22e; color: #1b1a3a; border-radius: 18px; padding: 16px 22px; margin: 0 18px 18px 18px; }
.panel.stop { background: #e5533d; color: white; } .panel.good { background: #1f8a5b; color: white; }
.panel progressbar trough { min-height: 10px; border-radius: 6px; background: alpha(#1b1a3a, .18); } .panel progressbar progress { min-height: 10px; border-radius: 6px; background: #1b1a3a; }
.panel.good progressbar progress, .panel.stop progressbar progress { background: white; }
.panel button { background: #1b1a3a; color: white; } .panel button:hover { background: #2f2d5c; } .panel button.quiet { background: alpha(#1b1a3a, .12); color: inherit; }
.panel.good button.quiet, .panel.stop button.quiet { background: alpha(white, .2); color: white; }
.step { font-weight: 600; } .watchcard { background: alpha(#2c66d9, .12); border-radius: 18px; padding: 18px 24px; } .here { color: #1f8a5b; font-weight: 600; } .warn { color: #e5533d; font-weight: 600; }
.cover { border-radius: 10px; } .letter { background: #2c66d9; color: white; } .paper { background: white; border-radius: 12px; } .log { font-size: 12px; }
@define-color accent_bg_color #2c66d9; @define-color accent_color #2c66d9;
'''


def size(n): return f'{n / 1e6:.0f} MB' if n >= 9.5e6 else f'{n / 1e6:.1f} MB'.replace('.', ',') if n >= 1e6 else f'{max(1, round(n / 1e3))} KB'
def volts(v): return f'{v:.2f} V'.replace('.', ',')
def spell(secs): return f'{round(secs / 60)} Minuten' if secs >= 90 else 'eine Minute' if secs >= 45 else f'{max(5, round(secs / 5) * 5)} Sekunden'
ALONE = set()                                                                 # images that exist a second time as ..._home: these here open only from the list of games
def pretty(name):
    """mvp5_neu_home.bin becomes MVP 5 neu"""
    n = os.path.basename(name).removesuffix('.bin')
    if n == 'firmware_original': return 'Original des Herstellers'
    n = re.sub(r'_home$', '', n); alone = n.endswith('_liste') or os.path.basename(name) in ALONE; n = n.removesuffix('_liste'); n = re.sub(r'^v(\d+)(?:_(\d+))?', lambda m: f'Version {m[1]}.{m[2] or 0}', n); n = re.sub(r'^mvp(\d*)', lambda m: ('MVP ' + m[1]).strip(), n).replace('_', ' '); return n[0].upper() + n[1:] + (' (nur aus der Spieleliste)' if alone else '')
def label(text, *css, wrap=True, **k): l = Gtk.Label(label=text, wrap=wrap, xalign=k.pop('xalign', 0), **k); [l.add_css_class(c) for c in css]; return l
def button(text, do, *css): b = Gtk.Button(label=text, valign=Gtk.Align.CENTER); b.connect('clicked', lambda *_: do()); [b.add_css_class(c) for c in css]; return b
def box(*kids, across=False, gap=12, **k): b = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL if across else Gtk.Orientation.VERTICAL, spacing=gap, **k); [b.append(x) for x in kids]; return b
def texture(b): return Gdk.Texture.new_from_bytes(GLib.Bytes.new(b))
def page(*kids):
    b = box(*kids, gap=20, margin_top=22, margin_bottom=22, margin_start=18, margin_end=18); return Gtk.ScrolledWindow(child=Adw.Clamp(child=b, maximum_size=820), vexpand=True, hscrollbar_policy=Gtk.PolicyType.NEVER)
def empty(b):
    while (c := b.get_first_child()): b.remove(c)


class Panel(Gtk.Revealer):
    """what is going on: a headline, a line, the three steps, progress, buttons"""
    def __init__(s):
        super().__init__(transition_type=Gtk.RevealerTransitionType.SLIDE_UP); s.head, s.text = label('', 'title-3'), label('')
        s.steps = box(pictures.Steps(), box(*[label(t, 'step', xalign=.5, hexpand=True, justify=Gtk.Justification.CENTER, width_request=120) for t in ('1. Uhr an lassen und\nans Kabel stecken', '2. Knopf halten, bis\nsie ausgeht (etwa 8 s)', '3. Loslassen, der Rest\ngeht von selbst')], across=True, homogeneous=True), gap=6)
        s.bar, s.keys = Gtk.ProgressBar(), box(across=True, halign=Gtk.Align.END); s.box = box(s.head, s.text, s.steps, s.bar, s.keys, gap=10); s.box.add_css_class('panel'); s.set_child(s.box); s.pulse = 0
    def show(s, head, text='', kind='', steps=False, bar=None, keys=()):
        """bar: None no progress, -1 unknown, otherwise 0 to 1. keys: (text, function, quiet)"""
        s.head.set_text(head); s.text.set_text(text); s.text.set_visible(bool(text)); s.steps.set_visible(steps); s.bar.set_visible(bar is not None); s.box.set_css_classes(['panel', *([kind] if kind else [])])
        if s.pulse: GLib.source_remove(s.pulse); s.pulse = 0
        if bar == -1: s.pulse = GLib.timeout_add(120, lambda: (s.bar.pulse(), True)[1])
        elif bar is not None: s.bar.set_fraction(bar)
        empty(s.keys); s.keys.set_visible(bool(keys))
        for t, do, quiet in keys: s.keys.append(button(t, do, *(['quiet'] if quiet else [])))
        s.set_reveal_child(True)
    def hide(s): s.set_reveal_child(False); s.pulse and GLib.source_remove(s.pulse); s.pulse = 0


class Window(Adw.ApplicationWindow):
    def __init__(s, app, test=None):
        super().__init__(application=app, title='Owl Watch', default_width=960, default_height=800); s.test = test; s.top = test['project'] if test else client.project(); s.log = client.Log(s.top); s.log.show = s.log_line
        s.helper = client.Helper(s.event, s.helper_gone, test); s.task = s.image = None; s.w, s.volt, s.chip, s.files, s.save = {}, None, None, {}, None; s.save_to = (test or {}).get('save') or os.path.join(GLib.get_user_special_dir(GLib.UserDirectory.DIRECTORY_DOCUMENTS) or os.path.expanduser('~'), 'Owl Watch')
        s.stack = Adw.ViewStack(vexpand=True); s.panel, s.toasts = Panel(), Adw.ToastOverlay(); s.updates = []
        for make, name, title, icon in ((s.page_watch, 'uhr', 'Uhr', 'alarm-symbolic'), (s.page_books, 'buecher', 'Hörbücher', 'audio-headphones-symbolic'), (s.page_from, 'von', 'Von der Uhr', 'folder-download-symbolic'), (s.page_software, 'software', 'Software', 'software-update-available-symbolic'), (s.page_log, 'log', 'Protokoll', 'view-list-symbolic')):
            s.stack.add_titled(make(), name, title).set_icon_name(icon)
        menu = Gio.Menu(); menu.append('Ins Startmenü aufnehmen', 'win.starter'); menu.append('Ordner mit den Dateien der Uhr', 'win.folder'); menu.append('Über diese App', 'win.about')
        for n, f in (('starter', s.starter), ('folder', lambda: s.open(s.save_to)), ('about', s.about)): a = Gio.SimpleAction.new(n); a.connect('activate', lambda *_, f=f: f()); s.add_action(a)
        head = Adw.HeaderBar(title_widget=Adw.ViewSwitcherTitle(stack=s.stack, title='Owl Watch')); head.pack_end(Gtk.MenuButton(icon_name='open-menu-symbolic', menu_model=menu, tooltip_text='Menü'))
        s.toasts.set_child(s.stack); s.set_content(box(head, s.toasts, s.panel, gap=0)); s.connect('close-request', s.closing); s.load_images(); s.load_books(); s.draw_watch(); s.draw_from()

    # ---------- small things
    def say(s, t): s.toasts.add_toast(Adw.Toast(title=t, timeout=4))
    def open(s, path): os.makedirs(path, exist_ok=True); Gio.AppInfo.launch_default_for_uri(GLib.filename_to_uri(path), None)
    def ask(s, head, text, yes, do, danger=False, tick=None):
        d = Gtk.MessageDialog(transient_for=s, modal=True, text=head, secondary_text=text); d.add_button('Abbrechen', Gtk.ResponseType.CANCEL); b = d.add_button(yes, Gtk.ResponseType.OK); b.add_css_class('destructive-action' if danger else 'suggested-action')
        if tick: c = Gtk.CheckButton(label=tick, margin_start=24, margin_end=24, margin_bottom=8); b.set_sensitive(False); c.connect('toggled', lambda c: b.set_sensitive(c.get_active())); d.get_message_area().append(c); d.tick = c
        d.connect('response', lambda d, r: (d.close(), do() if r == Gtk.ResponseType.OK else None)); d.yes = b; d.present(); s.dialog = d
    def later(s, work, then):
        """work in the background, then(result, error) in the window"""
        def go():
            try: r, e = work(), None
            except Exception as x: r, e = None, x
            GLib.idle_add(lambda: then(r, e) and False)
        threading.Thread(target=go, daemon=True).start()
    def starter(s):
        def do():
            p = os.path.expanduser('~/.local/share/applications/owl-watch.desktop'); os.makedirs(os.path.dirname(p), exist_ok=True)
            open(p, 'w').write(f'[Desktop Entry]\nType=Application\nName=Owl Watch\nComment=Hörbücher, Software und Aufnahmen der Uhr\nExec="{HERE}/owl-app"\nIcon={HERE}/owl.svg\nTerminal=false\nCategories=Utility;\n'); s.say('Owl Watch steht jetzt im Startmenü')
        s.ask('Ins Startmenü aufnehmen?', 'Dafür wird eine kleine Datei in deinem persönlichen Ordner angelegt (~/.local/share/applications/owl-watch.desktop). Sonst ändert sich nichts.', 'Aufnehmen', do)
    def about(s): Gtk.AboutDialog(transient_for=s, modal=True, program_name='Owl Watch', comments='Bringt Hörbücher und Software auf die Uhr und holt Notizen, Sprachmemos und Fotos von ihr.\n\nDiese App geht nie ins Internet und schickt nichts weg.', license_type=Gtk.License.GPL_3_0, logo=texture(open(HERE + '/owl.svg', 'rb').read())).present()
    def closing(s, *_):
        if s.task == 'writing': s.say('Die Software wird gerade geschrieben. Bitte warten, bis sie fertig ist.'); return True
        s.helper.close(); return False

    # ---------- page 1: the watch
    def page_watch(s): s.card = box(gap=18); s.offer = box(gap=12); return page(s.card, s.offer)
    def draw_watch(s):
        empty(s.card); empty(s.offer); w, rows = s.w, []
        if not w and not s.chip:
            s.card.append(box(pictures.Face(), box(label('Noch keine Uhr verbunden', 'title-2'), label('Die App spricht mit der Uhr nur, wenn diese ausgeschaltet am Kabel hängt. Drücke einen der beiden Knöpfe, dann zeigt sie dir Schritt für Schritt, was zu tun ist.'),
                label('An der Uhr ändert sich nichts, bevor du es bestätigst.', 'dim-label'), valign=Gtk.Align.CENTER, hexpand=True), across=True, gap=24))
        else:
            title = f'Uhr {w["watch"]}' if w else 'Diese Uhr'
            if w: rows.append(('Software', s.version_words()))
            if s.volt: rows.append(('Akku', volts(s.volt) + ', ' + ('voll' if s.volt >= 4.1 else 'gut' if s.volt >= 3.8 else 'bitte bald laden' if s.volt >= 3.6 else 'zu leer zum Schreiben, bitte laden')))
            if s.chip: n = len(s.chip['books']); rows += [('Hörbücher', 'noch keine' if not n else '1 Buch' if n == 1 else f'{n} Bücher'), ('Freier Platz', size(s.chip['free']))]
            if s.save: rows.append(('Notizen und Aufnahmen', f'{len(s.draw)} Bilder, {len(s.memo)} Sprachmemos'))
            g = Gtk.Grid(row_spacing=8, column_spacing=22)
            for i, (a, b) in enumerate(rows): g.attach(label(a, 'dim-label', wrap=False), 0, i, 1, 1); g.attach(label(b, hexpand=True), 1, i, 1, 1)
            note = [label('Software und Speicher wurden nacheinander gelesen. Sie gehören nur zusammen, wenn beide Male dieselbe Uhr am Kabel war.', 'dim-label', 'caption')] if w and s.chip else []
            s.card.append(box(pictures.Face(), box(label(title, 'title-2'), g, *note, valign=Gtk.Align.CENTER, hexpand=True, gap=14), across=True, gap=24))
        s.card.get_first_child().add_css_class('watchcard')
        l = Gtk.ListBox(selection_mode=Gtk.SelectionMode.NONE); l.add_css_class('boxed-list'); s.offer.append(l)
        for t, sub, icon, do in (('Software prüfen und aktualisieren', f'Vergleicht die Uhr mit {pretty(s.newest)}, der neuesten Version auf diesem Computer' if s.newest else 'Auf diesem Computer liegt noch keine Version', 'software-update-available-symbolic', lambda: s.start_software(s.newest)),
                ('Speicher der Uhr lesen', 'Welche Hörbücher sind drauf, was haben die Kinder gemalt und aufgenommen', 'drive-harddisk-symbolic', s.start_storage)):
            r = Adw.ActionRow(title=t, subtitle=sub, icon_name=icon); b = button('Los', do, 'suggested-action'); r.add_suffix(b); r.set_activatable_widget(b); r.set_sensitive(not s.task and (icon.startswith('drive') or bool(s.newest))); l.append(r)
    def version_words(s):
        w = s.w
        if not w['ok']: return 'unbekannt, bitte nichts schreiben'
        if not w['pieces']: return f'{pretty(s.image)}, ' + ('die neueste' if s.image == s.newest else 'wie gewählt')
        if w['partial']: return 'eine Installation ist nicht fertig geworden'
        return s.best(w['versions'])
    def best(s, names):
        """several images can be the same program: the newest one that opens by itself has the best name"""
        n = sorted(names, key=lambda x: (x.endswith('_home.bin'), s.dates.get(os.path.basename(x), 0))); return pretty(n[-1]) if n else 'unbekannt'

    # ---------- what is going on
    def begin(s, task, **c):
        if s.task: s.say('Es läuft schon etwas mit der Uhr.'); return False
        s.task = task; s.log.keep(f'--- {task} {c.get("image", "")}'.rstrip()); s.panel.show('Einen Moment …', 'Die App fragt nach deinem Passwort, damit sie mit der Uhr sprechen darf.' if not s.helper.p and not s.test else '', bar=-1); s.refresh(); s.helper.send(**c); return True
    def refresh(s): s.draw_watch(); s.draw_from(); s.pick(); [r.set_sensitive(not s.task) for r in s.updates]
    def done(s): s.task = None; s.refresh()
    def leave(s): s.helper.send(do='leave'); s.panel.hide()
    def stop(s): s.helper.send(do='stop'); s.panel.show('Wird beendet …', bar=-1)
    def start_software(s, name, unsafe=False): s.want = name; s.unsafe = unsafe; return s.begin('software', do='software', image=name, unsafe=unsafe)
    def start_storage(s): return s.begin('storage', do='storage')
    def helper_gone(s, code):
        if s.task:
            t = s.task; s.done(); s.panel.show('Ohne Erlaubnis geht es nicht' if code in (126, 127) else 'Die Verbindung ist abgebrochen', 'Die App kann die Uhr nur mit dem Passwort dieses Computers erreichen.' if code in (126, 127) else 'Bitte versuche es noch einmal. ' + ('Lass die Uhr am Kabel.' if t == 'writing' else ''), kind='stop', keys=[('Gut', s.panel.hide, True)])

    def event(s, e):
        k = e['ev']; f = getattr(s, 'on_' + k, None)
        if k == 'say': s.log.keep(e['text'])
        elif k not in ('comparing', 'written', 'copying', 'file', 'storage'): s.log.keep('· ' + ' '.join([k, *(f'{a}={b}' for a, b in e.items() if a not in ('ev', 'why'))]))
        if f: f(e)
    def on_waiting(s, e): s.panel.show('Warte auf die Uhr', '', steps=True, bar=-1, keys=[('Abbrechen', s.stop, True)])
    def on_contact(s, e): s.panel.show('Verbunden', 'Bitte lass die Uhr jetzt am Kabel.', bar=-1)
    def on_lost(s, e): s.panel.show('Der Kontakt ist abgerissen', 'Nichts ist kaputt. Schalte die Uhr am Kabel ein und wieder aus, dann geht es von selbst weiter.', steps=True, bar=-1, keys=[('Aufhören', s.stop, True)])
    def on_battery(s, e): s.volt = e['volt']
    def on_comparing(s, e): s.panel.show('Vergleiche die Software', 'Dabei wird nur gelesen.', bar=e['percent'] / 100)
    def on_found(s, e):
        if s.w and s.w['watch'] != e['watch']: s.forget()
        s.w, s.image = e, s.want; s.refresh(); n = pretty(s.want)
        if not e['pieces']: return
        if not e['ok']: s.panel.show('STOPP: diese Uhr ist unbekannt', f'{e["pieces"]} Teile sind anders als in jeder Version, die dieser Computer kennt. Es wurde nichts geschrieben. Das Protokoll sagt mehr.', kind='stop', keys=[('Gut', s.leave, True)]); return
        s.panel.show(f'{n} ist bereit', f'Auf Uhr {e["watch"]} ist ' + ('eine Installation, die nicht fertig wurde. Sie wird jetzt zu Ende gebracht' if e['partial'] else s.best(e['versions'])) + f'. {e["pieces"]} Teile werden ersetzt. Einstellungen, Notizen und Bücher bleiben. Der Akku hat {volts(s.volt or 0)}.',
            keys=[('Nicht jetzt', s.leave, True), (f'{n} jetzt schreiben', s.write, False)])
    def forget(s): s.chip = s.save = None; s.files, s.sound, s.draw, s.memo, s.photos = {}, {}, [], [], []; s.pick()      # that was another watch
    def write(s): s.helper.send(do='write'); s.panel.show('Es geht los', 'Die Uhr jetzt auf keinen Fall abziehen.', bar=0)
    def on_writing(s, e): s.task = 'writing'
    def on_written(s, e): s.panel.show('Die Software wird geschrieben', f'Teil {e["n"]} von {e["of"]}. Die Uhr jetzt auf keinen Fall abziehen.', bar=e['n'] / e['of'])
    def on_unplugged(s, e): s.say('Die Uhr wurde abgezogen. Es wurde nichts geschrieben.')
    def on_copy(s, e): s.panel.show('Die Bücher werden kopiert', e['size'], bar=-1, keys=[('Anhalten', s.stop, True)])
    def on_copying(s, e): s.panel.show('Die Bücher werden kopiert', f'{e["percent"]} %' + (f', noch etwa {spell(e["left"])} ({e["rate"]} KB in der Sekunde)' if e['left'] else ''), bar=e['percent'] / 100, keys=[('Anhalten', s.stop, True)])
    def on_checking(s, e): s.panel.show('Gleich fertig', 'Alles wird noch einmal gelesen und verglichen.', bar=-1)
    def on_end(s, e):
        do, r = e['do'], e['result']; was, s.task = s.task, None; s.refresh()
        if r == 'left':
            if do == 'books': s.panel.show('Angehalten', 'Auf der Uhr ist noch nichts von den neuen Büchern zu sehen. Wenn du dieselben Bücher noch einmal kopierst, geht es dort weiter.', keys=[('Gut', s.panel.hide, True)])
            else: s.panel.hide()
        elif r == 'refused': s.panel.show({'software': 'Die Software ist nicht fertig' if was == 'writing' else 'Das hat nicht geklappt', 'books': 'Die Bücher sind nicht fertig'}.get(do, 'Das hat nicht geklappt'), s.german(e.get('why', ''), do, was), kind='stop', keys=[('Gut', s.panel.hide, True), ('Noch einmal', lambda: s.again(do), False)])
        elif r == 'current': s.panel.show('Alles auf dem neuesten Stand' if s.image == s.newest else f'{pretty(s.image)} ist schon auf der Uhr', 'Du kannst das Kabel abziehen. Die Uhr startet dann von selbst.', kind='good', keys=[('Gut', s.panel.hide, True)])
        elif r == 'written': s.w = {**s.w, 'pieces': 0, 'partial': False}; s.draw_watch(); s.look_at_it()
        elif r == 'copied': s.panel.show('Die Bücher sind auf der Uhr', 'Jede Datei wurde zurückgelesen und stimmt. Du kannst das Kabel abziehen. Auf der Uhr stehen sie unter Werkzeug, Hören.', kind='good', keys=[('Gut', s.panel.hide, True)]); s.chip and s.chip['books'].extend(x for x in s.sent if x not in s.chip['books']); s.refresh()
        elif do == 'storage': s.after_storage()
        else: s.panel.hide()
    def again(s, do): s.panel.hide(); {'software': lambda: s.start_software(s.want, s.unsafe), 'storage': s.start_storage, 'read': s.start_storage, 'books': s.copy}[do]()
    def german(s, why, do, was):
        """the reason of the tools in the words of the app. What is not known here is shown as it is"""
        for want, text in (('Below 3.60 V', 'Der Akku ist zu leer. Bitte lade die Uhr zuerst, beim Schreiben darf der Strom nicht ausgehen.'), ('No MediaTek loader', 'Die Uhr hat sich nicht gemeldet. Nimm das Kabel, mit dem es schon einmal ging, denn viele Kabel können nur laden.'),
                ('NOT FINISHED', 'Der Kontakt ging verloren. Keine Sorge: Lass das Kabel stecken und starte es noch einmal. Es macht dort weiter, wo es aufgehört hat.'), ('Another program of ours', 'In der Uhr läuft noch ein Schritt von vorher. Zieh das Kabel ab, schalte die Uhr ein und versuche es noch einmal.'),
                ('unsafe', 'In dieser Version sind unerwünschte Funktionen des Originals noch an.'), ('contact breaks off again', 'Der Kontakt reißt immer wieder ab. Nimm ein anderes Kabel oder einen anderen Anschluss.'), ('room', 'Auf der Uhr ist nicht genug Platz für diese Bücher.'), ('not in order', 'Der Speicher der Uhr ist nicht in Ordnung, deshalb wird dort nichts geschrieben. Das Protokoll sagt mehr.')):
            if want in why: return text
        return why or 'Das Protokoll sagt mehr.'
    def look_at_it(s):
        s.panel.show('Geschrieben. Jetzt schau auf die Uhr', 'Zieh das Kabel ab. Nach dem alten Startbild öffnet sich nach etwa 5 Sekunden die neue Software. Zwischen 20 und 8 Uhr zeigt sie nur die dunkle Nachtuhr, das ist richtig.\nZeigt sie die Uhrzeit, und spürt sie deinen Finger?', kind='good',
            keys=[('Nein', lambda: (s.log.keep('· the person says: it does NOT look right'), s.panel.show('Dann bitte nichts weiter schreiben', 'Die Software wurde richtig geschrieben und zurückgelesen. Halte den Knopf etwa 8 Sekunden, bis die Uhr ausgeht, und schalte sie wieder ein. Bleibt es dabei, hilft das Protokoll weiter, oder unter Software eine ältere Version.', kind='stop', keys=[('Gut', s.panel.hide, True)])), True),
                ('Ja, alles gut', lambda: (s.log.keep('· the person says: it looks right'), s.panel.show('Fertig', 'Einstellungen für Eltern: Knopf 2 Sekunden halten, dann die PIN. Alles bleibt gespeichert, auch wenn die Uhr aus war.', kind='good', keys=[('Gut', s.panel.hide, True)])), False)])

    # ---------- page 2: books
    def page_books(s):
        s.shelf = Gtk.ListBox(selection_mode=Gtk.SelectionMode.NONE); s.shelf.add_css_class('boxed-list'); s.sum = label('', 'dim-label', hexpand=True); s.go = button('Auf die Uhr kopieren', s.copy, 'suggested-action', 'pill'); s.adding = Gtk.Spinner()
        s.check, s.sent = {}, []; s.add = button('Hörbuch hinzufügen …', s.choose_folder)
        return page(box(box(label('Hörbücher', 'title-2'), label('Wähle aus, was auf die Uhr soll. Was schon drauf ist, bleibt dort.', 'dim-label'), gap=4, hexpand=True), s.adding, s.add, across=True), s.shelf, box(s.sum, s.go, across=True))
    def load_books(s):
        s.books = data.prepared(s.top + '/hoerbuch'); empty(s.shelf); old = {f for f, c in s.check.items() if c.get_active()}; s.check, s.state = {}, {}
        for b in s.books:
            r = Adw.ActionRow(title=GLib.markup_escape_text(b['name']), subtitle=('etwa 1 Minute' if b['minutes'] < 1.5 else f'{b["minutes"]:.0f} Minuten') + ', ' + size(b['size'])); c = data.cover(b['cover'])
            if c: p = Gtk.Picture(paintable=Gdk.MemoryTexture.new(100, 100, Gdk.MemoryFormat.R8G8B8, GLib.Bytes.new(c), 300), width_request=56, height_request=56, can_shrink=True, margin_top=6, margin_bottom=6); p.add_css_class('cover')
            else: p = label(b['name'][:1].upper(), 'title-2', 'cover', 'letter', xalign=.5, width_request=56, height_request=56, margin_top=6, margin_bottom=6)      # the watch shows a large letter too
            r.add_prefix(p)
            s.state[b['folder']] = label('', 'here', wrap=False); r.add_suffix(s.state[b['folder']]); k = s.check[b['folder']] = Gtk.CheckButton(valign=Gtk.Align.CENTER, active=b['folder'] in old); k.connect('toggled', lambda *_: s.pick()); r.add_suffix(k); r.set_activatable_widget(k); s.shelf.append(r)
        if not s.books: s.shelf.append(Adw.ActionRow(title='Noch keine Bücher', subtitle='Mit "Hörbuch hinzufügen" wählst du einen Ordner mit den Tondateien eines Buches.'))
        s.pick()
    def pick(s):
        there = s.chip['books'] if s.chip else []; want = [b for b in s.books if s.check[b['folder']].get_active() and b['folder'] not in there]
        for f, l in s.state.items(): l.set_text('auf der Uhr' if f in there else ''); s.check[f].set_visible(f not in there)
        n = sum(b['size'] for b in want); full = bool(s.chip) and n + 200_000 > s.chip['free']
        s.sum.set_text('Dafür ist auf der Uhr nicht genug Platz.' if full else f'{len(want)} {"Buch" if len(want) == 1 else "Bücher"}, {size(n)}, etwa {spell(n / RATE + 20)}' if want else (f'{size(s.chip["free"])} sind auf der Uhr frei.' if s.chip else 'Wie viel Platz auf der Uhr ist, zeigt "Speicher der Uhr lesen".')); s.go.set_sensitive(bool(want) and not full and not s.task); s.chosen = [b['folder'] for b in want]
    def copy(s): s.sent = list(s.chosen); return bool(s.sent) and s.begin('books', do='books', folders=s.sent)
    def choose_folder(s):
        d = s.chooser = Gtk.FileChooserNative(title='Ordner mit den Tondateien eines Buches', transient_for=s, action=Gtk.FileChooserAction.SELECT_FOLDER, accept_label='Hinzufügen', cancel_label='Abbrechen'); d.connect('response', lambda d, r: s.add_book(d.get_file().get_path()) if r == Gtk.ResponseType.ACCEPT else None); d.show()
    def add_book(s, folder):
        """tools/hoerbuch.py makes small files with chapters and a cover. The folder itself is not changed"""
        s.add.set_sensitive(False); s.adding.start(); s.say('Das Buch wird vorbereitet, das dauert ein paar Minuten.'); s.log.keep('--- a book is being prepared')
        def work(): return subprocess.run([sys.executable, ROOT + '/tools/hoerbuch.py', folder, '--ziel', s.top + '/hoerbuch'], capture_output=True, text=True, env={**os.environ, 'FFMPEG': data.ffmpeg() or ''})
        def then(r, e):
            s.add.set_sensitive(True); s.adding.stop(); s.load_books(); ok = not e and r.returncode == 0; s.log.keep('· ' + ('ready' if ok else 'did not work: ' + (str(e) if e else (r.stdout + r.stderr)[-300:]))); s.say('Das Buch ist bereit.' if ok else 'Das hat nicht geklappt, das Protokoll sagt mehr.')
        s.later(work, then)

    # ---------- page 3: from the watch
    def page_from(s): s.found = box(gap=20); return page(s.found)
    def on_storage(s, e):
        if s.chip and s.chip['id'] != e['id']: s.w, s.volt = {}, None      # another watch than last time
        s.chip = e; s.files = {f['path']: f for f in e['files']}; get = lambda p: base64.b64decode(s.files[p]['data']) if p in s.files else None; s.save = None; s.draw, s.memo = [], []; s.sound = {}
        try: s.save = data.block([get('OWL/UHR.A'), get('OWL/UHR.B')])
        except ValueError as x: s.say(str(x))
        if s.save: s.draw = data.drawings(*s.save); s.memo = [m for m in data.memos(*s.save) if f'OWL/MEMO/{m["slot"]}.AMR' in s.files]
        s.photos = [p for p in s.files if not p.startswith('OWL/')]
        if get('OWL/PROTOKOL.DAT'):                                           # what the watch says about its faults, kept here for ever
            try: _, n = logbook.keep(s.top + '/backup/uhrprotokoll', e['id'], get('OWL/PROTOKOL.DAT'), get('OWL/SPUR')); s.log.keep(f'· the log of the watch: {n} new entries'); s.draw_faults()
            except OSError as x: s.log.keep(f'· the log of the watch could not be kept: {x.strerror}')
    def after_storage(s):
        s.refresh(); want = [f'OWL/MEMO/{m["slot"]}.AMR' for m in s.memo]
        if want: s.then = None; s.begin('read', do='read', files=want)
        else: s.panel.show('Gelesen', 'Du kannst das Kabel stecken lassen, wenn du noch Bücher kopieren möchtest. Sonst zieh es ab, die Uhr startet von selbst.', kind='good', keys=[('Gut', s.panel.hide, True)])
        s.stack.set_visible_child_name('von' if s.draw or s.memo or s.photos else 'uhr')
    def on_file(s, e):
        if 'data' in e: s.sound[e['path']] = base64.b64decode(e['data']); s.panel.show('Die Dateien werden geholt', f'{e["n"]} von {e["of"]}', bar=e['n'] / e['of'])
        if e.get('n') == e.get('of') and getattr(s, 'then', None): t, s.then = s.then, None; t()
    def draw_from(s):
        empty(s.found)
        if not s.chip:
            p = Adw.StatusPage(icon_name='folder-download-symbolic', title='Notizen, Aufnahmen und Fotos', description='Die App liest sie von der Uhr und legt sie in einen Ordner auf diesem Computer. Auf der Uhr ändert sich dabei nichts.', vexpand=True); b = button('Speicher der Uhr lesen', s.start_storage, 'suggested-action', 'pill'); b.set_halign(Gtk.Align.CENTER); b.set_sensitive(not s.task); p.set_child(b); s.found.append(p); return
        k = button('Alles speichern', s.save_all, 'suggested-action', 'pill'); k.set_sensitive(not s.task and bool(s.draw or s.memo)); s.found.append(box(box(label('Von der Uhr', 'title-2'), label('Gespeichert wird in ' + s.save_to.replace(os.path.expanduser('~'), 'Persönlicher Ordner'), 'dim-label'), gap=4, hexpand=True), k, across=True))
        if s.draw:
            row = box(across=True, gap=16)
            for title, name, d in s.draw: p = Gtk.Picture(paintable=texture(d), width_request=150, height_request=178, can_shrink=True); p.add_css_class('paper'); row.append(box(p, label(title, xalign=.5), gap=6))
            s.found.append(Gtk.ScrolledWindow(child=row, vscrollbar_policy=Gtk.PolicyType.NEVER))
        g = Adw.PreferencesGroup(title='Sprachmemos'); s.found.append(g)
        for m in s.memo:
            r = Adw.ActionRow(title=m['when'], subtitle=f'{m["secs"]} Sekunden'); p = f'OWL/MEMO/{m["slot"]}.AMR'; b = Gtk.Button(icon_name='media-playback-start-symbolic', valign=Gtk.Align.CENTER, tooltip_text='Anhören', sensitive=p in s.sound); b.connect('clicked', lambda *_, p=p: s.play(p)); r.add_suffix(b); g.add(r)
        if not s.memo: g.add(Adw.ActionRow(title='Keine Sprachmemos auf dieser Uhr'))
        g = Adw.PreferencesGroup(title='Alte Fotos und Videos'); n = sum(s.files[p]['size'] for p in s.photos); r = Adw.ActionRow(title=f'{len(s.photos)} Dateien, {size(n)}' if s.photos else 'Keine Fotos auf dieser Uhr', subtitle='Von der alten Software. Zum Holen muss die Uhr am Kabel hängen.' if s.photos else '')
        if s.photos: b = button('Holen und speichern', s.get_photos); b.set_sensitive(not s.task); r.add_suffix(b)
        g.add(r); s.found.append(g)
    def put(s, kind, name, d, when=0):
        p = os.path.join(s.save_to, kind); os.makedirs(p, exist_ok=True); p = os.path.join(p, re.sub(r'[/\\\0]', '_', name)); a, z = os.path.splitext(p); i = 2
        while os.path.exists(p):
            if open(p, 'rb').read() == d: return p
            p = f'{a} ({i}){z}'; i += 1
        open(p, 'wb').write(d); when and os.utime(p, (when, when)); return p
    def save_all(s):
        day = time.strftime('%Y-%m-%d')
        for _, name, d in s.draw: s.put('Notizen', f'{day} {name}.png', d)
        amr = [(s.put('Sprachmemos', m['name'] + '.amr', s.sound[p]), m) for m in s.memo for p in [f'OWL/MEMO/{m["slot"]}.AMR'] if p in s.sound]
        s.later(lambda: sum(data.wav(a, a[:-4] + '.wav') for a, _ in amr), lambda r, e: (s.log.keep(f'· saved: {len(s.draw)} pictures, {len(amr)} memos, {r} of them also as WAV'), s.say(f'Gespeichert: {len(s.draw)} Bilder und {len(amr)} Sprachmemos.')))
    def get_photos(s):
        def then():
            n = sum(bool(s.put('Fotos', p.replace('/', ' '), s.sound[p], data.when(s.files[p]['day'], s.files[p]['hour']))) for p in s.photos if p in s.sound); s.say(f'{n} Dateien gespeichert.'); s.log.keep(f'· saved: {n} old files')
        s.then = then; s.begin('read', do='read', files=s.photos)
    def play(s, path):
        t = s.tmp = getattr(s, 'tmp', None) or tempfile.mkdtemp(prefix='owl'); a = os.path.join(t, os.path.basename(path)); open(a, 'wb').write(s.sound[path])
        if not data.wav(a, a + '.wav'): s.say('Auf diesem Computer fehlt ein Programm für diese Tonart. Die Datei lässt sich trotzdem speichern.'); return
        s.media = Gtk.MediaFile.new_for_filename(a + '.wav'); s.media.play()

    # ---------- page 4: software
    def page_software(s): s.soft = box(gap=20); return page(s.soft)
    def load_images(s):
        files = sorted((f for f in glob.glob(s.top + '/backup/images/*.bin') if os.path.exists(f + '.sha256')), key=os.path.getmtime, reverse=True); s.dates = {os.path.basename(f): os.path.getmtime(f) for f in files}
        ALONE.clear(); ALONE.update(n for n in s.dates if n.replace('.bin', '_home.bin') in s.dates)
        r = subprocess.run([sys.executable, ROOT + '/stock/check_safe.py', *files], capture_output=True, text=True, env={**os.environ, 'PYTHONDONTWRITEBYTECODE': '1'}).stdout if files else ''; s.open_ = {}; [s.open_.setdefault(n, []).append(what) for what, n in re.findall(r'^BAD.*?: (.*) \(0x[0-9a-f]+, ([\w.]+)\)$', r, re.M)]; s.safe = set(re.findall(r'^good.*, ([\w.]+)\)$', r, re.M)) - set(s.open_)
        s.newest = max((n for n in s.dates if n.endswith('_home.bin') and n in s.safe), key=lambda n: (update.rank(n), s.dates[n]), default=None); s.draw_software()
    def draw_software(s):
        empty(s.soft); s.updates = []; s.soft.append(label('Software der Uhr', 'title-2'))
        def row(n, text, *css):
            r = Adw.ActionRow(title=pretty(n), subtitle=time.strftime('%d.%m.%Y, %H:%M Uhr', time.localtime(s.dates[n])) + ('' if n in s.safe else '\n' + ('Unerwünschte Funktionen des Originals sind darin noch an' if s.risks(n)[0] else 'Eine zusätzliche Sicherung fehlt darin noch'))); b = button(text, lambda: s.go_back(n) if n != s.newest else s.start_software(n), *css); s.updates.append(b)
            if n not in s.safe: i = Gtk.Image(icon_name='dialog-warning-symbolic'); i.add_css_class('warn'); r.add_prefix(i)
            r.add_suffix(b); return r
        if s.newest: g = Adw.PreferencesGroup(title='Neueste Version', description='Darin ist das heimliche Anrufen des Originals aus, es spricht mit keinem Server mehr, und SOS wählt nie von selbst 112.'); g.add(row(s.newest, 'Auf die Uhr', 'suggested-action')); s.soft.append(g)
        g = Adw.PreferencesGroup(title='Neue Version einspielen', description='Eine neue Version kommt als kleine Datei (.owl). Fertig gebaut wird sie hier, zusammen mit der Sicherung deiner eigenen Uhr. Aus dem Internet lädt diese App nie etwas.'); r = Adw.ActionRow(title='Datei auswählen'); b = button('Öffnen …', s.choose_update); s.updates.append(b); r.add_suffix(b); g.add(r); s.soft.append(g)
        rest = [n for n in s.dates if n != s.newest]
        if rest:
            e = s.old = Adw.ExpanderRow(title='Ältere Versionen', subtitle='Nur, wenn mit der neuen etwas nicht stimmt'); g = Adw.PreferencesGroup(); g.add(e); s.soft.append(g)
            for n in rest: e.add_row(row(n, 'Zurück zu dieser …'))
    def risks(s, n):
        """what stock/check_safe.py has found, in words: (functions that are on, what else is missing)"""
        o = s.open_.get(n, ['?']); on = [t for w, t in (('acts on certain', 'sie kann heimlich zurückrufen'), ('server', 'sie kann mit fremden Servern sprechen'), ('SOS dials', 'SOS kann von selbst 112 wählen'), ('?', 'es ließ sich nicht prüfen, was darin an ist')) if any(w in x and not x.startswith('address of the') for x in o)]
        return on, any(x.startswith('address of the') for x in o)
    def go_back(s, n):
        if n in s.safe: s.ask(f'Zurück zu {pretty(n)}?', 'Die Uhr wird zuerst nur verglichen. Vor dem Schreiben fragt die App noch einmal.', 'Weiter', lambda: s.start_software(n))
        else:
            on, _ = s.risks(n); text = 'In dieser Version sind Funktionen des Herstellers noch an, die in den neuen ausgeschaltet sind: ' + ', '.join(on) + '. Mit SIM-Karte sollte sie so kein Kind tragen.' if on else 'Die unerwünschten Funktionen des Herstellers sind darin aus. Es stehen aber noch die Adressen fremder Server in der Software, die in den neuen Versionen gelöscht sind.'
            s.ask(pretty(n) + (' ist nicht sicher' if on else ' ist nicht so sicher wie die neueste'), text, 'Trotzdem weiter', lambda: s.start_software(n, True), danger=True, tick='Ich habe das gelesen' + (' und nehme die SIM-Karte heraus' if on else ''))
    def choose_update(s):
        d = s.chooser = Gtk.FileChooserNative(title='Neue Version', transient_for=s, action=Gtk.FileChooserAction.OPEN, accept_label='Einspielen', cancel_label='Abbrechen'); f = Gtk.FileFilter(name='Owl Watch (*.owl)'); f.add_pattern('*.owl'); d.add_filter(f); d.connect('response', lambda d, r: s.take_update(d.get_file().get_path()) if r == Gtk.ResponseType.ACCEPT else None); d.show()
    def take_update(s, path):
        s.say('Die neue Version wird gebaut und geprüft …'); s.log.keep('--- a new version is being built')
        def then(name, e): s.load_images(); s.refresh(); s.log.keep('· ' + (f'refused: {e}' if e else f'{name} is ready')); s.panel.show('Diese Datei wurde nicht angenommen' if e else f'{pretty(name)} ist da', str(e) if e else 'Sie liegt jetzt auf diesem Computer. Auf die Uhr kommt sie erst, wenn du es sagst.', kind='stop' if e else 'good', keys=[('Gut', s.panel.hide, True)] + ([] if e else [('Auf die Uhr', lambda: s.start_software(name), False)]))
        s.later(lambda: update.build(path, s.top), then)

    # ---------- page 5: the log
    def page_log(s):
        s.lines = Gtk.TextView(editable=False, monospace=True, wrap_mode=Gtk.WrapMode.WORD_CHAR, top_margin=12, bottom_margin=12, left_margin=14, right_margin=14); s.lines.add_css_class('log'); s.lines.add_css_class('card')
        s.faults = box(gap=12); s.draw_faults()
        return box(box(label('Von der Uhr', 'title-2'), label('Warum startet die Uhr manchmal von selbst neu? Sie merkt sich, was das Programm gerade tat. Darin stehen nur Seiten und Teile des Programms, nie Namen, Kontakte oder was die Kinder schreiben, malen und sprechen.', 'dim-label'), gap=4),
            Gtk.ScrolledWindow(child=s.faults, max_content_height=330, propagate_natural_height=True, hscrollbar_policy=Gtk.PolicyType.NEVER),
            box(box(label('Von der App', 'title-2'), label('Alles, was die App mit der Uhr gemacht hat, ohne Namen und Nummern. Jede Sitzung liegt als Datei in backup/installer.', 'dim-label'), gap=4, hexpand=True), button('Ordner öffnen', lambda: s.open(s.log.dir)), across=True), Gtk.ScrolledWindow(child=s.lines, vexpand=True), margin_top=22, margin_bottom=22, margin_start=26, margin_end=26, gap=16)
    def draw_faults(s):
        empty(s.faults); s.known = {}
        for f in sorted(glob.glob(s.top + '/backup/uhrprotokoll/*.owlg'), key=os.path.getmtime, reverse=True):
            raw = logbook.entries(open(f, 'rb').read()); es = [logbook.entry(x) for x in raw]; n = os.path.basename(f)[:-5]
            if not es: continue
            s.known[n] = raw; name = f'Uhr {n[:4]}'; odd = [e for e in reversed(es) if e['kind'] not in (logbook.HAND, logbook.CABLE)]; r = Adw.ExpanderRow(title=logbook.summary(es), subtitle=f'{name}, zuletzt gelesen {time.strftime("%d.%m.%Y, %H:%M Uhr", time.localtime(os.path.getmtime(f)))}, {len(es)} Starts', expanded=bool(odd))
            b = Gtk.Button(label='Als Text speichern', valign=Gtk.Align.CENTER, tooltip_text='Zum Schicken an jemanden, der das Programm kennt'); b.connect('clicked', lambda _, n=n, name=name: s.save_faults(n, name)); r.add_action(b)
            for e in odd[:20]: r.add_row(Adw.ActionRow(title=f'{logbook.when(e["at"])}: {logbook.head(e)}', subtitle='\n'.join(logbook.lines(e)), subtitle_lines=0, title_lines=0))
            if not odd: r.add_row(Adw.ActionRow(title='Bisher ist nichts passiert.'))
            g = Adw.PreferencesGroup(); g.add(r); s.faults.append(g)
        if not s.known: s.faults.append(label('Noch nichts da. Lies den Speicher einer Uhr mit Version 1.1 oder neuer, dann steht es hier.', 'dim-label'))
    def save_faults(s, n, name):
        p = s.put('Protokoll', f'{time.strftime("%Y-%m-%d")} Protokoll {name}.txt', logbook.text(name, s.known[n]).encode()); s.say('Gespeichert im Ordner Protokoll.'); s.log.keep('· the log of the watch was saved as text'); return p
    def log_line(s, l):
        b = s.lines.get_buffer(); b.insert(b.get_end_iter(), l + '\n'); s.lines.scroll_to_mark(b.create_mark(None, b.get_end_iter(), False), 0, False, 0, 0)


class App(Adw.Application):
    def __init__(s, test=None): super().__init__(application_id='local.owlwatch.app', flags=Gio.ApplicationFlags.NON_UNIQUE if test else Gio.ApplicationFlags.FLAGS_NONE); s.test, s.win = test, None
    def do_activate(s):
        if not s.win:
            c = Gtk.CssProvider(); c.load_from_data(CSS.encode()); Gtk.StyleContext.add_provider_for_display(Gdk.Display.get_default(), c, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION); s.win = Window(s, s.test)
        s.win.present()
