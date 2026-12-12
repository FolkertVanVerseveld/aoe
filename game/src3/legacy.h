#ifndef AOE_LEGACY_H
#define AOE_LEGACY_H 1

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef struct mem_view {
	const void *data;
	unsigned size;
} MemView;

struct drs;
typedef struct drs DRS;

DRS *DRS_open(const void *mem, size_t size);
void DRS_free(DRS*);

enum drs_id {
	kDrs_bkg_main_menu = 50051,
	kDrs_pal_default = 50500,
};

enum resource_type {
	kRT_unknown,
	kRT_background,
	kRT_palette,
};

typedef struct legacy_resource {
	unsigned type, id;
	MemView mv;
} LegacyRes;

bool DRS_load(const DRS *drs, LegacyRes *res, unsigned type, unsigned id);

#endif