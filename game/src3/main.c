#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "font_cache.h"

#include <stdio.h>
#include <string.h>
#include "assets.h"
#include "os.h"
#include "async.h"
#include "ui.h"
#include "legacy.h"

#define SETUP_WIDTH  270
#define SETUP_HEIGHT 120

#define SETUP_MENU_WIDTH  640
#define SETUP_MENU_HEIGHT 480

#define GAME_MIN_MENU_WIDTH  640
#define GAME_MIN_MENU_HEIGHT 480

enum MenuState menu_state;

static int setup_menu_event_process(SDL_Event);

MenuInfo menu_infos[] = {
	{SETUP_WIDTH, SETUP_HEIGHT},
	{SETUP_MENU_WIDTH, SETUP_MENU_HEIGHT, 0, setup_menu_event_process},
	{
		GAME_MIN_MENU_WIDTH, GAME_MIN_MENU_HEIGHT,
		MO_QUIT_ON_ESCAPE | MO_TOGGLE_FULLSCREEN,
		setup_menu_event_process
	},
};

SDL_MyContext sdl_ctx = SDL_MYCTX_INIT;
static FontCache fonts;
unsigned old_menu_state = 0;

ResourceBackground *bkg = NULL;
// TODO move this into image cache
SDL_Texture *tex_background = NULL;

static void display(SDL_Renderer *gfx)
{
	if (old_menu_state != menu_state) {
		printf("menu changed: %u -> %u\n", old_menu_state, menu_state);
		old_menu_state = menu_state;

		if ((bkg = Background_get(gfx, menu_state)) != NULL)
			tex_background = bkg->tex;
	}

	// TODO dispatch rendering using menu info
	if (menu_state == kMenu_main_menu) {
		SDL_FRect dst = { 0 };
		SDL_GetTextureSize(tex_background, &dst.w, &dst.h);
		SDL_RenderTexture(gfx, tex_background, NULL, &dst);

		DrawBorder(dst, bkg->bevel);

		SDL_RenderPresent(gfx);
		return;
	}

	SDL_SetRenderDrawColor(gfx, 128, 128, 128, SDL_ALPHA_OPAQUE);
	SDL_RenderClear(gfx);

	FontCache_draw(&fonts, gfx, kMsg_setup, 68, 40);
	SDL_RenderPresent(gfx);
}

static void toggle_fullscreen(SDL_MyContext *ctx)
{
	SDL_Window *win = ctx->win;
	Uint64 v = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN;
	SDL_SetWindowFullscreen(win, v == 0);
	display(ctx->gfx);
}

Uint32 custom_event;

#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))

/** Localised errors grouped by key pair values. If value is NULL, identical to key. */
static const char *lc_tbl[] = {
	"MSAoE.exe not found", NULL,
	"Starting setup", "Setup is initializing. This may take a few minutes",
};

static inline bool streq(const char *s1, const char *s2)
{
	return strcmp(s1, s2) == 0;
}

/** Try to localise string. Returns key if nothing found. */
static const char *lc_str(const char *key)
{
	unsigned argc = ARRAY_SIZE(lc_tbl);
	const char **argv = lc_tbl;

	for (unsigned i = 0; i < argc; i += 2) {
		if (key == argv[i] || streq(key, argv[i])) {
			const char *val = argv[i + 1];
			return val ? val : key;
		}
	}

	return key;
}

static int setup_menu_event_process(SDL_Event event)
{
	switch (event.type) {
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
		if (SDL_ConvertEventToRenderCoordinates(sdl_ctx.gfx, &event))
			printf("mb down (%.2f, %.2f): idx %u\n", event.button.x, event.button.y, event.button.button);
		break;
	}
	return 1;
}

