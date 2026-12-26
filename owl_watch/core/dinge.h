/* More small pictures: for the plan of the day, for the school bag, and the glass of water. Part of owl.c, included by termine.h behind bild().
 * They are data and not code, about 50 bytes each instead of 200. The field goes from -32 to 32 as in bild(), which calls ding() for every number from NBILD on.
 *
 *   QL line: colour, from x y, to x y, how thick      QD disc: colour, x y, radius      QR box: colour, x y, width, height, how round
 *   QP shape: colour, number of corners (at most 12), then x y of each                  QZ the end of a picture */

enum { SONNE = 21, TASSE, RANZEN, SCHULHAUS, TELLER, HEFT, DRAUSSEN, DRACHEN, BROT, BETT, KORB, FAMILIE, SCHUH, SPIEL, PALETTE_, GLAS,
	DOSE, FLASCHE, TURNBEUTEL, MAEPPCHEN, JACKE, NOTEN, SCHLUESSEL, BRILLE, REGENJACKE, STIEFEL, MUETZE, HANDSCHUHE, CREME, REGAL, GEIGE, TUECHER, HEFTE, GELD, HELM, TEDDY, HAUSSCHUH, ZETTEL, NBILDER };
enum { qI, qW, qB, qC, qY, qG, qV, qM, qS, qK, qH, qF, qO, qN };           /* the colours */
static const uint32_t QCOL[] = {0x1B1A3A, 0xFFFFFF, 0x2C66D9, 0xE5533D, 0xFFC22E, 0x1F8A5B, 0x6B4FC4, 0xD9DCEB, 0x6A6E8C, 0x8CC8F2, 0x8A5A34, 0xF3C19A, 0xF08A3C, 0xE6C79A};
#define QL(c, ...) 1 | (c) << 3, __VA_ARGS__
#define QD(c, ...) 2 | (c) << 3, __VA_ARGS__
#define QR(c, ...) 3 | (c) << 3, __VA_ARGS__
#define QP(c, ...) 4 | (c) << 3, __VA_ARGS__
#define QZ 0
static const int8_t DING[] = {
	/* the day */
	QL(qY, 0,-28, 0,-18, 5), QL(qY, -20,-18, -14,-10, 5), QL(qY, 20,-18, 14,-10, 5), QL(qY, -29,2, -21,4, 5), QL(qY, 29,2, 21,4, 5), QD(qY, 0,9,16), QR(qG, -30,10, 60,17, 6), QZ,                                      /* the sun rises */
	QL(qC, 8,-2, 18,-2, 5), QL(qC, 18,-2, 18,11, 5), QL(qC, 18,11, 8,11, 5), QR(qC, -20,-8, 30,28, 7), QL(qS, -11,-14, -8,-21, 3), QL(qS, -8,-21, -11,-28, 3), QL(qS, 1,-14, 4,-21, 3), QL(qS, 4,-21, 1,-28, 3), QR(qS, -28,23, 54,5, 2), QZ,      /* cup */
	QL(qI, -8,-14, -8,-24, 4), QL(qI, -8,-24, 8,-24, 4), QL(qI, 8,-24, 8,-14, 4), QR(qS, -28,4, 56,18, 6), QR(qB, -23,-16, 46,43, 9), QR(qK, -23,-16, 46,23, 9), QR(qY, -15,2, 8,11, 2), QR(qY, 7,2, 8,11, 2), QZ,                    /* satchel */
	QP(qC, 4, -30,-5, -22,-18, 22,-18, 30,-5), QR(qN, -28,-5, 56,31, 1), QR(qN, -10,-19, 20,30, 1), QP(qC, 3, -14,-17, 0,-31, 14,-17), QD(qW, 0,-8, 7), QL(qI, 0,-8, 0,-12, 2), QL(qI, 0,-8, 3,-7, 2), QR(qB, -23,3, 10,10, 1), QR(qB, 13,3, 10,10, 1), QR(qH, -6,9, 12,17, 2), QZ,      /* school */
	QD(qS, 0,2,21), QD(qW, 0,2,19), QD(qM, 0,2,13), QD(qG, -5,0,6), QD(qO, 5,6,6), QL(qS, -28,-18, -28,24, 4), QL(qS, -31,-22, -31,-10, 2), QL(qS, -25,-22, -25,-10, 2), QL(qS, -31,-10, -25,-10, 2), QL(qS, 28,-20, 28,24, 5), QZ,         /* plate */
	QR(qB, -25,-27, 40,54, 4), QR(qW, -19,-20, 28,15, 2), QL(qI, -15,-15, 5,-15, 2), QL(qI, -15,-10, 0,-10, 2), QL(qY, 7,20, 23,-8, 9), QL(qC, 24,-10, 26,-14, 9), QP(qF, 3, 2,15, 11,21, 1,28), QL(qI, 2,26, 3,24, 3), QZ,                  /* exercise book and pencil */
	QD(qY, 21,-20,9), QL(qH, -8,4, -8,26, 8), QD(qG, -19,-3,11), QD(qG, 3,-3,11), QD(qG, -8,-15,14), QR(qG, -30,24, 60,6, 3), QD(qC, 18,17,8), QL(qW, 12,15, 24,19, 2), QZ,                                                   /* tree, sun and ball */
	QP(qC, 4, 8,-30, 25,-10, -5,16, -12,-12), QP(qY, 3, 8,-30, -5,16, -12,-12), QL(qI, 8,-29, -5,16, 1), QL(qI, -5,16, -13,20, 2), QL(qI, -13,20, -13,26, 2), QL(qI, -13,26, -24,29, 2), QD(qB, -13,21,4), QD(qG, -23,28,4), QZ,                /* kite */
	QR(qH, -26,-20, 52,42, 14), QR(qN, -22,-16, 44,34, 11), QR(qY, -16,-10, 32,22, 2), QD(qO, -7,-3,4), QD(qO, 7,5,4), QD(qO, 9,-6,2), QZ,                                                                               /* bread with cheese */
	QP(qY, 9, 21,-30, 11,-28, 5,-20, 8,-11, 17,-7, 25,-10, 17,-13, 13,-19, 15,-26), QL(qH, -28,-4, -28,27, 5), QL(qH, 28,8, 28,27, 5), QR(qM, -25,6, 16,10, 4), QD(qF, -16,4,7), QR(qB, -11,5, 38,15, 5), QR(qH, -28,17, 56,6, 1), QZ,       /* bed and moon */
	QL(qH, -19,0, 0,-26, 4), QL(qH, 0,-26, 19,0, 4), QD(qC, -9,-4,9), QD(qG, 8,-5,9), QP(qO, 4, -27,-2, 27,-2, 20,27, -20,27), QL(qH, -22,8, 22,8, 3), QL(qH, -19,17, 19,17, 3), QZ,                                              /* basket */
	QR(qB, -29,-2, 22,30, 9), QD(qF, -18,-14,10), QR(qC, 7,-2, 22,30, 9), QD(qF, 18,-14,10), QR(qY, -9,10, 18,18, 7), QD(qF, 0,3,8), QZ,                                                                                 /* family */
	QP(qB, 7, -26,-12, -8,-12, 2,1, 22,7, 28,19, -26,19, -28,4), QR(qI, -29,17, 59,8, 4), QL(qW, -7,-2, 0,-7, 3), QL(qW, -1,4, 7,-1, 3), QL(qC, -26,-9, -10,-9, 5), QZ,                                                            /* shoe */
	QR(qC, -29,-5, 33,33, 7), QD(qW, -21,3,3), QD(qW, -12,12,3), QD(qW, -4,20,3), QP(qB, 4, 13,-8, 19,-8, 27,24, 5,24), QD(qB, 16,-15,9), QR(qB, 3,21, 26,7, 3), QZ,                                                        /* die and figure */
	QL(qN, -9,2, 7,0, 44), QD(qW, 13,11,5), QD(qC, -18,-4,5), QD(qY, -8,-12,5), QD(qB, 6,-12,5), QD(qG, -16,9,5), QD(qV, -4,14,5), QL(qH, 12,4, 25,-19, 4), QL(qI, 26,-21, 29,-27, 6), QZ,                                              /* palette */
	QP(qS, 4, -20,-28, 20,-28, 15,29, -15,29), QP(qW, 4, -17,-28, 17,-28, 12,26, -12,26), QP(qK, 4, -15,-10, 15,-10, 12,26, -12,26), QL(qW, -8,-3, -6,17, 3), QZ,                                                           /* glass of water */
	/* the bag */
	QR(qB, -29,-12, 58,35, 9), QR(qK, -29,-12, 58,15, 8), QL(qI, -28,3, 28,3, 2), QR(qY, -7,-2, 14,11, 3), QZ,                                                                                                    /* lunch box */
	QL(qI, 0,-24, 0,-28, 6), QR(qI, -8,-24, 16,10, 3), QR(qK, -13,-15, 26,44, 8), QR(qB, -13,0, 26,13, 0), QL(qW, -7,-9, -7,-4, 3), QZ,                                                                               /* bottle */
	QL(qI, -9,-16, -19,-28, 3), QL(qI, 9,-16, 19,-28, 3), QP(qC, 6, -12,-15, 12,-15, 25,17, 19,28, -19,28, -25,17), QL(qI, -13,-15, 13,-15, 5), QD(qW, 0,10,10), QD(qI, 0,10,4), QZ,                                               /* gym bag */
	QL(qY, -15,-4, -9,-20, 7), QL(qC, 1,-4, 4,-23, 7), QL(qG, 15,-4, 20,-19, 7), QR(qV, -30,-7, 60,28, 12), QL(qW, -21,1, 21,1, 3), QD(qY, 22,4,4), QZ,                                                                    /* pencil case */
	QP(qC, 10, -12,-25, 12,-25, 30,1, 20,12, 16,6, 16,27, -16,27, -16,6, -20,12, -30,1), QL(qI, 0,-22, 0,26, 3), QL(qI, -11,-25, 11,-25, 5), QR(qI, -11,9, 7,3, 1), QR(qI, 5,9, 7,3, 1), QZ,                                          /* jacket */
	QR(qS, -23,-29, 46,58, 3), QR(qW, -21,-27, 42,54, 2), QL(qS, -17,-15, 17,-15, 1), QL(qS, -17,-7, 17,-7, 1), QL(qS, -17,1, 17,1, 1), QL(qS, -17,9, 17,9, 1), QL(qS, -17,17, 17,17, 1), QD(qI, -6,9,7), QL(qI, 0,9, 0,-16, 3), QL(qI, 0,-16, 11,-10, 6), QZ,      /* sheet of music */
	QD(qY, -16,0,14), QD(qI, -20,0,4), QL(qY, -4,0, 28,0, 7), QL(qY, 17,0, 17,11, 6), QL(qY, 27,0, 27,13, 6), QZ,                                                                                              /* key */
	QL(qC, -24,-8, -31,-13, 5), QL(qC, 24,-8, 31,-13, 5), QL(qB, -5,-9, 5,-9, 5), QD(qB, -14,-7,13), QD(qB, 14,-7,13), QD(qK, -14,-7,9), QD(qK, 14,-7,9), QL(qB, -27,17, -14,23, 5), QL(qB, -14,23, 0,17, 5), QL(qB, 0,17, 14,23, 5), QL(qB, 14,23, 27,17, 5), QZ,      /* goggles and waves */
	QD(qY, 0,-17,14), QD(qO, 0,-16,8), QP(qY, 10, -11,-11, 11,-11, 27,5, 19,14, 15,9, 17,28, -17,28, -15,9, -19,14, -27,5), QD(qI, 0,2,2), QD(qI, 0,12,2), QD(qI, 0,22,2), QL(qB, -26,-24, -28,-17, 4), QL(qB, 27,-26, 25,-19, 4), QZ,             /* raincoat */
	QP(qG, 7, -16,-26, 8,-26, 8,4, 25,11, 29,25, -16,25, -17,0), QR(qY, -18,-28, 28,8, 2), QR(qI, -17,22, 47,7, 3), QZ,                                                                                        /* rubber boot */
	QP(qC, 9, -23,9, -22,-3, -16,-13, -7,-18, 7,-18, 16,-13, 22,-3, 23,9, 0,12), QD(qY, 0,-22,8), QR(qB, -28,7, 56,16, 7), QL(qW, -20,15, 20,15, 3), QZ,                                                                  /* woollen hat */
	QL(qB, -11,3, -4,-6, 8), QR(qB, -29,-26, 20,42, 10), QR(qY, -30,12, 22,13, 4), QL(qB, 11,3, 4,-6, 8), QR(qB, 9,-26, 20,42, 10), QR(qY, 8,12, 22,13, 4), QZ,                                                           /* mittens */
	QP(qO, 4, -15,-28, 15,-28, 11,16, -11,16), QR(qS, -10,15, 20,13, 3), QD(qY, 0,-8,7), QL(qY, 0,-21, 0,-21, 4), QL(qY, 0,5, 0,5, 4), QL(qY, -11,-14, -11,-14, 4), QL(qY, 11,-14, 11,-14, 4), QL(qY, -9,1, -9,1, 4), QL(qY, 9,1, 9,1, 4), QZ,      /* sun cream */
	QR(qC, -27,-24, 11,46, 2), QR(qY, -15,-17, 10,39, 2), QR(qB, -4,-27, 12,49, 2), QL(qG, 16,16, 25,-15, 10), QL(qW, -24,-15, -19,-15, 3), QL(qW, -1,-18, 5,-18, 3), QR(qH, -31,21, 62,6, 2), QZ,                                      /* books on a shelf */
	QL(qH, 0,0, 0,-28, 6), QD(qH, 0,-28,4), QD(qO, 0,-1,11), QD(qO, 0,15,14), QD(qI, 0,5,4), QL(qI, -6,17, 6,17, 3), QL(qW, 0,-24, 0,17, 1), QL(qH, 23,-28, 23,27, 3), QL(qM, 27,-27, 27,26, 1), QZ,                                      /* violin */
	QP(qM, 6, -14,4, -10,-22, -1,-13, 7,-28, 15,-9, 14,4), QR(qK, -28,0, 56,26, 5), QR(qB, -28,14, 56,12, 5), QL(qI, -15,4, 15,4, 4), QZ,                                                                              /* tissues */
	QR(qG, -14,-29, 40,50, 3), QR(qC, -26,-20, 40,50, 3), QR(qW, -20,-13, 28,14, 2), QL(qS, -16,-8, 3,-8, 2), QL(qS, -16,-4, -2,-4, 2), QZ,                                                                               /* two exercise books */
	QD(qO, 14,-11,16), QD(qY, 14,-11,13), QD(qO, -9,8,20), QD(qY, -9,8,17), QL(qO, -14,2, -8,-3, 4), QL(qO, -8,-3, -8,19, 4), QZ,                                                                                 /* coins */
	QL(qI, -16,8, -5,26, 3), QL(qI, -5,26, 13,8, 3), QP(qC, 8, -29,10, -27,-6, -17,-20, -2,-25, 15,-21, 26,-8, 31,8, 0,13), QL(qI, -16,-9, -10,-15, 5), QL(qI, -2,-11, 1,-18, 5), QL(qI, 13,-9, 13,-15, 5), QR(qI, -29,7, 60,5, 2), QZ,        /* helmet */
	QD(qH, -16,-21,8), QD(qH, 16,-21,8), QD(qN, -16,-21,4), QD(qN, 16,-21,4), QR(qH, -21,8, 42,22, 10), QD(qH, 0,-8,20), QD(qN, 0,-1,9), QD(qI, 0,-5,3), QD(qI, -8,-13,3), QD(qI, 8,-13,3), QD(qN, 0,22,7), QZ,                         /* teddy */
	QP(qV, 6, -29,14, -27,-1, -17,-9, -6,-7, 4,8, 5,17), QL(qV, 8,14, 26,10, 8), QR(qH, -30,14, 60,8, 4), QD(qY, -17,-6,7), QZ,                                                                                  /* slipper */
	QP(qY, 5, -30,0, -15,-18, 29,-18, 29,18, -15,18), QD(qI, -18,0,4), QZ };                                                                                                                      /* a label, for own things */

static void ding(int n, int cx, int cy, int s)
{
	const int8_t *q = DING; int op; bcx = cx; bcy = cy; bs = s;
	if (n >= NBILDER) { bild(NBILD - 1, cx, cy, s); return; }
	for (n -= NBILD; ; ) {
		uint16_t c; op = *q++;
		if (!op) { if (!n--) return; continue; }
		c = RGB(QCOL[op >> 3]); op &= 7;
		if (op == 4) { op = *q++; if (!n) bp(c, op, q); q += 2 * op; continue; }
		if (!n) { if (op == 1) bl(q[0], q[1], q[2], q[3], q[4], c); else if (op == 2) bd(q[0], q[1], q[2], c); else br(q[0], q[1], q[2], q[3], q[4], c); }
		q += op == 2 ? 3 : 5;
	}
}
