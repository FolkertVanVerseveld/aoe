#include "assets.h"
#include "legacy.h"
#include "ui.h"
#include "font_cache.h"
#include "locale.h"

#include <stdbool.h>
#include <string.h>
#include <stdarg.h>
#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_timer.h>

DRS *drs_interface;
Resource res_background = { 0 };
static Resource hud[kHud_count];
SDL_Palette *default_palette;

static SDL_AudioStream *click_stream;
static Uint8 *click_samples;
static Uint32 click_size;
static Uint64 click_started;

// TODO refactor ai slop
static void load_ui_click(void)
{
	LegacyRes res = LEGACY_RES_INIT;
	SDL_AudioSpec spec;

	if (click_stream || !SDL_WasInit(SDL_INIT_AUDIO))
		return;

	if (!DRS_load(drs_interface, &res, kRT_wav, kDrs_ui_click)) {
		SDL_Log("Missing UI click sound");
		return;
	}

	SDL_IOStream *wav = SDL_IOFromConstMem(res.mv.data, res.mv.size);
	if (!wav || !SDL_LoadWAV_IO(wav, true, &spec, &click_samples, &click_size)) {
		SDL_Log("Cannot decode UI click: %s", SDL_GetError());
		return;
	}

	click_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
	if (!click_stream || !SDL_ResumeAudioStreamDevice(click_stream)) {
		SDL_Log("Cannot start UI audio: %s", SDL_GetError());
		if (click_stream)
			SDL_DestroyAudioStream(click_stream);
		click_stream = NULL;
		SDL_free(click_samples);
		click_samples = NULL;
	}
}

void Assets_play_ui_click(void)
{
	if (!click_stream)
		return;

	SDL_ClearAudioStream(click_stream);
	if (!SDL_PutAudioStreamData(click_stream, click_samples, click_size) ||
	    !SDL_FlushAudioStream(click_stream))
		SDL_Log("Cannot play UI click: %s", SDL_GetError());
	else
		click_started = SDL_GetTicks();
}

extern bool push_error(const char*, const char*);

void Assets_init(void *data, size_t file_size, unsigned pal_id)
{
	drs_interface = DRS_open(data, file_size);
	if (!drs_interface) {
		push_error("Game assets corrupt", "Cannot load interface assets");
		return;
	}

	LegacyRes res = LEGACY_RES_INIT;
	if (DRS_load(drs_interface, &res, kRT_palette, pal_id))
		default_palette = LegacyRes_release_palette(&res);
	else
		push_error("Game assets corrupt", "Cannot load main color palette");

	LegacyRes_free(&res);
}

static inline void resource_invalidate(Resource *r)
{
	r->type = kAT_unknown;
}

static void resource_free(Resource *r)
{
	switch (r->type) {
	case kAT_background:
		if (r->data.bkg.tex  ) SDL_DestroyTexture(r->data.bkg.tex);
		if (r->data.bkg.image) SDL_DestroySurface(r->data.bkg.image);
		break;
	case kAT_image:
		if (r->data.img.tex ) SDL_DestroyTexture(r->data.img.tex);
		if (r->data.img.surf) SDL_DestroySurface(r->data.img.surf);
		break;
	}

	resource_invalidate(r);
}

void Assets_free(void)
{
	if (click_stream) {
		// Let the initial click sound before Quit closes the audio device.
		Uint64 elapsed = SDL_GetTicks() - click_started;
		if (click_started && elapsed < 150)
			SDL_Delay((Uint32)(150 - elapsed));
		SDL_DestroyAudioStream(click_stream);
	}
	click_stream = NULL;
	SDL_free(click_samples);
	click_samples = NULL;

	if (default_palette)
		SDL_DestroyPalette(default_palette);

	default_palette = NULL;
	resource_free(&res_background);
	for (unsigned i = 0; i < kHud_count; ++i)
		resource_free(&hud[i]);

	if (drs_interface)
		DRS_free(drs_interface);
	drs_interface = NULL;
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

const ResourceImage *Hud_get(SDL_Renderer *r, unsigned section)
{
	if (section >= kHud_count || hud[section].type != kAT_image)
		return NULL;

	ResourceImage *img = &hud[section].data.img;
	if (!img->tex)
		img->tex = SDL_CreateTextureFromSurface(r, img->surf);
	return img->tex ? img : NULL;
}

static void resource_set(Resource *res, unsigned type, ...)
{
	if (type != kAT_background && type != kAT_image)
		return;

	va_list ap;
	va_start(ap, type);
	SDL_Surface *surf = va_arg(ap, SDL_Surface*);
	if (!surf)
		goto done;

	resource_free(res);
	res->type = type;
	if (type == kAT_background) {
		SDL_Color *colors = va_arg(ap, SDL_Color*);
		res->data.bkg = (ResourceBackground){ .image = surf };
		memcpy(res->data.bkg.bevel, colors, sizeof res->data.bkg.bevel);
	} else {
		res->data.img = (ResourceImage){ .surf = surf };
		res->data.img.offx = va_arg(ap, int);
		res->data.img.offy = va_arg(ap, int);
	}
done:
	va_end(ap);
}

static bool load_hud(unsigned id)
{
	LegacyRes res = LEGACY_RES_INIT;
	SDL_Surface *frames[kHud_count] = { NULL };

	for (unsigned i = 0; i < kHud_count; ++i) {
		if (!DRS_load_slp_frame(drs_interface, &res, id, i))
			goto fail;
		frames[i] = LegacyRes_release_slp(&res, default_palette);
		if (!frames[i])
			goto fail;
	}

	// The lower panel is positioned relative to the bottom edge.
	resource_set(&hud[kHud_top], kAT_image, frames[kHud_top], 0, 0);
	resource_set(&hud[kHud_bottom], kAT_image, frames[kHud_bottom], 0, -frames[kHud_bottom]->h);
	return true;

fail:
	LegacyRes_free(&res);
	for (unsigned i = 0; i < kHud_count; ++i)
		if (frames[i])
			SDL_DestroySurface(frames[i]);
	return false;
}

static bool load_background(unsigned id)
{
	SDL_Color bevel[kBC_max_bevel];
	SDL_Surface *surf;
	LegacyRes res = LEGACY_RES_INIT;

	if (!DRS_load(drs_interface, &res, kRT_background, id))
		return false;

	if (!(surf = LegacyRes_release_background(&res, bevel))) {
		LegacyRes_free(&res);
		return false;
	}

	resource_set(&res_background, kAT_background, surf, bevel);

	return true;
}

// TODO cache resources from other loaded menus or provide option to free those assets on low-memory devices
bool Assets_load(unsigned menu)
{
	if (!drs_interface)
		return false;

	if (menu_is_game(menu) && !default_palette) {
		push_error("Game assets corrupt", "Cannot load main color palette");
		return false;
	}

	switch (menu) {
	case kMenu_main_menu:
		if (!load_background(kDrs_bkg_main_menu))
			return false;

		load_ui_click();
		enum FontId title_font = fonts.fonts[kFT_ui_medium] ? kFT_ui_medium : kFT_ui_small;
		SDL_Color white = { 255, 255, 255, SDL_ALPHA_OPAQUE };
		FontCache_set(&fonts, sdl_ctx.gfx, kMsg_quit, title_font, lc_str("Quit"), white, 0, NULL);

		return true;
	case kMenu_game:
		return load_hud(kDrs_ui_hud);
	default:
		return false;
	}
}