static bool ResizeWindow(SDL_MyContext *ctx, int w, int h)
{
	int x, y, wp, hp;
	SDL_Window *win = ctx->win;

	if (!win || !SDL_GetWindowSize(win, &wp, &hp))
		return false;

	if (!SDL_GetWindowPosition(win, &x, &y))
		x = y = 0;

	float scale = ctx->scale;
	SDL_DisplayID id = SDL_GetDisplayForWindow(win);
	if (id || (id = SDL_GetPrimaryDisplay()) != 0) {
		float s = SDL_GetDisplayContentScale(id);
		if (s >= MIN_CONTENT_SCALE)
			scale = s;
	}

	int rw = w, rh = h;
	w = (int)(scale * w);
	h = (int)(scale * h);

	int dw = w - wp, dh = h - hp;

	SDL_SetWindowSize(win, w, h);
	SDL_SetWindowPosition(win, x - dw / 2, y - dh / 2);
	SDL_SetRenderLogicalPresentation(ctx->gfx, rw, rh, ctx->rmode);

	ctx->scale = scale;
	return true;
}

static int event_process_high_prio(SDL_MyContext *ctx, SDL_Event event, int *running)
{
	const MenuInfo *mi = &menu_infos[menu_state];

	switch (event.type) {
	case SDL_EVENT_QUIT:
		*running = 0;
		return 1;
	case SDL_EVENT_KEY_UP:
		switch (event.key.scancode) {
		case SDL_SCANCODE_F11:
			if (mi->options & MO_TOGGLE_FULLSCREEN)
				toggle_fullscreen(ctx);

			return 1;
		case SDL_SCANCODE_ESCAPE:
			if (mi->options & MO_QUIT_ON_ESCAPE) {
				SDL_Event ev = { 0 };
				ev.type = SDL_EVENT_QUIT;
				return SDL_PushEvent(&ev);
			}
			return 1;
		}
		break;
	}

	return 0; // not processed
}

static void handle_custom_event(SDL_MyContext *ctx, Sint32 code)
{
	printf("custom event: user code: %d\n", code);
	if (code != 0)
		return;

	// TODO find next menu state
	menu_state = kMenu_main_menu;
	const MenuInfo *mi = &menu_infos[menu_state];

	if (!(mi->options & MO_TOGGLE_FULLSCREEN))
		SDL_SetWindowFullscreen(ctx->win, 0);

	ResizeWindow(ctx, mi->width, mi->height);
	display(ctx->gfx);
}

static bool WaitForUserToChooseFont(void)
{
	SDL_Renderer *gfx = sdl_ctx.gfx;
	SDL_SetRenderDrawColor(gfx, 255, 255, 255, SDL_ALPHA_OPAQUE);
	SDL_RenderClear(gfx);
	SDL_SetRenderDrawColor(gfx, 0, 0, 0, SDL_ALPHA_OPAQUE);
	SDL_RenderDebugText(gfx, 16, 16, "No user fonts found.");
	SDL_RenderDebugText(gfx, 16, 28, "Click anywhere to choose one.");
	SDL_RenderPresent(gfx);

	SDL_Event event;
	while (SDL_WaitEvent(&event)) {
		if (event.type == SDL_EVENT_QUIT)
			break;
		if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && os_choose_font(&fonts))
			return true;
	}
	return false;
}

static void parse_debug_argv(int argc, char **argv)
{
	if (!argv)
		return;

	for (int i = 1; i < argc; ++i) {
		if (streq("--drivers", argv[i])) {
			unsigned count = SDL_GetNumRenderDrivers();
			for (unsigned i = 0; i < count; ++i) {
				printf("driver %u: %s\n", i, SDL_GetRenderDriver(i));
			}
		}
	}
}

extern void Legacy_load_cb(Legacy *l, Uint32 custom_event);

static void *t_legacy_load(void *arg)
{
	printf("%s: stub: arg=%p\n", __func__, arg);
	Legacy *l = arg;

	Legacy_load_cb(l, custom_event);

	return NULL;
}

extern Legacy *legacy;

static void globals_cleanup(void)
{
	Assets_free();
	Legacy_free(legacy);
}

