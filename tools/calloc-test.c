/* Compile with the same objects as BusyBox, e.g. with the release zig on PATH:
 * tools/zcc -O2 -fno-builtin -static tools/calloc-test.c work/calloc.o work/string-i386.o -o /tmp/calloc-test
 * qemu-i386 /tmp/calloc-test */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int check(size_t count, size_t size)
{
	size_t n = count * size;
	unsigned char *p = calloc(count, size);
	if (!p) return 1;
	for (size_t i = 0; i < n; i++)
		if (p[i]) return 1;
	memset(p, 0xa5, n);
	free(p);
	return 0;
}

static int rejected(size_t count, size_t size)
{
	errno = 0;
	return calloc(count, size) == NULL && errno == ENOMEM;
}

int main(void)
{
	for (int pass = 0; pass < 2; pass++) {
		for (size_t n = 1; n <= 300; n++)
			if (check(n, 1) || check(3, n)) return 1;
		if (check(4097, 3) || check(0, SIZE_MAX) || check(SIZE_MAX, 0)) return 1;
	}
	if (!rejected(SIZE_MAX / 2 + 1, 2) || !rejected(2, SIZE_MAX / 2 + 2) ||
	    !rejected(1, SIZE_MAX) || !rejected(PTRDIFF_MAX, 2)) return 1;
	puts("calloc ok");
	return 0;
}
