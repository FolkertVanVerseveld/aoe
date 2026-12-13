#include "assets.h"
#include "legacy.h"
#include "ui.h"

#include <stdbool.h>
#include <stdio.h>

DRS *drs_interface;
SDL_Surface *surf_background;
UI_Border fullscreen_border = {
	.bnds = { 0, 0, 640, 480 }
};

// TODO load other DRS files as well

void Assets_init(void *data, size_t file_size)
{
	drs_interface = DRS_open(data, file_size);
}

void Assets_free(void)
{
	if (surf_background)
		SDL_DestroySurface(surf_background);
	if (drs_interface)
		DRS_free(drs_interface);
}

SDL_Surface *Background_get(unsigned menu)
{
	(void)menu; // TODO use menu
	return surf_background;
}

// TODO cache resources from other loaded menus or provide option to free those assets on low-memory devices
bool Assets_load(unsigned menu)
{
	LegacyRes res;
	bool found = true;

	switch (menu) {
	case kMenu_main_menu:
		found &= DRS_load(drs_interface, &res, kRT_background, kDrs_bkg_main_menu);
		if (found) {
			// TODO extract
			SDL_Surface *surf = LegacyRes_release_background(&res);
			if (surf) {
				if (surf_background)
					SDL_DestroySurface(surf_background);

				surf_background = surf;
			}
		}
		found &= DRS_load(drs_interface, &res, kRT_palette, kDrs_pal_default);
		LegacyRes_free(&res);

		printf("resources found: %s\n", found ? "yes" : "no");
		return found;
	}

	return false;
}