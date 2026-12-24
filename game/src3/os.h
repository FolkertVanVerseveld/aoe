#ifndef AOE_OS_H
#define AOE_OS_H 1

#include "font_cache.h"

void show_error(const char *title, const char *message);
void os_probe_local_ini(void);
bool probe_fonts(FontCache *cache);
bool os_choose_font(FontCache *cache);

#endif
