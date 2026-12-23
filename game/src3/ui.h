#ifndef AOE_UI_H
#define AOE_UI_H 1

#include <SDL3/SDL_render.h>
#include <SDL3/SDL_video.h>

#include <stdbool.h>

#include "limits.h"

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

typedef struct ui_border {
	SDL_Color col[kBC_max_bevel];
	SDL_Rect bnds;
} UI_Border;

extern UI_Border fullscreen_border;
extern SDL_MyContext sdl_ctx;

extern enum MenuState menu_state;

// NOTE the gfx routines return whether they've been drawn.

bool DrawBorder(SDL_FRect bnds, SDL_Color col[kBC_max_bevel]);

#endif