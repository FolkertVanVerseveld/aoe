#ifndef AOE_ASSETS_H
#define AOE_ASSETS_H

#include <stddef.h>
#include <stdbool.h>

// TODO multiple files or just provide path to install dir
void Assets_init(void *data, size_t size);
void Assets_free(void);

/** Read all resources needed to go to menustate */
bool Assets_load(unsigned menu);

#endif