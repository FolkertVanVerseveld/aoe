#ifndef AOE_LEGACY_H
#define AOE_LEGACY_H 1

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "mem.h"
#include "legacy/drs_ids.h"

#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_surface.h>

struct drs;
typedef struct drs DRS;

DRS *DRS_open(const void *mem, size_t size);
void DRS_free(DRS*);

enum resource_type {
	kRT_unknown,
	kRT_background,
	kRT_palette,
	kRT_slp,
};

typedef struct legacy_resource {
	unsigned type, id;
	MemView mv;
	union legacy_resource_data {
		SDL_Palette *pal;
		SDL_Surface *slp, *bkg;
	} data;
} LegacyRes;

#define LEGACY_RES_INIT {kRT_unknown}

static inline void LegacyRes_init(LegacyRes *res)
{
	res->type = kRT_unknown;
}

void LegacyRes_free(LegacyRes*);

/** Grabs image and ensures you can free res when this returns, may be NULL on failure. */
SDL_Surface *LegacyRes_release_slp(LegacyRes*, const SDL_Palette*);

// TODO change return type
SDL_Surface *LegacyRes_release_background(LegacyRes*);

/** Try fetch resource, \a res is always initialised. */
bool DRS_load(const DRS *drs, LegacyRes *res, unsigned type, unsigned id);

#endif