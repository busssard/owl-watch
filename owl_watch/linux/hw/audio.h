#ifndef AUDIO_H
#define AUDIO_H
#include "mt6261.h"
void tone_open(void);                    /* power up in the order of stock, still silent. About 10 ms. tone() does it by itself */
void tone(unsigned hz, int loud);        /* loud: 0 silent, 1 soft, 2 loud, never more. Starts and ends softly, returns after at most 80 ms, the tone goes on */
void tone_off(void);                     /* ends softly, then switches everything off again */
/* for the test: n 1 to 3 as above but step 3 is stronger, 4 to 6 the amplifier alone. Takes 0.7 s. Gives registers with their value before, during, after */
typedef struct { uint32_t a; uint16_t v[3]; } Seen;
enum { SEEN = 24 };
const Seen *tone_test(int n);
#endif
