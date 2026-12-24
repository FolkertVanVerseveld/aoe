#ifndef AOE_GFX_H
#define AOE_GFX_H 1

#include <stdbool.h>

#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_pixels.h>

#include "limits.h"

// NOTE the gfx routines return whether they've been drawn.

bool DrawBorder(SDL_FRect bnds, SDL_Color col[kBC_max_bevel]);

#endif