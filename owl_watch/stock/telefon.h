/* The telephone of the original for the core: calls to and from the saved contacts, and SOS, which only calls the parents. Part of port.c, behind memo.h.
 * Everything here runs in the MMI task. The functions of the original and the evidence for them: sym_phone.h, notes/phone.md. Nothing was tried with a real SIM yet.
 *
 *   no SIM    nothing of the original is touched and the core shows nothing of a telephone, as before
 *   SIM       every 3 seconds: ready and full service? Only then the core has a telephone (os_phone)
 *   out       only numbers that os_call_allowed() lets through, asked right before dialling. SOS changes the number while it wants to dial: the old call is ended first
 *   in        the network asks before anything rings (t_ask). Who is not in the contacts, or hides the number, is refused there
 *   events    three words in memory say whose functions get the events of calls. OURS while our screen is on top, or while a call of ours is running. Otherwise those of the
 *             original: in its old menus only its own screens can show a call, answer and end it, and a call without a screen would be worse than one with the old screen. The
 *             question before the ringing stays ours all the time, so strangers are refused in the old menus too. They are only changed while no call and no request is running
 *   covered   (a window of the original, or "go home"): a call that is running goes on, a timer of our own looks after it until it is over
 *   guard     the functions that the original calls set AUTO->busy for themselves and put the old value back, because some are called from inside our own requests */
#if MIT_TELEFON && __has_include("sym_phone.h")      /* that list of addresses is private and not in git. Without it the watch has no telephone, everything else builds as before */
#include "sym_phone.h"
#define T_LOOK    3000                          /* ms */
#define T_PAUSE   1500                          /* between two calls */
#define T_LOST    10000                         /* the network said that somebody calls, or was asked to dial, and nothing came */
#define T_COVERED 0xEE13                        /* number of the timer */
static int t_phone, t_on, t_in, t_there, t_quit, t_answered, t_loud, t_motor, t_tries, t_gate;      /* t_on: a call of ours, t_in: from outside, t_there: the original knows it, t_quit: it has to end, nobody wants to hear of it any more */
static uint32_t t_look, t_seen, t_asked, t_next, t_light_at; static char t_num[18]; static int t_id;      /* t_id: which call of the original is ours, -1 not known yet */
static void core_tick(void), again(int fast);
static int t_call(void *event), t_request(void *event);
static const uint32_t T_CALL[] = {(uint32_t)t_call, 0}, T_REQUEST[] = {(uint32_t)t_request, 0}, T_REDIAL[] = {0};      /* lists of functions, 0 is the end */

static int t_ours(void) { return *PH_LIST_CALL == T_CALL; }
static int t_idle(void) { return !ph_busy() && !ph_count(PH_ANY, PH_ALL_TYPES, 0); }
static void t_give(void) { if (t_ours()) { *PH_LIST_CALL = keep.phone[0]; *PH_LIST_REQUEST = keep.phone[1]; *PH_LIST_REDIAL = keep.phone[2]; } }
static void t_take(void) { if (!t_ours()) { keep.phone[0] = *PH_LIST_CALL; keep.phone[1] = *PH_LIST_REQUEST; keep.phone[2] = *PH_LIST_REDIAL; *PH_LIST_CALL = T_CALL; *PH_LIST_REQUEST = T_REQUEST; *PH_LIST_REDIAL = T_REDIAL; } }
static void t_shake(int on) { if (on != t_motor) { t_motor = on; sy_part(SY_PART_MOTOR, on); } }
static void t_quiet(void) { memo_stop(); books_stop(); sound_off(); }      /* before the speech needs microphone and speaker */
static void t_new(int in) { t_on = 1; t_in = in; t_there = t_quit = t_answered = t_tries = 0; t_seen = ms; t_asked = ms - 500; t_id = -1; }
static void t_over(int what)                    /* the call is gone. what: as in os_call_event() */
{
	if (!t_on) return;
	t_on = 0; t_next = ms + T_PAUSE; t_shake(0); if (t_loud) { t_loud = 0; ph_speaker_off(); }
	if (!t_quit) os_call_event(what);
}
static void t_talk(void) { if (!t_loud) { t_loud = 1; ph_speaker_on(); } }

