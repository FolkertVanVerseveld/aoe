#ifndef AOE_GFX_H
#define AOE_GFX_H 1

#include <stdbool.h>

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_pixels.h>

#include "limits.h"

// NOTE the gfx routines return whether they've been drawn.

static const SDL_Color COL_BLACK = { 0, 0, 0, SDL_ALPHA_OPAQUE };
static const SDL_Color COL_WHITE = { 255, 255, 255, SDL_ALPHA_OPAQUE };

bool FillRect(SDL_FRect bnds, SDL_Color col);
bool DrawBorder(SDL_FRect bnds, SDL_Color col[kBC_max_bevel], bool inverted);
bool FillBorder(SDL_FRect bnds, SDL_Color bg, SDL_Color col[kBC_max_bevel], bool inverted);

struct ui_button;
struct ui_text;
struct ui_group;
// make IDE understand the types explicitly...
typedef struct ui_button UI_Button;
typedef struct ui_text UI_Text;
typedef struct ui_group UI_Group;

void Draw_UI_Button(const UI_Button*, SDL_Color col[kBC_max_bevel], bool inverted);
void Draw_UI_Text(const UI_Text*);
void Draw_UI_Group(const UI_Group*, SDL_Color col[kBC_max_bevel]);

#endif