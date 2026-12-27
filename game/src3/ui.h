#ifndef AOE_UI_H
#define AOE_UI_H 1

// NOTE UI draw routines reside in gfx.h to ease headless builds

#include <SDL3/SDL_render.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_events.h>

#include <stdbool.h>

#include "limits.h"
#include "font_cache.h"

#define SDL_MYCTX_INIT {NULL, NULL, 0, 0, 0, 0}

#define MIN_CONTENT_SCALE      0.2f
#define DEFAULT_CONTENT_SCALE  1.0f

typedef struct sdl_my_context {
	SDL_Window *win;
	SDL_Renderer *gfx;
	unsigned flags;
	int vsync;
	int rw, rh; // render width, height
	unsigned rmode; // logical presentation
	float scale;
} SDL_MyContext;

enum UserEventType {
	kUE_error,
	kUE_goto_menu,
	kUE_count,
};

enum MenuState {
	kMenu_setup_init,
	kMenu_setup_start,
	kMenu_main_menu,
	kMenu_game,
};

#define MO_QUIT_ON_ESCAPE    0x01 // stop running on ESC
#define MO_TOGGLE_FULLSCREEN 0x02 // allow fullscreen mode

static inline bool menu_is_game(unsigned s)
{
	return s >= (unsigned)kMenu_game;
}

typedef struct menu_info {
	int width, height;
	unsigned options;
	int (*event_process)(SDL_Event*);
	void (*display)(SDL_Renderer*);
} MenuInfo;

typedef struct ui_text {
	float x, y;
	enum FontId fntId;
	enum MessageId msgId;
} UI_Text;

typedef struct ui_button {
	SDL_Rect border;
	UI_Text text;
} UI_Button;

typedef struct ui_group {
	UI_Button **btns; // TODO allow generic ui_object type
	unsigned count;
	// state. invalid if >= count
	unsigned active;   // pressed button
	unsigned selected; // completed click
} UI_Group;

// TODO use
enum ui_object_type {
	kOT_unknown,
	kOT_text,
	kOT_button, // TODO implement
};

// TODO use
typedef struct ui_object {
	unsigned type;
	union ui_data {
		UI_Text txt;
		UI_Button btn;
		UI_Group group;
	} data;
} UI_Object;

extern SDL_MyContext sdl_ctx;

extern enum MenuState menu_state;
bool push_goto_menu(enum MenuState menu);

void UI_Button_reshape(UI_Button *btn, int padding, int halign, int valign);
void UI_Group_reshape(UI_Group *group, int halign, int valign);
bool UI_Group_process_event(UI_Group *group, SDL_Event *ev);

#endif
