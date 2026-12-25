#include "ui.h"
#include "gfx.h"

#include <SDL3/SDL_render.h>

#define MIN_BORDER_SIZE 4

static inline bool SetColor(SDL_Color col)
{
	SDL_Renderer *gfx = sdl_ctx.gfx;
	return SDL_SetRenderDrawColor(gfx, col.r, col.g, col.b, col.a);
}

bool FillRect(SDL_FRect bnds, SDL_Color col)
{
	SDL_Renderer *gfx = sdl_ctx.gfx;
	return SetColor(col) && SDL_RenderFillRect(gfx, &bnds);
}

bool FillBorder(SDL_FRect bnds, SDL_Color bg, SDL_Color col[kBC_max_bevel], bool inverted)
{
	return FillRect(bnds, bg) && DrawBorder(bnds, col, inverted);
}

bool DrawBorder(SDL_FRect bnds, SDL_Color col[kBC_max_bevel], bool inverted)
{
	SDL_Renderer *gfx = sdl_ctx.gfx;

	if (bnds.w < MIN_BORDER_SIZE || bnds.h < MIN_BORDER_SIZE)
		return false; // occluded

	for (int i = 0, n = 3; i < n; ++i) {
		int idx = inverted ? i + n : i;

		float x0 = bnds.x + i, y0 = bnds.y + i;
		float x1 = bnds.x + bnds.w - 1 - i;
		float y1 = bnds.y + bnds.h - 1 - i;

		SetColor(col[idx]);

		SDL_RenderLine(gfx, x0, y0, x1, y0);
		SDL_RenderLine(gfx, x1, y0, x1, y1);
	}

	for (int i = 0, n = 3; i < n; ++i) {
		int idx = (inverted ? n : 2 * n) - 1 - i;

		float x0 = bnds.x + i, y0 = bnds.y + i;
		float x1 = bnds.x + bnds.w - 1 - i;
		float y1 = bnds.y + bnds.h - 1 - i;

		SetColor(col[idx]);

		SDL_RenderLine(gfx, x0, y0, x0, y1);
		SDL_RenderLine(gfx, x0, y1, x1, y1);
	}

	return true;
}