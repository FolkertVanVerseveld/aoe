#include "../legacy.h"
#include "../../src/engine/endian.h"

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

			struct drs_item *items = MemView_offset(mv, lst->offset, lst->size * sizeof * items);
			if (!items)
				continue;

			struct drs_item *from = items;
			if (!drs_item_list_grow(&d->items, lst->size))
				goto fail;

			for (unsigned j = 0; j < lst->size; ++j, ++from) {
				struct drs_item item;

				item.id     = le32toh(from->id);
				item.offset = le32toh(from->offset);
				item.size   = le32toh(from->size);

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

void LegacyRes_free(LegacyRes *res)
{
	switch (res->type) {
	case kRT_palette:
		SDL_DestroyPalette(res->data.pal);
		break;
	case kRT_background:
		// TODO stub
		SDL_DestroySurface(res->data.bkg);
		break;
	case kRT_slp:
		SDL_DestroySurface(res->data.slp);
		break;
	}
}

static inline void LegacyRes_invalidate(LegacyRes *res)
{
	LegacyRes_init(res);
}

SDL_Surface *LegacyRes_release_slp(LegacyRes *res)
{
	if (res->type != kRT_slp)
		return NULL;

	SDL_Surface *surf = res->data.slp;
	LegacyRes_invalidate(res);

	return surf;
}

SDL_Surface *LegacyRes_release_background(LegacyRes *res)
{
	if (res->type != kRT_background)
		return NULL;

	SDL_Surface *surf = res->data.bkg;
	LegacyRes_invalidate(res);

	return surf;
}

/** Yes C11 provides bsearch, no I don't want to depend on that implementation... */
const void *binary_search(const void *key, const void *base, size_t count, size_t element_size, int (*cmp)(const void *, const void *))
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

static const char JASC_PAL[] = {
	"JASC-PAL\r\n"
	"0100\r\n"
	"256\r\n"
};

static bool load_pal(LegacyRes *res)
{
	bool loaded = false;
	SDL_Palette *pal;

	unsigned lines = 256;
	MemView sv = MemView_right(&res->mv, strlen(JASC_PAL));
	if (!sv.size || !(pal = SDL_CreatePalette(lines)))
		goto fail;

	for (unsigned i = 0; i < lines; ++i) {
		unsigned rgb[3];
		const char *nl;

		if (!sv.size || !(nl = MemView_memchr(&sv, '\n')) || sscanf((const char *)sv.data, "%u %u %u", &rgb[0], &rgb[1], &rgb[2]) != 3)
			goto fail; // unexpected EOF or invalid data

		SDL_Color *col = &pal->colors[i];
		col->r = rgb[0];
		col->g = rgb[1];
		col->b = rgb[2];
		col->a = SDL_ALPHA_OPAQUE;

		sv = MemView_ptr(&sv, nl + 1);
	}

	res->data.pal = pal;
	loaded = true;
fail:
	if (!loaded) {
		if (pal) SDL_DestroyPalette(pal);
		LegacyRes_invalidate(res);
	}

	return loaded;
}

// refactor to legacy/background.c
static bool load_bkg(const DRS *drs, LegacyRes *res)
{
	const char *bkg_data = res->mv.data;

	char name0[16], name1[16], name2[16];
	int id[3];
	char pal_name[16];
	unsigned pal_id;
	char cur_name[16];
	unsigned cur_id;
	unsigned shade;
	char btn_file[16];
	int btn_id;

	char dlg_name[16];
	unsigned dlg_id;
	unsigned bkg_pos, bkg_col;
	unsigned bevel_col[6], text_col[6], focus_col[6], state_col[6];

	int items = sscanf(bkg_data,
		"background1_files %15s none %d -1\n"
		"background2_files %15s none %d -1\n"
		"background3_files %15s none %d -1\n"
		"palette_file %15s %u\n"
		"cursor_file %15s %u\n"
		"shade_amount percent %u\n"
		"button_file %s %d\n"
		"popup_dialog_sin %15s %u\n"
		"background_position %u\n"
		"background_color %u\n"
		"bevel_colors %u %u %u %u %u %u\n"
		"text_color1 %u %u %u\n"
		"text_color2 %u %u %u\n"
		"focus_color1 %u %u %u\n"
		"focus_color2 %u %u %u\n"
		"state_color1 %u %u %u\n"
		"state_color2 %u %u %u\n",
		name0, &id[0], name1, &id[1], name2, &id[2],
		pal_name, &pal_id, cur_name, &cur_id, &shade,
		btn_file, &btn_id, dlg_name, &dlg_id, &bkg_pos, &bkg_col,
		&bevel_col[0], &bevel_col[1], &bevel_col[2],
		&bevel_col[3], &bevel_col[4], &bevel_col[5],
		&text_col[0], &text_col[1], &text_col[2],
		&text_col[3], &text_col[4], &text_col[5],
		&focus_col[0], &focus_col[1], &focus_col[2],
		&focus_col[3], &focus_col[4], &focus_col[5],
		&state_col[0], &state_col[1], &state_col[2],
		&state_col[3], &state_col[4], &state_col[5]);

	if (items != 6 + 11 + 4 * 6)
		return false;

	if (id[1] < 0) id[1] = id[0];
	if (id[2] < 0) id[2] = id[0];

	LegacyRes palette = LEGACY_RES_INIT, image = LEGACY_RES_INIT;
	bool good = true;

	good &= DRS_load(drs, &palette, kRT_palette, pal_id);

	// TODO load screen data etc.
	good &= DRS_load(drs, &image, kRT_slp, id[0]);
	if (good)
		res->data.bkg = LegacyRes_release_slp(&image);

	LegacyRes_free(&image);
	LegacyRes_free(&palette);

	if (!good)
		LegacyRes_invalidate(res);

	return good;
}

extern bool load_slp(LegacyRes *res);

bool DRS_load(const DRS *drs, LegacyRes *res, unsigned type, unsigned id)
{
	struct drs_item needle = { .id = id }, *item;
	LegacyRes_init(res);

	item = binary_search(&needle, drs->items.data, drs->items.count, sizeof(struct drs_item), qsort_cmp_drs_item);
	if (!item)
		return false;

	res->type = type;
	res->id = id;
	res->mv = MemView_sv(&drs->mv, item->offset, item->size);

	switch (type) {
	case kRT_background: return load_bkg(drs, res);
	case kRT_palette   : return load_pal(res);
	case kRT_slp       : return load_slp(res); // TODO add void* arg for palette
	default: res->type = kRT_unknown; return false; // unknown type
	}

	return true;
}