#ifndef AOE_UI_H
#define AOE_UI_H 1

#include <SDL3/SDL_pixels.h>

enum MenuState {
	kMenu_setup_init,
	kMenu_setup_start,
	kMenu_main_menu,
};

typedef struct ui_border {
	SDL_Color col[4];
	SDL_Rect bnds;
} UI_Border;

extern UI_Border fullscreen_border;

extern enum MenuState menu_state;

#endif