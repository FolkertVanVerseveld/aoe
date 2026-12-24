#ifndef AOE_FONT_CACHE_H
#define AOE_FONT_CACHE_H 1

#include <SDL3/SDL_render.h>
#include <SDL3_ttf/SDL_ttf.h>

#include "locale.h"

enum FontId { kFT_ui_small, kFT_ui_medium, kFT_count };

typedef struct font_cache {
	TTF_Font *fonts[kFT_count];
	struct fc_msg {
		SDL_Texture *texture;
		int w, h;
	} messages[kMsg_count];
} FontCache;

extern FontCache fonts;

// Zero-initialize per renderer. The first successful load for each font wins.
bool FontCache_open(FontCache *cache, enum FontId id, const char *path, float pt);
// Each message keeps its texture until replaced successfully or freed.
bool FontCache_set(FontCache *cache, SDL_Renderer *gfx, enum MessageId id,
	enum FontId font, const char *text, SDL_Color color, int wrap, SDL_Rect *bnds);
bool FontCache_draw(const FontCache *cache, SDL_Renderer *gfx, enum MessageId id, float x, float y);
void FontCache_free(FontCache *cache);

#endif
