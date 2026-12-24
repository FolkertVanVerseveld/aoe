#include "assets.h"
#include "legacy.h"
#include "ui.h"
#include "font_cache.h"
#include "locale.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdarg.h>

DRS *drs_interface;

Resource res_background = { kAT_unknown, { NULL } };

// TODO load other DRS files as well

void Assets_init(void *data, size_t file_size)
{
	drs_interface = DRS_open(data, file_size);
}

static inline void resource_invalidate(Resource *r)
{
	r->type = kAT_unknown;
}

static void resource_free(Resource *r)
{
	switch (r->type) {
	case kAT_background:
		if (r->data.bkg.image)
			SDL_DestroySurface(r->data.bkg.image);
		break;
	}

	resource_invalidate(r);
}

void Assets_free(void)
{
	resource_free(&res_background);

	if (drs_interface)
		DRS_free(drs_interface);
}

ResourceBackground *Background_get(SDL_Renderer *r, unsigned menu)
{
	if (menu != kMenu_main_menu)
		return NULL; // TODO check other menus

	Resource *res = &res_background;

	if (res->type != kAT_background)
		return NULL; // not loaded or corrupted

	if (!res->data.bkg.tex) {
		SDL_Texture *tex = SDL_CreateTextureFromSurface(r, res->data.bkg.image);
		if (!tex)
			return NULL; // cannot create texture

		res->data.bkg.tex = tex;
	}

	return &res->data.bkg;
}

static void resource_set(Resource *res, unsigned type, ...)
{
	resource_invalidate(res);

	va_list ap;
	va_start(ap, type);

	switch (type) {
		case kAT_background: {
			SDL_Surface *surf = va_arg(ap, SDL_Surface*);
			if (!surf)
				break;

			resource_free(res);

			SDL_Color *colors = va_arg(ap, SDL_Color*);
			memcpy(res->data.bkg.bevel, colors, kBC_max_bevel * sizeof *colors);

			res->data.bkg.image = surf;
			res->data.bkg.tex = NULL;
			res->type = type;
			break;
		}
	}

	va_end(ap);
}

// TODO cache resources from other loaded menus or provide option to free those assets on low-memory devices
bool Assets_load(unsigned menu)
{
	LegacyRes res;
	bool found = true;

	switch (menu) {
	case kMenu_main_menu:
		found &= DRS_load(drs_interface, &res, kRT_background, kDrs_bkg_main_menu);
		if (found) {
			// TODO extract
			SDL_Color bevel[kBC_max_bevel];
			SDL_Surface *surf = LegacyRes_release_background(&res, bevel);
			resource_set(&res_background, kAT_background, surf, bevel);
		}
		found &= DRS_load(drs_interface, &res, kRT_palette, kDrs_pal_default);
		LegacyRes_free(&res);

		printf("resources found: %s\n", found ? "yes" : "no");

		if (found) {
			enum FontId title_font = fonts.fonts[kFT_ui_medium] ? kFT_ui_medium : kFT_ui_small;
			SDL_Color white = { 255, 255, 255, SDL_ALPHA_OPAQUE };
			FontCache_set(&fonts, sdl_ctx.gfx, kMsg_quit, title_font, lc_str("Quit"), white, 0, NULL);
		}
		return found;
	}

	return false;
}