#ifndef AOE_UI_H
#define AOE_UI_H 1

#include <SDL3/SDL_render.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_events.h>

#include "gfx.h"

#define SDL_MYCTX_INIT {NULL, NULL, 0, 0, 0, 0}

#define MIN_CONTENT_SCALE     0.2f
#define DEFAULT_CONTENT_SCALE 1.0f

typedef struct sdl_my_context {
	SDL_Window *win;
	SDL_Renderer *gfx;
	unsigned flags;
	int vsync;
	int rw, rh; // render width, height
	unsigned rmode; // logical presentation
	float scale;
} SDL_MyContext;

enum MenuState {
	kMenu_setup_init,
	kMenu_setup_start,
	kMenu_main_menu,
};

#define MO_QUIT_ON_ESCAPE    0x01 // stop running on ESC
#define MO_TOGGLE_FULLSCREEN 0x02 // allow fullscreen mode

typedef struct menu_info {
	int width, height;
	unsigned options;
	int (*event_process)(SDL_Event);
} MenuInfo;

typedef struct ui_border {
	SDL_Color col[kBC_max_bevel];
	SDL_Rect bnds;
} UI_Border;

extern UI_Border fullscreen_border;
extern SDL_MyContext sdl_ctx;

extern enum MenuState menu_state;

#endif