#if _WIN32

#include "../../legacy.h"
#include "../../ui.h"

#include "../../os.h"
#include "../../ini.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <Windows.h>
#include <stdio.h>
#include <stdarg.h>

#include <commdlg.h>

#include "../../assets.h"
#include "../../str.h"

typedef struct mapped_file {
	HANDLE file;
	HANDLE mapping;
	LONGLONG file_size;
	LPVOID data;
} MappedFile;

#define MAPPED_FILE_INIT {INVALID_HANDLE_VALUE, INVALID_HANDLE_VALUE, 0, NULL}

struct legacy {
	HANDLE oemEula;
	MappedFile demoExe;
	MappedFile lc_dll; // localisation strings
	unsigned flags;
	unsigned pal_id;

	// TODO add other drs files
	MappedFile drs;
};

Legacy legacy_win = {
	INVALID_HANDLE_VALUE,
	MAPPED_FILE_INIT,
	MAPPED_FILE_INIT,
	0, 0,
	MAPPED_FILE_INIT,
};

Legacy *legacy = &legacy_win;

HANDLE open_file_if_not_empty(const char *path, LONGLONG *fsize)
{
	HANDLE file = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

	if (file == INVALID_HANDLE_VALUE)
		return file;

	LARGE_INTEGER file_size;

	if (!GetFileSizeEx(file, &file_size) || file_size.QuadPart == 0) {
		CloseHandle(file);
		return INVALID_HANDLE_VALUE;
	}

	if (fsize)
		*fsize = file_size.QuadPart;

	return file;
}

void close_handles(unsigned n, /* handle0, handle1, */...)
{
	va_list ap;
	va_start(ap, n);

	for (unsigned i = 0; i < n; ++i) {
		HANDLE h = va_arg(ap, HANDLE);
		if (h != INVALID_HANDLE_VALUE)
			CloseHandle(h);
	}

	va_end(ap);
}

static inline void MappedFile_init(MappedFile *m)
{
	m->file = m->mapping = INVALID_HANDLE_VALUE;
	m->file_size = 0;
	m->data = NULL;
}

static void MappedFile_free(MappedFile *m)
{
	if (m->file_size && m->data)
		UnmapViewOfFile(m->data);

	close_handles(2, m->mapping, m->file);
}

static bool MappedFile_open(MappedFile *m, const char *path)
{
	HANDLE file, mapping;
	LPVOID data;
	LONGLONG file_size;

	if (!(file = open_file_if_not_empty(path, &file_size)))
		return false;

	if (!(mapping = CreateFileMapping(file, NULL, PAGE_READONLY, 0, 0, NULL)))
		goto fail_mapping;

	if (!(data = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, file_size)))
		goto fail_view;

	m->file = file;
	m->mapping = mapping;
	m->data = data;
	m->file_size = file_size;

	return true;

fail_view:
	CloseHandle(mapping);
fail_mapping:
	CloseHandle(file);
	return false;
}

#define OEM_PATH "C:\\Program Files (x86)\\Microsoft Games\\Age of Empires"

unsigned Legacy_probe_files(Legacy *l, unsigned pal_id)
{
	l->pal_id = pal_id;

	// Only official install will have an EULA
	// FIXME use SHGetKnownFolderPath FOLDERID_ProgramFiles
	// FIXME allow user to specify custom path(s) in config.ini
	HANDLE file = open_file_if_not_empty(OEM_PATH "\\EULA.RTF", NULL);
	if (file != INVALID_HANDLE_VALUE) {
		l->oemEula = file;
		l->flags |= LF_OEM;
	}

	if (MappedFile_open(&l->demoExe, "MSAoE.exe"))
		l->flags |= LF_TRIAL;

	return l->flags;
}

void Legacy_free(Legacy *l)
{
	MappedFile_free(&l->drs);
	MappedFile_free(&l->demoExe);
	close_handles(1, l->oemEula);
}

// TODO currently this method can only be called once
// FIXME ensure it can be called again
static void parse_oem(Legacy *legacy)
{
	if (!MappedFile_open(&legacy->drs, "C:\\Program Files (x86)\\Microsoft Games\\Age of Empires\\data\\Interfac.drs"))
		return;

	MappedFile *m = &legacy->drs;
	Assets_init(m->data, m->file_size, legacy->pal_id); // FIXME extract this so this method can be called again

	if (!Assets_load(kMenu_main_menu))
		fprintf(stderr, "failed to load main menu\n");
}

void Legacy_load_cb(Legacy *l)
{
	printf("%s: stub: legacy=%p\n", __func__, l);

	if (l->flags & LF_OEM) {
		parse_oem(l);

		if (!push_goto_menu(kMenu_main_menu))
			fprintf(stderr, "Cannot queue main menu event: %s\n", SDL_GetError());
	}

	if (l->flags & LF_TRIAL) {
		// TODO read MSAoE
		// TODO push event
	}

	return NULL;
}

void show_error(const char *title, const char *message)
{
	fprintf(stderr, "%s: %s\n", title, message);
	MessageBoxA(NULL, message, title, MB_ICONERROR | MB_OK);
}

