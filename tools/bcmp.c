/* bcmp a word at a time (the compiler's runtime has it a byte at a time: ncurses compares its screens with it) */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
int bcmp(const void *a, const void *b, size_t n)
{
	const unsigned char *p = a, *q = b;
	for (; n >= 16; n -= 16, p += 16, q += 16) {
		uint32_t x0, x1, x2, x3, y0, y1, y2, y3;
		memcpy(&x0, p, 4); memcpy(&x1, p + 4, 4); memcpy(&x2, p + 8, 4); memcpy(&x3, p + 12, 4);
		memcpy(&y0, q, 4); memcpy(&y1, q + 4, 4); memcpy(&y2, q + 8, 4); memcpy(&y3, q + 12, 4);
		if ((x0 ^ y0) | (x1 ^ y1) | (x2 ^ y2) | (x3 ^ y3)) return 1;
	}
	for (; n >= 4; n -= 4, p += 4, q += 4) {
		uint32_t x, y;
		memcpy(&x, p, 4); memcpy(&y, q, 4);
		if (x != y) return 1;
	}
	for (; n; n--, p++, q++)
		if (*p != *q) return 1;
	return 0;
}
