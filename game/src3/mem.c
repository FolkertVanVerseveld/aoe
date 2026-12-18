#include "mem.h"

#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

/** Always try to copy with left and right padding, returns empty mv on failure. */
MemView MemView_dup(const MemView *mv, size_t left, size_t right)
{
	// TODO check overflow
	MemView dup = { NULL, 0 };
	size_t need = left + mv->size + right;
	// XXX no idea if this overflow check is optimized away, better than nothing I guess..
	if (need < mv->size)
		return dup;

	void *ptr;
	if (!need || !(ptr = malloc(need)))
		return dup;

	const unsigned char *dst = ptr, *from = mv->data;

	if (left)  memset(dst, 0, left);
	if (true)  memcpy(dst + left, from, mv->size);
	if (right) memset(dst + left + mv->size, 0, right);

	dup.data = ptr;
	dup.size = need;

	return dup;
}

/** Copies mv and appends '\0' to make it C string friendly, returns empty mv on failure. */
MemView MemView_dup_cstr(const MemView *mv)
{
	MemView dup = MemView_dup(mv, 0, 1);
	if (!dup.size)
		return dup;

	char *ptr = dup.data;
	ptr[dup.size - 1] = '\0';

	return dup;
}