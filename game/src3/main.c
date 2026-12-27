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
#include "gfx.h"

#define SETUP_WIDTH  270
#define SETUP_HEIGHT 120

#define SETUP_MENU_WIDTH  640
#define SETUP_MENU_HEIGHT 480

#define GAME_MIN_MENU_WIDTH  640
#define GAME_MIN_MENU_HEIGHT 480

enum MenuState menu_state;

static int main_menu_event_process(SDL_Event*);
static int game_menu_event_process(SDL_Event*);

static void display_main_menu(SDL_Renderer *gfx);
static void display_game(SDL_Renderer *gfx);

#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))

UI_Button ui_button = {
	.border = { .x = 170, .y = 178, .w = 470 - 170, .h = 218 - 178 },
	.text = { .x = 170, .y = 178, .fntId = kFT_ui_medium, .msgId = kMsg_singleplayer },
};

UI_Button ui_button2 = {
	.border = { .x = 170, .y = 378, .w = 470 - 170, .h = 418 - 378 },
	.text = { .x = 170, .y = 378, .fntId = kFT_ui_medium, .msgId = kMsg_quit },
};

UI_Button *ui_btns[] = {
	&ui_button,
	&ui_button2,
};

UI_Group ui_group = {
	.btns = ui_btns,
	.count = ARRAY_SIZE(ui_btns),
	.active = ARRAY_SIZE(ui_btns),
	.selected = ARRAY_SIZE(ui_btns),
};

MenuInfo menu_infos[] = {
	{SETUP_WIDTH, SETUP_HEIGHT},
	{SETUP_MENU_WIDTH, SETUP_MENU_HEIGHT, 0, NULL},
	{
		GAME_MIN_MENU_WIDTH, GAME_MIN_MENU_HEIGHT,
		MO_QUIT_ON_ESCAPE | MO_TOGGLE_FULLSCREEN,
		main_menu_event_process,
		display_main_menu
	},
	{
		GAME_MIN_MENU_WIDTH, GAME_MIN_MENU_HEIGHT,
		MO_TOGGLE_FULLSCREEN,
		game_menu_event_process,
		display_game,
	},
};

SDL_MyContext sdl_ctx = SDL_MYCTX_INIT;
FontCache fonts;
unsigned old_menu_state = 0;

ResourceBackground *bkg = NULL;
// TODO move this into image cache
SDL_Texture *tex_background = NULL;

static void display_game(SDL_Renderer *gfx)
{
	SDL_SetRenderDrawColor(gfx, 0, 0, 0, SDL_ALPHA_OPAQUE);
	SDL_RenderClear(gfx);

	for (unsigned i = 0; i < kHud_count; ++i) {
		const ResourceImage *img = Hud_get(gfx, i);
		if (!img)
			continue;

		SDL_FRect dst = { img->offx, img->offy, img->surf->w, img->surf->h };
		if (i == kHud_bottom)
			dst.y += menu_infos[kMenu_game].height;
		SDL_RenderTexture(gfx, img->tex, NULL, &dst);
	}
}

static void display_main_menu(SDL_Renderer *gfx)
{
	SDL_FRect dst = { 0 };
	SDL_GetTextureSize(tex_background, &dst.w, &dst.h);
	SDL_RenderTexture(gfx, tex_background, NULL, &dst);

	DrawBorder(dst, bkg->bevel, false);

#if 0
	const MenuInfo *mi = &menu_infos[menu_state];
	float x = (mi->width - fonts.messages[kMsg_title].w) * 0.5f;
	float y = 38.0f / 768.0f * mi->height;
	FontCache_draw(&fonts, gfx, kMsg_title, x, y);
#endif

	UI_Group_reshape(&ui_group, 0, 0);
	Draw_UI_Group(&ui_group, bkg->bevel);
}

static void display(SDL_Renderer *gfx)
{
	if (old_menu_state != menu_state) {
		printf("menu changed: %u -> %u\n", old_menu_state, menu_state);
		old_menu_state = menu_state;

		if ((bkg = Background_get(gfx, menu_state)) != NULL)
			tex_background = bkg->tex;
	}

	const MenuInfo *mi = &menu_infos[menu_state];
	if (mi->display) {
		mi->display(gfx);
	} else {
		SDL_SetRenderDrawColor(gfx, 128, 128, 128, SDL_ALPHA_OPAQUE);
		SDL_RenderClear(gfx);
		FontCache_draw(&fonts, gfx, kMsg_setup, 68, 40);
	}
	SDL_RenderPresent(gfx);
}

static void toggle_fullscreen(SDL_MyContext *ctx)
{
	SDL_Window *win = ctx->win;
	Uint64 v = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN;
	SDL_SetWindowFullscreen(win, v == 0);
	display(ctx->gfx);
}

static Uint32 user_event_base;

bool push_error(const char *title, const char *msg)
{
	SDL_Event event = { 0 };
	event.user.type = user_event_base + kUE_error;
	event.user.data1 = title;
	event.user.data2 = msg;
	return SDL_PushEvent(&event);
}

bool push_goto_menu(enum MenuState menu)
{
	SDL_Event event = { 0 };
	event.user.type = user_event_base + kUE_goto_menu;
	event.user.code = menu;
	return SDL_PushEvent(&event);
}

/** Localised errors grouped by key pair values. If value is NULL, identical to key. */
static const char *lc_tbl[] = {
	"???", NULL, // Congratulations, you found missingno!
	//"MSAoE.exe not found", NULL,
	"Starting setup", "Setup is initializing. This may take a few minutes",
	"Age of Empires", NULL,
	"Quit", "Exit",
	"Single Player", NULL,
};