static bool SDL_MyCreateWindow(SDL_MyContext *ctx, const char *title, int w, int h, SDL_WindowFlags flags, int rw, int rh, SDL_RendererLogicalPresentation rmode, int vsync)
{
	SDL_DisplayID id = SDL_GetPrimaryDisplay();
	float scale = DEFAULT_CONTENT_SCALE;

	if (id) {
		float s = SDL_GetDisplayContentScale(id);
		if (s >= MIN_CONTENT_SCALE)
			scale = s;
	}

	w = (int)(scale * w);
	h = (int)(scale * h);

	SDL_Window *win = SDL_CreateWindow(title, w, h, flags);
	if (!win)
		goto fail_win;

	SDL_Renderer *gfx = SDL_CreateRenderer(win, "software");
	if (!gfx)
		goto fail_gfx;

	if (!SDL_SetRenderVSync(gfx, vsync))
		fprintf(stderr, "Cannot change vsync: %s\n", SDL_GetError());

	SDL_SetRenderLogicalPresentation(gfx, rw, rh, rmode);

	ctx->win = win;
	ctx->gfx = gfx;
	ctx->flags = flags;
	ctx->rw = rw;
	ctx->rh = rh;
	ctx->rmode = rmode;
	ctx->vsync = vsync;
	ctx->scale = scale;

	return true;

fail_gfx:
	SDL_DestroyWindow(win);
fail_win:
	return false;
}

static void SDL_DestroyMyContext(SDL_MyContext *ctx)
{
	SDL_DestroyRenderer(ctx->gfx);
	SDL_DestroyWindow(ctx->win);
}

static void run_event_loop(void)
{
	int running = 1;
	SDL_Event event;
	while (running && SDL_WaitEvent(&event)) {
		if (event_process_high_prio(&sdl_ctx, event, &running))
			continue;
		if (event.type == custom_event) {
			handle_custom_event(&sdl_ctx, event.user.code);
			continue;
		}
		const MenuInfo *mi = &menu_infos[menu_state];
		if (mi->event_process)
			running = mi->event_process(event);
	}
}

int main(int argc, char **argv)
{
	os_probe_local_ini();
	unsigned loaded = Legacy_probe_files(legacy);
	printf("legacy flags: 0x%X\n", loaded);

	if (!SDL_Init(SDL_INIT_VIDEO)) {
		show_error("SDL_Init failed", SDL_GetError());
		globals_cleanup();
		return 1;
	}

	int ret = 1;
	parse_debug_argv(argc, argv);

	if (!SDL_MyCreateWindow(&sdl_ctx, "Open Age of Empires Remake SDL3", SETUP_WIDTH, SETUP_HEIGHT, 0, SETUP_WIDTH, SETUP_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX, 1)) {
		show_error("SDL_MyCreateWindow failed", SDL_GetError());
		goto fail_ctx;
	}

	if (!TTF_Init()) {
		show_error("TTF_Init failed", SDL_GetError());
		goto fail;
	}

	if (!probe_fonts(&fonts) && !WaitForUserToChooseFont())
		goto fail_probe;

	SDL_Color black = { 0, 0, 0, SDL_ALPHA_OPAQUE };
	if (!FontCache_set(&fonts, sdl_ctx.gfx, kMsg_setup, kFT_ui_small, lc_str("Starting setup"), black, SETUP_WIDTH - 68))
	{
		show_error("Cannot render text", SDL_GetError());
		goto fail_probe;
	}

	display(sdl_ctx.gfx);

	custom_event = SDL_RegisterEvents(1);
	struct async_task *t = async_start(t_legacy_load, legacy);

	run_event_loop();
	async_await(t, NULL);
	ret = 0;

fail_probe:
	FontCache_free(&fonts);
	TTF_Quit();
fail:
	SDL_DestroyMyContext(&sdl_ctx);
fail_ctx:
	SDL_Quit();
	globals_cleanup();

	return ret;
}
