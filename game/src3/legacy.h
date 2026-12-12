#ifndef AOE_LEGACY_H
#define AOE_LEGACY_H 1

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

struct drs;
typedef struct drs DRS;

DRS *DRS_open(const void *mem, size_t size);
void DRS_free(DRS*);

enum drs_id {
	kDrs_bkg_main_menu = 50051,
	kDrs_pal_default = 50500,
};

bool DRS_load(const DRS *drs, unsigned id);

#endif