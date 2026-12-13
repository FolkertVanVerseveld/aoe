#ifndef AOE_ASSETS_H
#define AOE_ASSETS_H

#include <stddef.h>
#include <stdbool.h>

#include <SDL3/SDL_surface.h>

enum asset_type {
	kAT_unknown,
	kAT_background,
};

typedef struct resource {
	unsigned type;
	struct resource_data {
		SDL_Surface *image;
	} data;
} Resource;

// TODO multiple files or just provide path to install dir
void Assets_init(void *data, size_t size);
void Assets_free(void);

/** Read all resources needed to go to menustate */
bool Assets_load(unsigned menu);

SDL_Surface *Background_get(unsigned menu);

#endif