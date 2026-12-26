/* Sound inside the original software. The core makes samples (os_sound in owl.h), the original plays them as a WAV file in memory. Part of port.c.
 *
 *   numbers   sample n of the core is heard at the time n / 8 ms of sy_ms(). So nothing has to be remembered when a piece ends and the next begins
 *   piece     at most 10 seconds, 160 KB from the memory pool of the original, only while something sounds. It ends where the core has a silence, and when the
 *             original says "end" the next one is started at once, before the next beat or breath. That needs no timer, so it works in the dark too
 *   ahead     the original reads 32 KB as soon as it can, two seconds of our sound: 16 KB at once if the speaker is awake (otherwise 90 ms later), 16 KB
 *             more 110 ms or more after the call, then 2 KB at a time [A, seen in the emulator with this file]. So what it has read cannot be changed any
 *             more. When something begins, a new piece begins. When something only ends, the loudness goes down in three steps
 *
 * S_LATE, the time from the call to the first sample that is heard, is a GUESS (the emulator has no sound chip, it was 160 to 230 ms there). Measure it on the
 * watch: as much as the click comes behind the arm of the metronome, S_LATE must be larger. It moves all sounds by the same time, it cannot make them uneven */
#define S_RATE   8000
#define S_LEN    (S_RATE * 10)
#define S_LATE   200                            /* ms */
#define S_READ   2200                           /* ms */
#define S_VOLUME 13                             /* of 16. How loud a sample may be is decided in the core, by the setting of the parents */
#define S_MS(t)  ((t) * (S_RATE / 1000))
typedef struct { uint32_t head[11]; int16_t v[S_LEN]; } Wave;
static Wave *wave; static uint32_t w_first, w_made, w_end, w_rest, w_piece; static int w_on, w_fade;      /* numbers of the first sample of the piece, of the first one that is not yet written, and of the first one behind the piece */

static void sound_next(void);
static void sound_done(int result, void *piece) /* from the original, in our task: at its end, or somebody else needs the speaker */
{
	if (result == SY_SND_GOOD || (uint32_t)(uintptr_t)piece != w_piece) return;
	w_on = 0; w_rest = ms = sy_ms(); if (result == SY_SND_END && open) sound_next();
}
static void sound_stop(void) { if (w_on) { w_on = 0; w_piece++; doing(D_SOUND); sy_sound_stop(); doing(D_CORE); } w_fade = 0; }
static void sound_off(void) { sound_stop(); if (wave) { sy_free(wave, 0, 0, 0); wave = 0; } }      /* our screen is left, or everything is silent */
static void sound_write(uint32_t to)            /* up to number to */
{
	int n; if ((int32_t)(to - w_end) > 0) to = w_end;
	n = (int)(to - w_made); if (n > 0) { os_sound(wave->v + (w_made - w_first), n, w_made, S_MS(ms)); w_made = to; }
}
static void sound_next(void)                    /* a new piece, if there is anything to hear */
{
	static const uint32_t KOPF[11] = {0x46464952u, 36, 0x45564157u, 0x20746D66u, 16, 0x00010001u, S_RATE, S_RATE * 2, 0x00100002u, 0x61746164u, 0};
	uint32_t heard = S_MS(ms), *p, *end; int i;
	sound_stop();
	if (!os_sound(0, 0, heard, heard)) { sound_off(); return; }
	if (!wave && !(wave = sy_alloc(SY_OWL_ID, sizeof *wave, 0, "owl", 1, 0))) { w_rest = ms; return; }
	w_first = w_made = heard + S_MS(S_LATE); w_end = w_first + S_LEN;
	sound_write(w_first + S_MS(dark ? S_READ + 1300 : 1250));      /* a bit more than the first 16 KB. The next 16 KB are ready after two ticks. In the dark the next tick is far away */
	if ((heard = os_sound_gap(w_first + S_MS(2500), w_end, S_MS(S_LATE + 100))) != 0) w_end = heard;
	for (p = (uint32_t *)(wave->v + ((w_made - w_first) & ~1u)), end = (uint32_t *)(wave->v + S_LEN), i = (int)(w_made - w_first) & 1; p < end; p++) { *p = i ? *p & 0xFFFF : 0; i = 0; }      /* silence, in case a tick comes late */
	for (i = 0; i < 11; i++) wave->head[i] = KOPF[i];
	i = (int)(w_end - w_first) * 2; wave->head[1] += (uint32_t)i; wave->head[10] = (uint32_t)i;
	doing(D_SOUND); w_on = sy_play_memory(wave, 44 + (uint32_t)i, SY_SND_WAV, SY_ONCE, sound_done, (void *)(uintptr_t)++w_piece, SY_VOLUME(S_VOLUME), 4) == 0;      /* 4 as in both places of the original that call this */
	doing(D_CORE); if (!w_on) w_rest = ms;
}
static void sound(void)                         /* in every tick after the core */
{
	uint32_t heard = S_MS(ms), to; int r = os_sound(0, 0, w_on ? w_made : heard, heard);
	if (r == 2) { sound_next(); return; }
	if (w_fade) { if (++w_fade < 5) sy_volume(6, SY_VOLUME(S_VOLUME * (5 - w_fade) / 4)); else { int16_t one; sound_stop(); os_sound(&one, 1, heard, heard); w_rest = ms + 1500; } return; }      /* until then the end of the tone is over in the core too */
	if (r == 3 && w_on) { w_fade = 1; return; }
	if (!w_on) { if (!r) sound_off(); else if ((int32_t)(ms - w_rest) > 300) sound_next(); return; }
	to = heard + S_MS(S_READ + 2000); if (!dark && (int32_t)(to - w_made) > S_MS(480)) to = w_made + S_MS(480);      /* so far, because the glass can get dark at any time, and then the next tick is a second away */
	sound_write(to);
	if ((int32_t)(heard - w_end) > S_MS(1000)) { w_on = 0; w_piece++; }      /* its end got lost */
}
