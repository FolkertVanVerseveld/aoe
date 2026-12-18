#ifndef AOE_MEM_H
#define AOE_MEM_H 1

#include <stddef.h>
#include <stdlib.h>

typedef struct mem_view {
	const void *data;
	size_t size;
} MemView;

// these functions could be declared external,
// but they're too simple and I prefer to let the compiler decide regarding inlining

/** Return pointer to block in memview, or NULL if out of bounds. */
static inline void *MemView_offset(const MemView *mv, size_t from, size_t size)
{
	if (from > mv->size || from + size > mv->size)
		return NULL;

	return (unsigned char*)mv->data + from;
}

/** Create SubView and always return valid object, may be empty.. */
static inline MemView MemView_sv(const MemView *mv, size_t from, size_t size)
{
	MemView sv = { NULL, 0 };
	void *start = MemView_offset(mv, from, size);

	if (start) {
		sv.data = start;
		sv.size = size;
	}

	return sv;
}

static inline MemView MemView_right(const MemView *mv, size_t from)
{
	MemView sv = { NULL, 0 };
	if (from >= mv->size)
		return sv;

	sv.data = (const unsigned char*)mv->data + from;
	sv.size = mv->size - from;

	return sv;
}

/** Like MemView_sv, but has ptr in mv, is empty when out of bounds. */
static inline MemView MemView_ptr(const MemView *mv, void *ptr)
{
	MemView sv = { NULL, 0 };
	const unsigned char *end = (const unsigned char*)mv->data + mv->size;
	if (ptr < sv.data || (const unsigned char*)ptr > end)
		return sv;

	sv.size = (size_t)(end - (const unsigned char*)ptr);
	sv.data = ptr;

	return sv;
}

// TODO move to mem.c
// NOTE only call this if mv was created using MemView_dup and variants
static inline void MemView_free(MemView *mv)
{
	if (mv->size)
		free(mv->data);
}

/** Always try to copy with left and right padding, returns empty mv on failure. */
MemView MemView_dup(const MemView *mv, size_t left, size_t right);

/** Copies mv and appends '\0' to make it C string friendly, returns empty mv on failure. */
MemView MemView_dup_cstr(const MemView *mv);

/** Yes C11 provides bsearch, no I don't want to depend on that implementation... */
static inline const void *binary_search(const void *key, const void *base, size_t count, size_t element_size, int (*cmp)(const void*, const void*))
{
	const unsigned char *bytes = base;

	for (size_t low = 0, mid, high = count; low < high;) {
		mid = low + (high - low) / 2;
		const void *el = bytes + mid * element_size;
		int r = cmp(key, el);

		if (r < 0)
			high = mid;
		else if (r > 0)
			low = mid + 1;
		else
			return el;
	}

	return NULL;
}

#endif