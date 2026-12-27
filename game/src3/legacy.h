#ifndef AOE_LEGACY_H
#define AOE_LEGACY_H 1

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "mem.h"
#include "legacy/drs_ids.h"
#include "limits.h"

#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_render.h>

#define LF_OEM   0x01 // official CD-ROM default installation path
#define LF_TRIAL 0x02 // official Trial demo

struct legacy;
typedef struct legacy Legacy;

struct drs;
typedef struct drs DRS;

DRS *DRS_open(const void *mem, size_t size);
void DRS_free(DRS*);

enum resource_type {
	kRT_unknown,
	kRT_background,
	kRT_palette,
	kRT_slp,
	kRT_wav, // borrowed bytes in mv
};

typedef struct legacy_background {
	MemView mv[kBC_max_sizes];
	MemView kv_data; // plain text description from drs_item
	// cached versions of mv data
	SDL_Surface *surf[kBC_max_sizes];
	SDL_Color bevel[kBC_max_bevel];
} LegacyBackground;

typedef struct legacy_resource {
	unsigned type, id;
	MemView mv;
	union legacy_resource_data {
		SDL_Palette *pal;
		SDL_Surface *slp;
		LegacyBackground *background;
	} data;
} LegacyRes;

#define LEGACY_RES_INIT {kRT_unknown}

static inline void LegacyRes_init(LegacyRes *res)
{
	res->type = kRT_unknown;
}

// for now just an alias, but used to disambiguate
static inline void LegacyRes_invalidate(LegacyRes *res) { LegacyRes_init(res); }

void LegacyRes_free(LegacyRes*);

SDL_Palette *LegacyRes_release_palette(LegacyRes*);

/** Grabs image and ensures you can free res when this returns, may be NULL on failure. */
SDL_Surface *LegacyRes_release_slp(LegacyRes*, SDL_Palette*);

// TODO change return type
SDL_Surface *LegacyRes_release_background(LegacyRes*, SDL_Color bevel[kBC_max_bevel]);

// TODO consider change loading to set of DRS to support cross DRS references
//      (verify that should not be needed for legacy code)
// XXX /DRS*/Legacy*/ ?
/** Try fetch resource, \a res is always initialised. */
bool DRS_load_slp_frame(const DRS *drs, LegacyRes *res, unsigned id, unsigned index);
bool DRS_load(const DRS *drs, LegacyRes *res, unsigned type, unsigned id);

//const SDL_Palette *Legacy_set_palette(Legacy *l, LegacyRes *res);

void Legacy_free(Legacy *l);
unsigned Legacy_probe_files(Legacy *l, unsigned pal_id);

#endif