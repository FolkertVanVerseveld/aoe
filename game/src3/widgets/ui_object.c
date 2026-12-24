#include "../ui.h"
#include "../gfx.h"
#include "../font_cache.h"

extern FontCache fonts;

void Draw_UI_Button(const UI_Button *button, SDL_Color col[kBC_max_bevel])
{
	SDL_FRect bnds = {
		button->border.x, button->border.y,
		button->border.w, button->border.h,
	};

	if (FillBorder(bnds, (SDL_Color){0, 0, 0, 127}, col))
		Draw_UI_Text(&button->text);
}

void Draw_UI_Text(const UI_Text *txt)
{
	SDL_Renderer *gfx = sdl_ctx.gfx;

	FontCache_draw(&fonts, gfx, txt->msgId, txt->x, txt->y);
}

void UI_Button_reshape(UI_Button *btn, int padding, int halign, int valign)
{
	UI_Text *txt = &btn->text;
	SDL_Color white = { 255, 255, 255, SDL_ALPHA_OPAQUE };
	SDL_Renderer *gfx = sdl_ctx.gfx;
	SDL_Rect txt_bnds;

	if (!FontCache_set(&fonts, gfx, txt->msgId, txt->fntId, lc_id(txt->msgId), white, 0, &txt_bnds))
		return;

	// text alignment. if 0 then center. otherwise: add to padding

	if (halign > 0)
		btn->text.x = btn->border.x + padding + halign - 1;
	else if (halign == 0)
		btn->text.x = btn->border.x + (btn->border.w / 2) - txt_bnds.w / 2;
	else if (halign < 0)
		btn->text.x = btn->border.x + btn->border.w - halign + 1;

	if (valign > 0)
		btn->text.y = btn->border.y + padding + valign - 1;
	else if (valign == 0)
		btn->text.y = btn->border.y + (btn->border.h / 2) - txt_bnds.h / 2;
	else if (valign < 0)
		btn->text.y = btn->border.y + btn->border.h - valign + 1;
}