void os_probe_local_ini(void)
{
	const char *home = SDL_getenv("USERPROFILE");
	char *path = NULL;
	if (!home || SDL_asprintf(&path, "%s\\Documents\\My Games\\Age of Empires\\config.ini", home) < 0)
		return;

	FILE *file;
	if (!(file = fopen(path, "rb"))) {
		perror(path);
		goto fail_open;
	}

	fclose(file); // TODO parse ini
fail_open:
	SDL_free(path);
}

static IO_ini *open_font_config(void)
{
	const char *base = SDL_GetBasePath();
	char *path = NULL;
	if (!base || SDL_asprintf(&path, "%sconfig.ini", base) < 0)
		return NULL;

	IO_ini *ini = io_ini_open(path);
	SDL_free(path);
	return ini;
}

static float font_size(const char *value, float fallback)
{
	char *end;
	float pt = strtof(value, &end);
	return !*end && isfinite(pt) && pt > 0 ? pt : fallback;
}

#define WINDOWS_FONT_DIR "C:\\Windows\\Fonts"

static bool open_font(FontCache *cache, enum FontId id, const char *dir,
	const char *name, float pt, const char *fallback, float fallback_pt)
{
	char path[2 * 1024];// IO_INI_LINE_SIZE];
	if (name[0] != '\\' && name[0] != '/' && name[1] != ':') {
		char last = dir[strlen(dir) - 1];
		const char *sep = last == '\\' || last == '/' ? "" : "\\";
		snprintf(path, sizeof(path), "%s%s%s", dir, sep, name);
		name = path;
	}
	if (FontCache_open(cache, id, name, pt))
		return true;
	if (pt == fallback_pt && !strcmp(name, fallback))
		return false;
	return FontCache_open(cache, id, fallback, fallback_pt);
}

// TODO refactor ai slop
bool probe_fonts(FontCache *cache)
{
#if 0
	IO_ini ini;
	char dir[sizeof(ini.line)] = WINDOWS_FONT_DIR;
	char menu[sizeof(ini.line)] = "COPRGTL.TTF";
	char small_font[sizeof(ini.line)] = "SSERIFE.FON";
	float menu_pt = 18.0f, default_pt = 10.0f;

	if (open_font_config(&ini)) {
		while (io_ini_next(&ini)) {
			if (!strcmp(ini.key, "menu_pt"))
				menu_pt = font_size(ini.value, menu_pt);
			else if (!strcmp(ini.key, "default_pt"))
				default_pt = font_size(ini.value, default_pt);
		}
		io_ini_close(&ini);
	}

	bool good = open_font(cache, kFT_ui_medium, dir, menu, menu_pt,
		WINDOWS_FONT_DIR "\\COPRGTL.TTF", 18.0f);
	good &= open_font(cache, kFT_ui_small, dir, small_font, default_pt,
		WINDOWS_FONT_DIR "\\SSERIFE.FON", 10.0f);

	return good;
#else
	IO_ini *ini = open_font_config();
	Str dir = STR_INIT;
	Str menu = STR_INIT;
	Str small_font = STR_INIT;
	float menu_pt = 18.0f, default_pt = 10.0f;

	if (ini) {
		for (Ini_keyval *kv; (kv = io_ini_next(ini)) != NULL;) {
			if (!strcmp(kv->section, ".windows") && !strcmp(kv->key, "dir")) {
				char *v = ini_scan_str(kv);
				if (v) str_init_s(&dir, v);
			}

			if (strcmp(kv->section, "fonts"))
				continue; // skip

			if (!strcmp(kv->key, "menu_path")) {
				char *v = ini_scan_str(kv);
				if (v) str_init_s(&menu, v);
			} else if (!strcmp(kv->key, "default_path")) {
				char *v = ini_scan_str(kv);
				if (v) str_init_s(&small_font, v);
			} else if (!strcmp(kv->key, "menu_pt")) {
				menu_pt = ini_scan_dbl(kv, 18.0);
			} else if (!strcmp(kv->key, "default_pt")) {
				default_pt = ini_scan_dbl(kv, 10.0);
			}

			// unknown properties
			switch (kv->type) {
			case kv_str:
				printf("[%s] %s = %s\n", kv->section, kv->key, kv->val.str);
				break;
			case kv_int:
				printf("[%s] %s = %lld\n", kv->section, kv->key, kv->val.i64);
				break;
			case kv_double:
				printf("[%s] %s = %lf\n", kv->section, kv->key, kv->val.dbl);
				break;
			}
		}
		io_ini_close(ini);
	}

	str_free(&small_font);
	str_free(&menu);
	str_free(&dir);

	return false;
#endif
}

bool os_choose_font(FontCache *cache)
{
	char path[4096] = { 0 };
	OPENFILENAMEA dlg = { 0 };
	dlg.lStructSize = sizeof(dlg);
	dlg.lpstrFilter = "Font files (*.fon;*.ttf)\0*.fon;*.ttf\0";
	dlg.nFilterIndex = 1;
	dlg.lpstrFile = path;
	dlg.nMaxFile = sizeof(path);
	dlg.lpstrTitle = "Choose a font";
	dlg.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

	if (!GetOpenFileNameA(&dlg)) {
		if (CommDlgExtendedError())
			show_error("Invalid font", "Cannot open the font selection dialog");
		return false;
	}

	if (FontCache_open(cache, kFT_ui_small, path, 10.0f))
		return true;

	show_error("Invalid font", SDL_GetError());
	return false;
}
#endif