static inline bool streq(const char *s1, const char *s2)
{
	return strcmp(s1, s2) == 0;
}

/** Try to localise string. Returns key if nothing found. */
const char *lc_str(const char *key)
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

const char *lc_id(enum MessageId id) {
	unsigned argc = ARRAY_SIZE(lc_tbl), idx = (unsigned)id * 2;

	if (idx >= argc)
		idx = 0;

	const char *val = lc_tbl[idx + 1];
	return val ? val : lc_tbl[idx];
}

static enum MessageId selected_message(UI_Group *g)
{
	if (!g || g->selected >= g->count)
		return kMsg_missingno;

	return g->btns[g->selected]->text.msgId;
}

static int game_menu_event_process(SDL_Event *event)
{
	// TODO stub
	switch (event->type) {
	default:
		break;
	}

	return 1;
}

static int main_menu_event_process(SDL_Event *event)
{
	switch (event->type) {
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
		if (event->button.button != SDL_BUTTON_LEFT)
			return 1;

		SDL_ConvertEventToRenderCoordinates(sdl_ctx.gfx, event);
		unsigned active = ui_group.active;
		bool hit = UI_Group_process_event(&ui_group, event);
		if (active != ui_group.active)
			display(sdl_ctx.gfx);
		if (!hit || event->type == SDL_EVENT_MOUSE_BUTTON_DOWN)
			return 1;

		Assets_play_ui_click();
		switch (selected_message(&ui_group)) {
		case kMsg_singleplayer:
			if (!Assets_load(kMenu_game))
				push_error("Game menu", "Could not load the game HUD.");
			else
				push_goto_menu(kMenu_game);
			break;
		case kMsg_quit:
			return 0;
		}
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

static void handle_custom_event(SDL_MyContext *ctx, const SDL_UserEvent *event)
{
	switch (event->type - user_event_base) {
	case kUE_error:
		{
			const char *title = event->data1, *msg = event->data2;
			show_error(title, msg);
		}
		break;
	case kUE_goto_menu:
		if ((unsigned)event->code >= ARRAY_SIZE(menu_infos))
			return;
		menu_state = (enum MenuState)event->code;
		break;
	default:
		return;
	}

	const MenuInfo *mi = &menu_infos[menu_state];

	if (!(mi->options & MO_TOGGLE_FULLSCREEN))
		SDL_SetWindowFullscreen(ctx->win, false);

	ResizeWindow(ctx, mi->width, mi->height);
	display(ctx->gfx);
}

static inline bool SetColor(SDL_Color col)
{
	SDL_Renderer *gfx = sdl_ctx.gfx;
	return SDL_SetRenderDrawColor(gfx, col.r, col.g, col.b, col.a);
}

static bool WaitForUserToChooseFont(void)
{
	SDL_Renderer *gfx = sdl_ctx.gfx;
	SetColor((SDL_Color){ 255, 255, 255, SDL_ALPHA_OPAQUE });
	SDL_RenderClear(gfx);
	SetColor((SDL_Color){0, 0, 0, SDL_ALPHA_OPAQUE });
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

extern void Legacy_load_cb(Legacy *l);

static void *t_legacy_load(void *arg)
{
	printf("%s: stub: arg=%p\n", __func__, arg);
	Legacy *l = arg;

	Legacy_load_cb(l);

	return NULL;
}

extern Legacy *legacy;

static void globals_cleanup(void)
{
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

	if (!SDL_SetRenderDrawBlendMode(gfx, SDL_BLENDMODE_BLEND))
		goto fail_blend;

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

fail_blend:
	SDL_DestroyRenderer(gfx);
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
		if (event.type - user_event_base < kUE_count) {
			handle_custom_event(&sdl_ctx, &event.user);
			continue;
		}
		const MenuInfo *mi = &menu_infos[menu_state];
		if (mi->event_process)
			running = mi->event_process(&event);
	}
}

int main(int argc, char **argv)
{
	os_probe_local_ini();
	unsigned loaded = Legacy_probe_files(legacy, kDrs_pal_default);
	printf("legacy flags: 0x%X\n", loaded);

	if (!SDL_Init(SDL_INIT_VIDEO)) {
		show_error("SDL_Init failed", SDL_GetError());
		globals_cleanup();
		return 1;
	}

	if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
		SDL_Log("UI audio unavailable: %s", SDL_GetError());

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

	SDL_Color white = { 255, 255, 255, SDL_ALPHA_OPAQUE };
	enum FontId title_font = fonts.fonts[kFT_ui_medium] ? kFT_ui_medium : kFT_ui_small;
	if (!FontCache_set(&fonts, sdl_ctx.gfx, kMsg_setup, kFT_ui_small, lc_str("Starting setup"), COL_BLACK, SETUP_WIDTH - 68, NULL))
	{
		show_error("Cannot render text", SDL_GetError());
		goto fail_probe;
	}

	display(sdl_ctx.gfx);

	user_event_base = SDL_RegisterEvents(kUE_count);
	if (!user_event_base) {
		show_error("Cannot register UI events", SDL_GetError());
		goto fail_probe;
	}
	struct async_task *t = async_start(t_legacy_load, legacy);

	run_event_loop();
	async_await(t, NULL);
	ret = 0;

fail_probe:
	FontCache_free(&fonts);
	TTF_Quit();
fail:
	Assets_free();
	SDL_DestroyMyContext(&sdl_ctx);
fail_ctx:
	SDL_Quit();
	globals_cleanup();

	return ret;
}
