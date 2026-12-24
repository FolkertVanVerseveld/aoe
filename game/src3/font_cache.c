#include "font_cache.h"

bool FontCache_open(FontCache *cache, enum FontId id, const char *path, float pt)
{
	if ((unsigned)id >= kFT_count)
		return SDL_SetError("Invalid font ID");
	if (!cache->fonts[id])
		cache->fonts[id] = TTF_OpenFont(path, pt);
	return cache->fonts[id] != NULL;
}

bool FontCache_set(FontCache *cache, SDL_Renderer *gfx, enum MessageId id,
	enum FontId font, const char *text, SDL_Color color, int wrap)
{
	if ((unsigned)id >= kMsg_count || (unsigned)font >= kFT_count || !cache->fonts[font])
		return SDL_SetError("Invalid message ID or unavailable font");

	SDL_Surface *surface = TTF_RenderText_Blended_Wrapped(cache->fonts[font], text, 0, color, wrap);
	if (!surface)
		return false;

	SDL_Texture *texture = SDL_CreateTextureFromSurface(gfx, surface);
	SDL_DestroySurface(surface);
	if (!texture)
		return false;

	if (cache->messages[id])
		SDL_DestroyTexture(cache->messages[id]);
	cache->messages[id] = texture;
	return true;
}

bool FontCache_draw(const FontCache *cache, SDL_Renderer *gfx, enum MessageId id, float x, float y)
{
	if ((unsigned)id >= kMsg_count || !cache->messages[id])
		return SDL_SetError("Message is not cached");

	SDL_Texture *texture = cache->messages[id];
	SDL_FRect dst = { x, y };
	return SDL_GetTextureSize(texture, &dst.w, &dst.h) && SDL_RenderTexture(gfx, texture, NULL, &dst);
}

void FontCache_free(FontCache *cache)
{
	for (int i = 0; i < kMsg_count; ++i)
		if (cache->messages[i])
			SDL_DestroyTexture(cache->messages[i]);
	for (int i = 0; i < kFT_count; ++i)
		if (cache->fonts[i])
			TTF_CloseFont(cache->fonts[i]);
	*cache = (FontCache){ 0 };
}
