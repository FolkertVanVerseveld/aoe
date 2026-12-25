#ifndef AOE_ASSETS_H
#define AOE_ASSETS_H

#include <stddef.h>
#include <stdbool.h>

#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_render.h>

#include "limits.h"

enum asset_type {
	kAT_unknown,
	kAT_background,
	//kAT_image, // TODO add
};

typedef struct resource_background {
	// TODO support other resolutions
	SDL_Surface *image;
	SDL_Texture *tex;
	SDL_Color bevel[kBC_max_bevel];
} ResourceBackground;

typedef struct resource {
	unsigned type;
	union resource_data {
		ResourceBackground bkg;
		// TODO add slp image(s)
	} data;
} Resource;

// TODO multiple files or just provide path to install dir
void Assets_init(void *data, size_t size, unsigned pal_id);
void Assets_free(void);

/** Read all resources needed to go to menustate */
bool Assets_load(unsigned menu);

ResourceBackground *Background_get(SDL_Renderer *r, unsigned menu);

#endif