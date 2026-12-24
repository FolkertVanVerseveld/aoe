#include "font_cache.h"

bool FontCache_open(FontCache *cache, enum FontId id, const char *path, float pt)
{
	if ((unsigned)id >= kFT_count)
		return SDL_SetError("Invalid font ID");
	if (!cache->fonts[id])
		cache->fonts[id] = TTF_OpenFont(path, pt);
	return cache->fonts[id] != NULL;
}

static inline void fc_set_msg(FontCache *fc, enum MessageId id, SDL_Texture *tex, const SDL_Surface *surface)
{
	if (fc->messages[id].texture)
		SDL_DestroyTexture(fc->messages[id].texture);

	fc->messages[id].texture = tex;
	fc->messages[id].w = surface->w;
	fc->messages[id].h = surface->h;
}

bool FontCache_set(FontCache *cache, SDL_Renderer *gfx, enum MessageId id, enum FontId font, const char *text, SDL_Color color, int wrap, SDL_Rect *bnds)
{
	if ((unsigned)id >= kMsg_count || (unsigned)font >= kFT_count || !cache->fonts[font])
		return SDL_SetError("Invalid message ID or unavailable font");

	SDL_Surface *surface = TTF_RenderText_Blended_Wrapped(cache->fonts[font], text, 0, color, wrap);
	if (!surface)
		return false;

	SDL_Texture *texture = SDL_CreateTextureFromSurface(gfx, surface);
	if (texture) {
		fc_set_msg(cache, id, texture, surface);
		if (bnds) {
			bnds->x = bnds->y = 0;
			bnds->w = surface->w;
			bnds->h = surface->h;
		}
	}
	SDL_DestroySurface(surface);
	return texture != NULL;
}

bool FontCache_draw(const FontCache *cache, SDL_Renderer *gfx, enum MessageId id, float x, float y)
{
	if ((unsigned)id >= kMsg_count || !cache->messages[id].texture)
		return SDL_SetError("Message is not cached");

	struct fc_msg *msg = &cache->messages[id];
	SDL_Texture *texture = msg->texture;
	SDL_FRect dst = { x, y, msg->w, msg->h };
	return SDL_RenderTexture(gfx, texture, NULL, &dst);
}

void FontCache_free(FontCache *cache)
{
	for (int i = 0; i < kMsg_count; ++i)
		if (cache->messages[i].texture)
			SDL_DestroyTexture(cache->messages[i].texture);
	for (int i = 0; i < kFT_count; ++i)
		if (cache->fonts[i])
			TTF_CloseFont(cache->fonts[i]);
}