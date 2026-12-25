#include "../ui.h"
#include "../gfx.h"
#include "../font_cache.h"

static const int default_padding = 3;

void UI_Group_reshape(UI_Group *group, int halign, int valign)
{
	for (unsigned i = 0, n = group->count; i < n; ++i) {
		UI_Button *btn = group->btns[i];
		UI_Button_reshape(btn, 2 * default_padding, halign, valign);
	}
}

void UI_Button_reshape(UI_Button *btn, int padding, int halign, int valign)
{
	UI_Text *txt = &btn->text;
	SDL_Renderer *gfx = sdl_ctx.gfx;
	SDL_Rect txt_bnds;

	if (!FontCache_set(&fonts, gfx, txt->msgId, txt->fntId, lc_id(txt->msgId), COL_WHITE, 0, &txt_bnds))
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

static inline bool point_in_button(const UI_Button *btn, float x, float y)
{
	SDL_Point pt = { x, y };
	return SDL_PointInRect(&pt, &btn->border);
}

bool UI_Group_process_event(UI_Group *group, SDL_Event *ev)
{
	// TODO refactor
	switch (ev->type) {
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
		group->selected = group->count;

		for (unsigned i = 0, n = group->count; i < n; ++i) {
			if (point_in_button(group->btns[i], ev->button.x, ev->button.y)) {
				group->selected = i;
				return true;
			}
		}
		break;
	case SDL_EVENT_MOUSE_BUTTON_UP:
		if (group->selected >= group->count)
			return false;

		if (point_in_button(group->btns[group->selected], ev->button.x, ev->button.y)) {
			fprintf(stderr, "%s: todo process button %u\n", __func__, group->selected);
			return true;
		}
		break;
	}

	return false;
}