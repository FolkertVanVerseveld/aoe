#include "../ui.h"
#include "../gfx.h"
#include "../font_cache.h"

extern FontCache fonts;

void Draw_UI_Button(const UI_Button *button, SDL_Color col[kBC_max_bevel], bool inverted)
{
	SDL_FRect bnds = {
		button->border.x, button->border.y,
		button->border.w, button->border.h,
	};

	if (FillBorder(bnds, (SDL_Color){0, 0, 0, 127}, col, inverted))
		Draw_UI_Text(&button->text);
}

void Draw_UI_Text(const UI_Text *txt)
{
	SDL_Renderer *gfx = sdl_ctx.gfx;

	FontCache_draw(&fonts, gfx, txt->msgId, txt->x, txt->y);
}

void Draw_UI_Group(const UI_Group *group, SDL_Color col[kBC_max_bevel])
{
	for (unsigned i = 0, n = group->count; i < n; ++i) {
		const UI_Button *btn = group->btns[i];
		Draw_UI_Button(btn, col, i == group->active);
	}
}