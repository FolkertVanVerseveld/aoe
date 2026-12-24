#ifndef AOE_GFX_H
#define AOE_GFX_H 1

#include <stdbool.h>

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_pixels.h>

#include "limits.h"

// NOTE the gfx routines return whether they've been drawn.

bool FillRect(SDL_FRect bnds, SDL_Color col);
bool DrawBorder(SDL_FRect bnds, SDL_Color col[kBC_max_bevel]);
bool FillBorder(SDL_FRect bnds, SDL_Color bg, SDL_Color col[kBC_max_bevel]);

struct ui_button;
struct ui_text;

void Draw_UI_Button(const struct ui_button*, SDL_Color col[kBC_max_bevel]);
void Draw_UI_Text(const struct ui_text*);

#endif