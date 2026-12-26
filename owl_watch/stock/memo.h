/* Voice memos with the recorder of the original. The core (os_voice_state()) says what it wants, the files are e:\\OWL\\MEMO\\0.AMR to 9.AMR. Part of port.c, behind speicher.h.
 * They stay on the watch: nothing here sends anything. The core shows a red page as long as it records, and ends after 30 seconds. */
static int m_order, m_on; static uint32_t m_token;
static const sy_char *m_path(int place)
{
	static char n[] = "MEMO\\0.AMR"; if (place < 0) { n[4] = 0; } else { n[4] = '\\'; n[5] = (char)('0' + place); }
	return p_path(n);
}
static void memo_done(int result, void *token)  /* from the original, in our task */
{
	if (result == SY_SND_GOOD || !m_on || (uint32_t)(uintptr_t)token != m_token) return;
	m_on = 0; m_token++; os_voice_over(result == SY_SND_END); m_order = os_voice_state();
}
static void memo_stop(void) { int was = m_order; m_order = 0; if (m_on) { m_on = 0; m_token++; doing(was >> 8 == 1 ? D_MEMO : D_PLAY); if (was >> 8 == 1) sy_record_stop(); else sy_sound_stop(); doing(D_CORE); } }
static void memo(void)                          /* in every tick behind the core, before books() and sound() */
{
	int want = page ? 0 : os_voice_state(), place = want & 0xFF, r = -1;
	if (want >= 0x300 || place > 9) want = 0;
	if (want == m_order) return;
	memo_stop(); if (!want) return;
	books_stop(); sound_off(); m_order = want; l_before();
	if (b_chip()) {
		doing(D_MEMO);
		if (want >> 8 == 1) {
			if (p_folder() && (sy_attributes(m_path(-1)) >= 0 || sy_mkdir(m_path(-1)) == 0)) {
				const sy_char *w = m_path(place); if (sy_attributes(w) >= 0) sy_delete(w);
				doing(D_MEMO); m_on = 1; r = sy_record(m_path(place), SY_SND_AMR, 0, memo_done, (void *)(uintptr_t)++m_token);
			}
		} else if (sy_attributes(m_path(place)) >= 0) { doing(D_PLAY); m_on = 1; r = sy_play_file(m_path(place), SY_ONCE, 0, memo_done, (void *)(uintptr_t)++m_token, SY_VOLUME(14), 4); }
		doing(D_CORE);
	}
	if (r) { m_on = 0; os_voice_over(0); m_order = 0; }
}
static void memo_off(void) { if (os_voice_state()) os_voice_over(1); memo_stop(); }      /* our screen is left: what was recorded until now is kept */
