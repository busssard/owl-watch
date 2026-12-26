# SPDX-License-Identifier: GPL-3.0-or-later
"""The line to the helper, the folder of the project, and the log. Everything here runs as the person at the computer."""
import json, os, pwd, re, sys, time
from gi.repository import Gio, GLib
HERE = os.path.dirname(os.path.realpath(__file__))


def project():
    """the folder with backup and hoerbuch, found as linux/installer does it"""
    top = os.path.realpath(os.path.join(HERE, '../..'))
    if not os.path.isdir(top + '/backup/images') and os.path.isfile(top + '/.git'):
        m = re.match(r'gitdir: (.*)/\.git/worktrees/', open(top + '/.git').read())
        if m: return m[1]
    return top


class Log:
    """backup/installer, one file for each start of the app, as the installer keeps it. Without the name of the chip and of the person"""
    def __init__(self, top): self.dir, self.path, self.f, self.show = top + '/backup/installer', None, None, lambda s: None
    def keep(self, s):
        for h in {os.path.expanduser('~'), pwd.getpwuid(os.getuid()).pw_dir}: s = s.replace(h, '~')
        s = re.sub(r'[0-9a-f]{20,}', '…', s).rstrip()
        if not self.f:
            os.makedirs(self.dir, exist_ok=True); self.path = f'{self.dir}/{time.strftime("%Y-%m-%d_%H-%M-%S")}.txt'; self.f = open(self.path, 'a', encoding='utf8')
        line = time.strftime('%H:%M:%S  ') + s; self.f.write(line + '\n'); self.f.flush(); self.show(line)


class Helper:
    """started when it is needed for the first time (pkexec asks for the password then), and ended with the window"""
    def __init__(self, event, closed, test=None): self.event, self.closed, self.test, self.p, self.wait = event, closed, test, None, []

    def send(self, **c):
        if not self.p:
            path = os.path.join(HERE, 'helper'); argv = [sys.executable, '-I', path, '--ports', self.test['ports'], '--project', self.test['project']] if self.test else ['pkexec', path]
            self.p = Gio.Subprocess.new(argv, Gio.SubprocessFlags.STDIN_PIPE | Gio.SubprocessFlags.STDOUT_PIPE); self.ready = False
            self.out = Gio.DataInputStream.new(self.p.get_stdout_pipe()); self.into = self.p.get_stdin_pipe(); self.next(); self.p.wait_async(None, self.ended)
        self.wait.append(c)
        if self.ready: self.flush()

    def flush(self):
        for c in self.wait: self.into.write_all((json.dumps(c) + '\n').encode(), None)
        self.wait = []; self.into.flush(None)

    def next(self): self.out.read_line_async(GLib.PRIORITY_DEFAULT, None, self.line)
    def line(self, stream, result):
        try: d, _ = stream.read_line_finish_utf8(result)
        except GLib.Error: return
        if d is None: return
        self.next()
        try: e = json.loads(d)
        except ValueError: return
        if e['ev'] == 'ready': self.ready = True; self.flush()
        else: self.event(e)

    def ended(self, p, result):
        p.wait_finish(result); code = p.get_exit_status() if p.get_if_exited() else -1; self.p, self.wait = None, []; self.closed(code)

    def close(self):
        if self.p: self.into.close(None)