/* ---------- what the original calls ---------- */
static void t_ask(void *message, uint32_t sender, void *envelope)      /* may it ring? */
{
	const ph_may_ring_t *m = message; static char n[44]; uint32_t was = AUTO->busy; int i = 0, k = 0, ok = 0; p_alive(); ms = sy_ms();
	if (m->num_len && m->number[0]) {
		if ((m->num_type & 0x70) == 0x10 && m->number[0] != '+') n[i++] = '+';
		while (k < 41 && m->number[k]) n[i++] = m->number[k++];
		n[i] = 0; ok = t_ours() ? !t_on && os_call_incoming(n) : os_call_known(n);
	}
	if (ok && t_ours()) { t_new(1); t_quiet(); page = 0; ui_light_on(UI_LIGHT_SHORT); t_light_at = ms; if (open) again(1); }
	AUTO->busy = was;
	if (ok) ph_vendor_may_ring(message, sender, envelope); else { ph_sim_enter(sender); ph_ring_reply(1, m->call, m->seq); ph_sim_leave(); }
}
static int t_call(void *event)
{
	const ph_ev_call_t *e = event; uint32_t was = AUTO->busy; p_alive(); ms = sy_ms();
	const ph_call_id_t *id = (const ph_call_id_t *)(uintptr_t)e->info;
	if (e->kind == PH_CALL_RINGS) { if (!t_on) { t_new(1); t_quit = 1; } t_there = 1; t_seen = ms; if (id && t_id < 0) t_id = id->call; }      /* one that nobody has asked us about is ended in the next tick */
	else if (e->kind == PH_CALL_OUTGOING || e->kind == PH_CALL_ALERTING) { t_there = 1; t_seen = ms; if (id && t_id < 0) t_id = id->call; }
	else if (e->kind == PH_CALL_CONNECTED) { t_there = 1; if (t_on && !t_quit && !t_in && os_call_want() == 1) { t_talk(); os_call_event(1); } }
	else if (e->kind == PH_CALL_ENDED && !(id && t_id >= 0 && id->call != t_id)) t_over(id && ((const ph_ended_t *)(const void *)id)->was == PH_OUTGOING ? 3 : 2);      /* not the end of somebody who was refused while we talk */
	AUTO->busy = was; return 1;
}
static int t_request(void *event)               /* what has become of our requests */
{
	const ph_ev_request_t *e = event; uint32_t was = AUTO->busy; int bad; p_alive(); ms = sy_ms();
	if (e->stage == 1 && t_on) {
		bad = e->info >= 0x1000 ? *(const uint8_t *)(uintptr_t)e->info : (int)e->info;
		if (e->what == PH_DIAL && bad && !t_in) t_over(3);
		if (e->what == PH_ANSWER && t_in) { if (bad) t_answered = 0; else t_talk(); }
	}
	AUTO->busy = was; return 1;
}

