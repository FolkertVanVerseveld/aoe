#include "../legacy.h"

#include <stdio.h>
#include <stdlib.h>

/** Always try to copy with left and right padding, returns empty mv on failure. */
static MemView MemView_dup(const MemView *mv, size_t left, size_t right)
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
static MemView MemView_dup_cstr(const MemView *mv)
{
	MemView dup = MemView_dup(mv, 0, 1);
	if (!dup.size)
		return dup;

	char *ptr = dup.data;
	ptr[dup.size - 1] = '\0';

	return dup;
}

static void LegacyBackground_init(LegacyBackground *bkg)
{
	bkg->kv_data = (MemView){ NULL, 0 };

	for (unsigned i = 0; i < 3; ++i) {
		bkg->mv[i] = (MemView){ NULL, 0 }; // not strictly necessary, just in case
		bkg->surf[i] = NULL;
		bkg->tex[i] = NULL;
	}
}

// TODO check memleaks
bool load_bkg(const DRS *drs, LegacyRes *res)
{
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

	LegacyBackground *bkg;
	if (!(bkg = malloc(sizeof *bkg))) {
		LegacyRes_invalidate(res);
		return false;
	}

	LegacyBackground_init(bkg);
	res->data.background = bkg;

	MemView mv_bkg = MemView_dup_cstr(&res->mv);
	if (!mv_bkg.size) {
		LegacyRes_invalidate(res);
		return false;
	}

	const char *bkg_data = mv_bkg.data;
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

	if (good) {
		bkg->kv_data = mv_bkg;

		good &= DRS_load(drs, &image, kRT_slp, id[0]);
		if (good) {
			bkg->mv[0] = image.mv;
			bkg->surf[0] = LegacyRes_release_slp(&image, palette.data.pal);
			bkg->tex[0] = NULL;
		}

		res->data.background = bkg;
	}

	// TODO apply ui_border

	LegacyRes_free(&image);
	LegacyRes_free(&palette);

	if (!good)
		LegacyRes_invalidate(res);

	return good;
}