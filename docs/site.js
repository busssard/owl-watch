/* The watch on this page is the program of the real one (owl_watch/core), compiled for the browser. This file gives it a clock, a finger, a speaker, and opens
   the page that belongs to the hour somebody is reading about. */
{
const $ = id => document.getElementById(id), DAY = 86400, still = matchMedia('(prefers-reduced-motion: reduce)');
const MONDAY = Date.UTC(2027, 0, 18) / 1000 - 946684800;   // an ordinary school day, in seconds since 2000 as the watch counts
const cv = $('scr'), cx = cv.getContext('2d'), img = cx.createImageData(240, 284);
let owl, base = MONDAY + 608 * 60, t0 = performance.now(), dark = false, woke = 0, shines = false;
const clock = () => Math.floor(base + (performance.now() - t0) / 1000), setClock = s => { base = s; t0 = performance.now(); };
const bytes = t => Uint8Array.from(atob(t), c => c.charCodeAt(0)), mem = () => new Uint8Array(owl.memory.buffer);
const word = p => { const m = mem(); let s = ''; while (m[p]) s += String.fromCharCode(m[p++]); return s; };

/* ---------- sound: numbers from the program, only after somebody has touched the watch ---------- */
const RATE = 16000; let ac, next = 0, playing = [];
function wake() { if (ac) { if (ac.state === 'suspended') ac.resume(); return; } try { ac = new AudioContext({ sampleRate: RATE, latencyHint: 'interactive' }); owl.os_sound_rate(RATE); } catch { ac = null; } }
function tones() {
  if (!ac || ac.state !== 'running') return;
  const now = Math.floor(ac.currentTime * RATE), heard = now - Math.floor((ac.outputLatency || ac.baseLatency || 0) * RATE), near = now + 160, r = owl.os_sound(0, 0, next, heard), room = owl.os_pack_room();
  if (r > 1 && next > near) { next = near; for (const p of playing) if (p.end > near) p.src.stop(near / RATE); }
  playing = playing.filter(p => p.end > now); if (!r) return; if (next < near) next = near;
  for (const until = now + RATE * .14; next < until; next += 640) {
    owl.os_sound(room, 640, next, heard); const b = ac.createBuffer(1, 640, RATE), d = b.getChannelData(0), v = new Int16Array(owl.memory.buffer, room, 640), src = ac.createBufferSource();
    for (let i = 0; i < 640; i++) d[i] = v[i] / 32768;
    src.buffer = b; src.connect(ac.destination); src.start(next / RATE); playing.push({ src, end: next + 640 });
  }
}
/* the books: the program names a file and a place, the browser plays it. Here they are two short ones made by a program */
let order = 0, book, told = 0;
function books() {
  if (typeof OWL_BOOKS === 'undefined') return; const w = owl.os_hear_want();
  if (w !== order) {
    order = w; if (book) { book.onended = book.onerror = null; book.pause(); URL.revokeObjectURL(book.src); book = null; }
    if (w) {
      const file = OWL_BOOKS[word(owl.os_hear_file())], from = owl.os_hear_from() / 1000; if (!file) { owl.os_hear_end(w, 0); return; }
      const a = book = new Audio(URL.createObjectURL(new Blob([bytes(file)], { type: 'audio/mpeg' }))); a.onended = () => { owl.os_hear_end(w, 1); books(); }; a.onerror = () => owl.os_hear_end(w, 0);
      a.volume = 0; a.currentTime = from; a.play().catch(() => owl.os_hear_end(w, 0));
    }
  }
  if (book) { book.volume = Math.min(1, (owl.os_hear_volume() / 13) ** 1.6); if (performance.now() - told > 500 && !book.paused && book.readyState > 2) { told = performance.now(); owl.os_hear_at(order, Math.floor(book.currentTime * 1000)); } }
}

/* ---------- one picture ---------- */
function light(on) { if (dark !== on) return; dark = !on; owl.os_dark(dark ? 1 : 0); }
function frame() {
  owl.os_battery(80, 0); owl.os_tick(clock(), Math.floor(performance.now())); tones(); if (owl.os_off_now()) light(false);
  const up = owl.os_wake() || owl.os_alarm() ? 1 : 0; if (up && !woke) light(true); woke = up; const set = owl.os_new_time() >>> 0; if (set) setClock(set);
  const lit = !!owl.os_torch(); if (lit !== shines) { shines = lit; $('lamp').classList.toggle('on', lit); }
  const v = owl.os_voice_state(); if (v >> 8 === 3) owl.os_record(0, 0); books();
  cv.style.filter = `brightness(${dark || owl.os_lights_off() ? 0 : .5 + .5 * Math.log(owl.os_level() / 17) / Math.log(10000 / 17)})`;
  const at = owl.os_pack_room(), moves = owl.os_shift(at), row = new Int32Array(owl.memory.buffer, at, 1)[0];
  if (!moves && !owl.os_dirty()) return;
  const d = img.data, all = moves ? 0 : new Uint16Array(owl.memory.buffer, owl.os_fb(), 240 * 284);
  for (let y = 0, j = 0; y < 284; y++) for (let k = 0, f = moves ? new Uint16Array(owl.memory.buffer, owl.os_line(row + y), 240) : all.subarray(y * 240); k < 240; k++, j += 4) {
    const c = f[k], r = c >> 11, g = c >> 5 & 63, b = c & 31; d[j] = r << 3 | r >> 2; d[j + 1] = g << 2 | g >> 4; d[j + 2] = b << 3 | b >> 2; d[j + 3] = 255;
  }
  cx.putImageData(img, 0, 0);
}

/* ---------- the hours of the day ---------- */
let hour, pen = 0;
function owlet() {                                         // somebody has drawn an owl. x, y on the glass, the page of the watch begins 22 rows below its edge
  const ring = (x, y, a, b, from = 0, to = 360) => { const p = []; for (let w = from; w <= to; w += 12) p.push([x + a * Math.sin(w * Math.PI / 180), y - b * Math.cos(w * Math.PI / 180)]); return p; };
  const S = [[1, 1, [[62, 84], [58, 46], [88, 62], [120, 56], [152, 62], [182, 46], [178, 84]]], [1, 1, ring(120, 132, 66, 84, 44, 316)], [3, 1, ring(94, 98, 21, 21)], [3, 1, ring(146, 98, 21, 21)], [1, 2, ring(96, 100, 4, 4)], [1, 2, ring(144, 100, 4, 4)],
    [2, 1, [[112, 118], [120, 136], [128, 118], [112, 118]]], [2, 0, ring(98, 160, 10, 8, 90, 270)], [2, 0, ring(120, 160, 10, 8, 90, 270)], [2, 0, ring(142, 160, 10, 8, 90, 270)], [2, 0, ring(109, 182, 10, 8, 90, 270)], [2, 0, ring(131, 182, 10, 8, 90, 270)]];
  const id = ++pen; let s = 0, i = 0;
  const point = () => { const [colour, thick, p] = S[s]; if (!i) owl.os_demo_pen(colour, thick); if (i < p.length) { owl.os_touch(...p[i++].map(Math.round), 1); return; } owl.os_touch(...p[p.length - 1].map(Math.round), 0); s++; i = 0; };
  if (still.matches) { while (s < S.length) point(); return; }
  (function go() { if (id !== pen) return; for (let k = 0; k < 2 && s < S.length; k++) point(); if (s < S.length) setTimeout(go, 24); })();
}
function open(e) {
  if (hour === e) return; hour = e; document.body.dataset.at = e.dataset.at; if (!owl) return;
  pen++; owl.os_touch(-1000, -1000, 0); light(true); setClock(MONDAY + e.dataset.min * 60); owl.os_tick(clock(), Math.floor(performance.now())); owl.os_demo(+e.dataset.scene); if (e.dataset.scene === '6') owlet(); frame();
}
const hours = [...document.querySelectorAll('.hour')], narrow = matchMedia('(max-width: 820px)');
function look() {                                          // the hour whose words lie in the reading place
  const y = innerHeight * (narrow.matches ? .66 : .5); let best = hours[0]; for (const h of hours) if (h.getBoundingClientRect().top <= y) best = h; open(best);
}
addEventListener('scroll', look, { passive: true }); addEventListener('resize', look);

const li = (b, t) => { const e = document.createElement('li'), x = document.createElement('b'); x.textContent = b; e.append(x, ' ' + t); return e; };
$('facts').append(...OWL_FACTS.map(f => li(f[0], f[1] + '. ' + f[2] + ' (Klasse ' + f[3] + ')'))); $('lands').append(...OWL_LANDS.map(f => li(f[0], f[1] + ' (Klasse ' + f[2] + ')'))); $('words').append(...OWL_WORDS.map(f => li(f[0], f[1] + ', ' + f[2] + ' (Klasse ' + f[3] + ')')));

(async () => {
  try { owl = (await WebAssembly.instantiate(bytes(OWL_WASM))).instance.exports; }
  catch (e) { $('err').textContent = document.documentElement.lang === 'de' ? 'Die Uhr startet in diesem Browser nicht (' + e.message + '). Der Text erzählt den Tag trotzdem.' : 'The watch could not start in this browser (' + e.message + '). The text below still tells its day.'; look(); return; }
  const pack = bytes(OWL_PACK), keep = owl.memory.grow(1) * 65536; mem().set(pack, keep); owl.os_content(keep, pack.length);
  if (typeof OWL_BOOKS !== 'undefined') { const l = bytes(OWL_BOOKS['LISTE.BIN']), at = owl.memory.grow(Math.ceil(l.length / 65536)) * 65536; mem().set(l, at); owl.os_books(at, l.length); }
  owl.os_init(Date.now() >>> 0); owl.os_camera(1); owl.os_voice(1); owl.os_steps(2350); owl.os_phone(0);
  const at = e => { const r = cv.getBoundingClientRect(); return [Math.max(0, Math.min(239, Math.floor((e.clientX - r.left) * 240 / r.width))), Math.max(-22, Math.min(261, Math.floor((e.clientY - r.top) * 284 / r.height) - 22))]; };
  /* the wheel turns the pages of the watch while there are any. After the last one the web page goes on, but not with the same push */
  let turned = 0; cv.addEventListener('wheel', e => {
    const d = Math.sign(e.deltaY), t = performance.now(); if (!d || e.ctrlKey) return;
    if (t - turned < 450) { e.preventDefault(); if (Math.abs(e.deltaY) > 3) turned = Math.max(turned, t - 200); return; }
    if (!dark && owl.os_turn(d)) { e.preventDefault(); turned = t; }
  }, { passive: false });
  const arrow = (x, y) => y >= 238 && x >= 96 && x <= 144; let onArrow = false;      // the small arrow at the lower edge
  const touch = (e, down) => owl.os_touch_at(...at(e), down, Math.floor(performance.now()));
  cv.addEventListener('pointerdown', e => { e.preventDefault(); wake(); if (pen) { pen++; owl.os_touch(-1000, -1000, 0); } if (dark) { light(true); frame(); return; } cv.setPointerCapture(e.pointerId); onArrow = arrow(...at(e)); touch(e, 1); frame(); });
  cv.addEventListener('pointermove', e => { if (cv.hasPointerCapture(e.pointerId)) touch(e, 1); }); cv.addEventListener('pointerup', e => { if (cv.hasPointerCapture(e.pointerId)) { if (onArrow && arrow(...at(e)) && !owl.os_shift(owl.os_pack_room())) { owl.os_touch(-1000, -1000, 0); if (!owl.os_turn(1)) { touch(e, 1); touch(e, 0); } } else touch(e, 0); } frame(); }); cv.addEventListener('pointercancel', () => owl.os_touch(-1000, -1000, 0));
  const h = $('home'), press = () => { wake(); if (dark) { light(true); frame(); } else owl.os_home(1); }, up = () => { owl.os_home(0); frame(); };
  h.addEventListener('pointerdown', e => { h.setPointerCapture(e.pointerId); press(); }); h.addEventListener('pointerup', up); h.addEventListener('pointercancel', up); h.addEventListener('contextmenu', e => e.preventDefault()); cv.addEventListener('contextmenu', e => e.preventDefault());
  h.addEventListener('keydown', e => { if ((e.key === 'Enter' || e.key === ' ') && !e.repeat) { e.preventDefault(); press(); } }); h.addEventListener('keyup', e => { if (e.key === 'Enter' || e.key === ' ') up(); });
  let lie = 0; setInterval(() => { if (owl.os_wants_shake()) owl.os_motion(Math.random() * 6 - 3, Math.random() * 6 - 3, 1000, Math.floor(performance.now())); }, 40);
  hour = 0; look(); (function turn() { if (!document.hidden && $('scr').getBoundingClientRect().bottom > -200) frame(); requestAnimationFrame(turn); })();
})();
}
