#include "../legacy.h"

#include <SDL3/SDL_endian.h>

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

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

static inline void *MemView_memchr(const MemView *mv, int ch)
{
	return mv->data ? memchr(mv->data, ch, mv->size) : NULL;
}

static int cmp_drs_item(const void *a, const void *b)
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

		hdr->nlist   = SDL_Swap32LE(from->nlist);
		hdr->listend = SDL_Swap32LE(from->listend);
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
			dst->type   = SDL_Swap32LE(from->type);
			dst->offset = SDL_Swap32LE(from->offset);
			dst->size   = SDL_Swap32LE(from->size);
		}

		d->lst = lst;

		// second pass: read items from each list
		// we do second pass as it's more memory pattern friendly
		for (unsigned i = 0; i < nlist; ++i) {
			lst = &d->lst[i];

			struct drs_item *items = MemView_offset(mv, lst->offset, lst->size * sizeof * items);
			if (!items)
				continue;

			struct drs_item *from = items;
			if (!drs_item_list_grow(&d->items, lst->size))
				goto fail;

			for (unsigned j = 0; j < lst->size; ++j, ++from) {
				struct drs_item item;

				item.id     = SDL_Swap32LE(from->id);
				item.offset = SDL_Swap32LE(from->offset);
				item.size   = SDL_Swap32LE(from->size);

				d->items.data[d->items.count++] = item;
			}
		}

		qsort(d->items.data, d->items.count, sizeof(struct drs_item), cmp_drs_item);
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

extern void LegacyBackground_free(LegacyBackground *bkg);

void LegacyRes_free(LegacyRes *res)
{
	switch (res->type) {
	case kRT_palette:
		SDL_DestroyPalette(res->data.pal);
		break;
	case kRT_background:
		LegacyBackground_free(res->data.background);
		break;
	case kRT_slp:
		SDL_DestroySurface(res->data.slp);
		break;
	}
	LegacyRes_invalidate(res);
}

SDL_Palette *LegacyRes_release_palette(LegacyRes *res)
{
	if (res->type != kRT_palette)
		return NULL;

	SDL_Palette *pal = res->data.pal;
	LegacyRes_invalidate(res);

	return pal;
}

SDL_Surface *LegacyRes_release_slp(LegacyRes *res, SDL_Palette *pal)
{
	if (res->type != kRT_slp)
		return NULL;

	SDL_Surface *surf = res->data.slp;

	if (!SDL_SetSurfacePalette(surf, pal) || !SDL_SetSurfaceColorKey(surf, true, 0))
		return NULL;

	LegacyRes_invalidate(res);
	return surf;
}

SDL_Surface *LegacyRes_release_background(LegacyRes *res, SDL_Color bevel[kBC_max_bevel])
{
	if (res->type != kRT_background)
		return NULL;

	// TODO allow api to specify idx
	LegacyBackground *bkg = res->data.background;
	if (!bkg) {
		LegacyRes_invalidate(res);
		return NULL;
	}

	SDL_Surface *surf = bkg->surf[0];
	bkg->surf[0] = NULL;

	if (bevel)
		memcpy(bevel, bkg->bevel, sizeof bkg->bevel);

	LegacyRes_free(res);
	return surf;
}

static const char JASC_PAL[] = {
	"JASC-PAL\r\n"
	"0100\r\n"
	"256\r\n"
};

// FIXME also uses memview dup for palette parsing
static bool load_pal(LegacyRes *res)
{
	SDL_Palette *pal = NULL;

	unsigned lines = 256;
	MemView mv_pal = MemView_dup_cstr(&res->mv);
	MemView sv = MemView_right(&mv_pal, strlen(JASC_PAL));
	if (!sv.size || !(pal = SDL_CreatePalette(lines)))
		goto fail;

	for (unsigned i = 0; i < lines; ++i) {
		unsigned rgb[3];
		const char *nl;

		if (!sv.size || !(nl = MemView_memchr(&sv, '\n')) || sscanf((const char*)sv.data, "%u %u %u", &rgb[0], &rgb[1], &rgb[2]) != 3)
			goto fail; // unexpected EOF or invalid data

		SDL_Color *col = &pal->colors[i];
		col->r = rgb[0];
		col->g = rgb[1];
		col->b = rgb[2];
		col->a = SDL_ALPHA_OPAQUE;

		sv = MemView_ptr(&sv, nl + 1);
	}

	res->data.pal = pal;
	MemView_free(&mv_pal);
	return true;

fail:
	if (pal) SDL_DestroyPalette(pal);
	MemView_free(&mv_pal);
	LegacyRes_invalidate(res);

	return false;
}

extern bool load_bkg(const DRS *drs, LegacyRes *res);
extern bool load_slp(LegacyRes *res, unsigned index);

static bool find_resource(const DRS *drs, LegacyRes *res, unsigned type, unsigned id)
{
	struct drs_item needle = { .id = id }, *item;
	*res = (LegacyRes)LEGACY_RES_INIT;
	if (!drs)
		return false;

	item = binary_search(&needle, drs->items.data, drs->items.count, sizeof(struct drs_item), cmp_drs_item);
	if (!item)
		return false;

	res->type = type;
	res->id = id;
	res->mv = MemView_sv(&drs->mv, item->offset, item->size);

	return res->mv.size != 0;
}

bool DRS_load_slp_frame(const DRS *drs, LegacyRes *res, unsigned id, unsigned index)
{
	return find_resource(drs, res, kRT_slp, id) && load_slp(res, index);
}

bool DRS_load(const DRS *drs, LegacyRes *res, unsigned type, unsigned id)
{
	if (!find_resource(drs, res, type, id))
		return false;

	switch (type) {
	case kRT_background: return load_bkg(drs, res);
	case kRT_palette: return load_pal(res);
	case kRT_slp: return load_slp(res, 0);
	case kRT_wav: return true;
	default: return false;
	}
}
