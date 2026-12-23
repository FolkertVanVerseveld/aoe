#include "ui.h"

#include <SDL3/SDL_render.h>

#define MIN_BORDER_SIZE 4

static inline bool SetColor(SDL_Color col)
{
	SDL_Renderer *gfx = sdl_ctx.gfx;
	return SDL_SetRenderDrawColor(gfx, col.r, col.g, col.b, col.a);
}

bool DrawBorder(SDL_FRect bnds, SDL_Color col[kBC_max_bevel])
{
	SDL_Renderer *gfx = sdl_ctx.gfx;

	if (bnds.w < MIN_BORDER_SIZE || bnds.h < MIN_BORDER_SIZE)
		return false; // occluded

	bool inverted = false;

	for (int i = 0, n = 3; i < n; ++i) {
		int idx = inverted ? i + n : i;

		int x0 = bnds.x + i, y0 = bnds.y + i;
		int x1 = bnds.x + bnds.w - 1 - i;
		int y1 = bnds.y + bnds.h - 1 - i;

		SetColor(col[idx]);

		SDL_RenderLine(gfx, x0, y0, x1, y0);
		SDL_RenderLine(gfx, x1, y0, x1, y1);
	}

	for (int i = 0, n = 3; i < n; ++i) {
		int idx = (inverted ? n : 2 * n) - 1 - i;

		int x0 = bnds.x + i, y0 = bnds.y + i;
		int x1 = bnds.x + bnds.w - 1 - i;
		int y1 = bnds.y + bnds.h - 1 - i;

		SetColor(col[idx]);

		SDL_RenderLine(gfx, x0, y0, x0, y1);
		SDL_RenderLine(gfx, x0, y1, x1, y1);
	}

	return true;
}