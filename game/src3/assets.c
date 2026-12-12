#include "assets.h"
#include "legacy.h"
#include "ui.h"

#include <stdbool.h>
#include <stdio.h>

DRS *drs_interface;

void Assets_init(void *data, size_t file_size)
{
	drs_interface = DRS_open(data, file_size);
}

void Assets_free(void)
{
	if (drs_interface)
		DRS_free(drs_interface);
}

bool Assets_load(unsigned menu)
{
	LegacyRes res;
	bool found = true;

	switch (menu) {
	case kMenu_main_menu:
		found &= DRS_load(drs_interface, &res, kRT_background, kDrs_bkg_main_menu);
		found &= DRS_load(drs_interface, &res, kRT_palette, kDrs_pal_default);

		printf("resources found: %s\n", found ? "yes" : "no");
		return found;
	}

	return false;
}