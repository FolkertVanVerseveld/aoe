#include "../legacy.h"
#include "../../src/engine/endian.h"

#include <stdlib.h>
#include <string.h>

struct mem_view {
	const void *data;
	unsigned size;
};

struct drs_list {
	uint32_t type;
	uint32_t offset;
	uint32_t size;
};

struct drs_item {
	uint32_t id;
	uint32_t offset;
	uint32_t size;
};

struct drs_hdr {
	char copyright[40];
	char version[16];
	uint32_t nlist;
	uint32_t listend;
};

struct drs {
	struct mem_view mv;

	struct drs_hdr hdr;
	struct drs_list *lst; // count is stored in hdr.nlist

	struct drs_item_list {
		struct drs_item *data;
		unsigned count, cap;
	} items;
};

typedef struct mem_view MemView;

/** Return pointer to block in memview, or NULL if out of bounds. */
static inline void *MemView_offset(const MemView *mv, size_t from, size_t size)
{
	if (from > mv->size || from + size > mv->size)
		return NULL;

	return (const unsigned char*)mv->data + from;
}

static inline MemView MemView_sv(const MemView *mv, size_t from, size_t size)
{
	MemView sv = { NULL, 0 };

	if (from > mv->size || from + size > mv->size)
		return sv;

	sv.data = (const unsigned char*)mv->data + from;
	sv.size = size;

	return sv;
}

static int qsort_cmp_drs_item(const void *a, const void *b)
{
	const struct drs_item *i1 = a, *i2 = b;
	return i1->id == i2->id ? 0 : i1->id > i2->id ? 1 : -1;
}

static bool drs_item_list_grow(struct drs_item_list *lst, unsigned size)
{
	if (lst->cap >= lst->count + size)
		return true;

	unsigned newcap = lst->cap + size + lst->count / 2;
	struct drs_item *p = realloc(lst->data, newcap * sizeof *p);
	if (!p)
		return false;

	lst->data = p;
	lst->cap = newcap;

	return true;
}

static void drs_item_list_free(struct drs_item_list *lst)
{
	if (lst->cap)
		free(lst->data);
}

DRS *DRS_open(const void *mem, size_t size)
{
	DRS *d = malloc(sizeof *d);
	if (!d)
		return NULL;

	d->mv.data = mem;
	d->mv.size = size;
	d->hdr.nlist = 0;
	d->hdr.listend = 0;
	d->lst = NULL;
	d->items.data = NULL;
	d->items.count = 0;
	d->items.cap = 0;

	// read header
	MemView *mv = &d->mv;
	struct drs_hdr *hdr = &d->hdr;
	{
		struct drs_hdr *from = mv->data;

		if (mv->size < sizeof *hdr)
			goto fail;

		memcpy(hdr->copyright, from->copyright, 40);
		memcpy(hdr->version  , from->version  , 16);

		hdr->nlist   = le32toh(from->nlist);
		hdr->listend = le32toh(from->listend);
	}
	// read lists
	{
		struct drs_list *lst, *from;
		unsigned nlist = d->hdr.nlist;
		size_t lstsz = nlist * sizeof * lst;

		if (!(from = MemView_offset(mv, sizeof *hdr, lstsz)) || !(lst = malloc(lstsz)))
			goto fail;

		struct drs_list *dst = lst;

		for (unsigned i = 0; i < nlist; ++i, ++dst, ++from) {
			dst->type   = le32toh(from->type);
			dst->offset = le32toh(from->offset);
			dst->size   = le32toh(from->size);
		}

		d->lst = lst;

		// second pass: read items from each list
		// we do second pass as it's more memory pattern friendly
		for (unsigned i = 0; i < nlist; ++i) {
			lst = &d->lst[i];

			struct drs_item *items = MemView_offset(mv, lst->offset, lst->size * sizeof *items);
			if (!items)
				continue;

			struct drs_item *from = items;
			if (!drs_item_list_grow(&d->items, lst->size))
				goto fail;

			for (unsigned j = 0; j < lst->size; ++j, ++from) {
				struct drs_item item;

				item.id = le32toh(from->id);
				item.offset = le32toh(from->offset);
				item.size = le32toh(from->size);

				d->items.data[d->items.count++] = item;
			}
		}

		qsort(d->items.data, d->items.count, sizeof(struct drs_item), qsort_cmp_drs_item);
	}

	return d;
fail:
	DRS_free(d);
	return NULL;
}

void DRS_free(DRS *drs)
{
	if (!drs)
		return;

	drs_item_list_free(&drs->items);
	if (drs->lst) free(drs->lst);

	free(drs);
}

/** Yes C11 provides bsearch, no I don't want to depend on that implementation... */
const void *binary_search(const void *key, const void *base, size_t count, size_t element_size, int (*cmp)(const void*, const void*))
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

bool DRS_load(const DRS *drs, unsigned id)
{
	struct drs_item needle = { .id = id }, *item;

	item = binary_search(&needle, drs->items.data, drs->items.count, sizeof(struct drs_item), qsort_cmp_drs_item);

	return item != NULL;
}