/* ---------- called again and again ---------- */
static void t_service(void)
{
	int ready = ph_sim_ready(PH_SIM) == 1, on;
	if (!ready && !t_ours()) return;
	if (t_idle()) {
		if (!ready) t_give();
		else if (open) { t_take(); if (!t_gate) { t_gate = 1; ph_set_msg(t_ask, PH_MSG_MAY_RING); } }
	}
	on = ready && t_ours() && ph_service(PH_SIM) == PH_SERVICE_FULL;
	if (on != t_phone) { t_phone = on; os_phone(on); }
}
static void t_dial(void)
{
	static ph_dial_t d; const char *n = os_call_number(); uint8_t *p = (uint8_t *)&d; int i;
	if (!os_call_allowed(n)) { t_next = ms + T_PAUSE; os_call_event(3); return; }      /* the last lock: only the saved contacts, never an emergency number */
	if (!t_idle()) { t_next = ms + 300; return; }
	t_quiet(); for (i = 0; i < (int)sizeof d; i++) p[i] = 0;
	d.type = PH_VOICE; for (i = 0; n[i] && i < 17; i++) { d.number[i] = (uint8_t)n[i]; t_num[i] = n[i]; } t_num[i] = 0;
	t_new(0); ph_request(PH_DIAL, &d, 0, 0);
}
static int t_same(void) { const char *n = os_call_number(); int i; for (i = 0; n[i] && n[i] == t_num[i]; i++) { } return !n[i] && !t_num[i]; }
static void telefon(void)                       /* in every tick behind the core */
{
	int want = os_call_want(), there;
	if (!t_on && !want && !os_sos() && ms - t_look >= T_LOOK) { t_look = ms; t_service(); }
	if (!t_phone && !t_on) return;
	if (t_on) {
		there = ph_count(PH_ANY, PH_ALL_TYPES, 0) > 0;
		if (there) { t_there = 1; t_seen = ms; }
		else if ((ms - t_seen > (t_there ? 2000u : T_LOST) && !ph_busy()) || ms - t_seen > 60000) { t_over(t_in ? 2 : 3); return; }      /* its end got lost */
		if (t_in ? want < 2 : (want != 1 && want != 2) || !t_same()) { t_quit = 1; t_shake(0); }      /* hung up, refused, or SOS goes on to the next one */
		if (t_quit) { if (there && ms - t_asked >= 500 && !ph_busy()) { t_asked = ms; ph_request(PH_END_ALL, 0, 0, 0); } }      /* asked again until it is really over */
		else if (t_in && want == 2 && t_there && !t_answered && ms - t_asked >= 500) { t_asked = ms; t_shake(0); t_quiet(); t_answered = ph_answer(1) == 0; if (!t_answered && ++t_tries > 6) os_call_event(2); }
		else if (t_in && want == 3) t_shake(os_alarm() && ms % 2000 < 600);      /* the bell is the one of the core, os_alarm() */
		if (!t_quit && !t_loud && ph_count(PH_CONNECTED, PH_ALL_TYPES, 0)) { t_talk(); if (want == 1) os_call_event(1); }      /* the event got lost */
		if (open && (want == 1 || want == 3) && ms - t_light_at >= 4000) { t_light_at = ms; ui_light_on(UI_LIGHT_SHORT); }
	} else if (want == 1) { if ((int32_t)(ms - t_next) >= 0) t_dial(); }
	else if (want) os_call_event(2);             /* the core still thinks of a call that is gone */
}
static void t_covered(void *arg)
{
	(void)arg; if (open) return;
	begin_time(); core_tick(); telefon(); end_time();
	if (t_on || os_call_want()) ui_timer(T_COVERED, 500, t_covered); else if (t_idle()) t_give(); else ui_timer(T_COVERED, 500, t_covered);
}
static void telefon_leaves(void) { t_shake(0); if (t_ours()) ui_timer(T_COVERED, t_on || os_call_want() ? 500 : 20, t_covered); }      /* covered or closed. The lists go back from the timer, so not in the middle of an event */
static void telefon_opens(void) { ui_timer_stop(T_COVERED); t_look = ms - T_LOOK; }
static void telefon_begins(void) { if (t_ours()) t_give(); }      /* new variables: whatever is running now belongs to the original */
static int telefon_busy(void) { return t_on || os_call_want(); }
/* Without a telephone 4 seconds lead to our page with "Altes Menü" and "Ausschalten", 8 switch off. With one the 5 seconds of SOS lie between them, and a child that is afraid holds on. So then that
 * page only comes from the pages of the parents, and the watch does not go off while SOS is there */
static int telefon_page(int parents) { return !t_phone || (parents && !telefon_busy()); }
static int telefon_stays_on(void) { return t_phone && (os_sos() || telefon_busy()); }
#else
static void telefon(void) { }
static void telefon_leaves(void) { }
static void telefon_opens(void) { }
static void telefon_begins(void) { }
static int telefon_busy(void) { return 0; }
static int telefon_page(int parents) { (void)parents; return 1; }
static int telefon_stays_on(void) { return 0; }
#endif
