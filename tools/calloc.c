/* Zig's calloc inlines a byte loop. Use the same allocator and let string-i386.S
 * clear the allocation with REP STOSD. Build with -fno-builtin so the compiler
 * cannot turn malloc followed by memset back into a call to calloc. */
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void *calloc(size_t count, size_t size)
{
	size_t bytes;
	if (__builtin_mul_overflow(count, size, &bytes) || bytes > PTRDIFF_MAX) {
		errno = ENOMEM;
		return NULL;
	}
	void *p = malloc(bytes);
	if (p)
		memset(p, 0, bytes);
	return p;
}
