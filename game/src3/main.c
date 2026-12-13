#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3_ttf/SDL_ttf.h>

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>

#include "../src/engine/endian.h"
#include "assets.h"
#include "os.h"
#include "async.h"
#include "ui.h"

#define DEFAULT_WIDTH  800
#define DEFAULT_HEIGHT 640

#define SETUP_WIDTH  270
#define SETUP_HEIGHT 120

#define SETUP_MENU_WIDTH  640
#define SETUP_MENU_HEIGHT 480

#define GAME_MIN_MENU_WIDTH  640
#define GAME_MIN_MENU_HEIGHT 480

enum MenuState menu_state;

int setup_menu_event_process(SDL_Event);

#define MO_TOGGLE_FULLSCREEN 1 // allow fullscreen mode

struct MenuInfo {
	int width, height;
	unsigned options;
	int (*event_process)(SDL_Event);
} menu_infos[] = {
	{SETUP_WIDTH, SETUP_HEIGHT},
	{SETUP_MENU_WIDTH, SETUP_MENU_HEIGHT, 0, setup_menu_event_process},
	{GAME_MIN_MENU_WIDTH, GAME_MIN_MENU_HEIGHT},
};

#define LOG(s) logs(__FILE__, __LINE__, (s))
#define LC_LOG(s) LOG(lc_str(s))

static void logs(const char *file, unsigned line, const char *str)
{
	fprintf(stderr, "%s:%u: %s\n", file, line, str);
}

SDL_Renderer *gfx = NULL;

struct cached_text {
	const char *str;
	SDL_Color col;
	float w, h;
	int wrap_width;
	SDL_Texture *tex;
};

struct cached_text txt_setup;
unsigned old_menu_state = 0;

// TODO move this into image cache
SDL_Texture *tex_background = NULL;

static void display(SDL_Renderer *gfx)
{
	if (old_menu_state != menu_state) {
		printf("menu changed: %u -> %u\n", old_menu_state, menu_state);
		old_menu_state = menu_state;

		SDL_Surface *surf = Background_get(menu_state);
		if (surf)
			tex_background = SDL_CreateTextureFromSurface(gfx, surf);
	}

	// TODO dispatch rendering using menu info
	if (menu_state == kMenu_main_menu) {
		SDL_FRect dst = { 0 };
		SDL_GetTextureSize(tex_background, &dst.w, &dst.h);
		SDL_RenderTexture(gfx, tex_background, NULL, &dst);
		SDL_RenderPresent(gfx);
		return;
	}

	SDL_SetRenderDrawColor(gfx, 128, 128, 128, SDL_ALPHA_OPAQUE);
	SDL_RenderClear(gfx);

	assert(txt_setup.tex);

	float w, h;
	SDL_GetTextureSize(txt_setup.tex, &w, &h);
	SDL_FRect dst = { 68, 40, w, h };

	SDL_RenderTexture(gfx, txt_setup.tex, NULL, &dst);
	SDL_RenderPresent(gfx);
}

static void toggle_fullscreen(SDL_Window *win, SDL_Renderer *gfx)
{
	Uint64 v = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN;
	SDL_SetWindowFullscreen(win, v == 0);
	display(gfx);
}

// begin win32 pe crap
// i've renamed a lot of variables for my own sanity
// source: http://www.csn.ul.ie/~caolan/publink/winresdump/winresdump/doc/pefile.html
// On Windows we could have used the win32 API, but this makes no sense as this will limit our parsing abilities to the compiled architecture (32 or 64 bit), so we have to roll our own...

struct mz {
	uint16_t e_magic;
	uint16_t e_cblp;
	uint16_t e_cp;
	uint16_t e_crlc;
	uint16_t e_cparhdr;
	uint16_t e_minalloc;
	uint16_t e_maxalloc;
	uint16_t e_ss;
	uint16_t e_sp;
	uint16_t e_csum;
	uint16_t e_ip;
	uint16_t e_cs;
	uint16_t e_lfarlc;
	uint16_t e_ovno;
};

struct dos {
	struct mz mz;
	uint16_t e_res[4];
	uint16_t e_oemid;
	uint16_t e_oeminfo;
	uint16_t e_res2[10];
	uint16_t e_lfanew;
};

// IMAGE FILE HEADER
struct pehdr {
	uint32_t f_magic;
	uint16_t f_mach;
	uint16_t f_nsect;
	uint32_t f_timdat;
	uint32_t f_symptr;
	uint32_t f_nsyms;
	uint16_t f_opthdr;
	uint16_t f_flags;
};

struct coffopthdr {
	uint16_t o_magic;
	uint8_t o_major;
	uint8_t o_minor;
	uint32_t o_tsize;
	uint32_t o_dsize;
	uint32_t o_bsize;
	uint32_t o_entry;
	uint32_t o_text;
	uint32_t o_data;
	uint32_t o_image;
};

// IMAGE OPTIONAL HEADER
struct peopthdr32 {
	struct coffopthdr coff;
	uint32_t o_alnsec;
	uint32_t o_alnfile;
	uint16_t o_osmajor;
	uint16_t o_osminor;
	uint16_t o_imajor;
	uint16_t o_iminor;
	uint16_t o_smajor;
	uint16_t o_sminor;
	uint32_t o_version;
	uint32_t o_isize;
	uint32_t o_hsize;
	uint32_t o_chksum;
	uint16_t o_sub;
	uint16_t o_dllflags;
	uint32_t o_sres;
	uint32_t o_scomm;
	uint32_t o_hres;
	uint32_t o_hcomm;
	uint32_t o_ldflags;
	uint32_t o_nrvasz;
};

// IMAGE OPTIONAL HEADER PE32+
struct peopthdr64 {
	// we could have used coffopthdr64 here,
	// but this does not make sense for a 64-bit PE
	uint16_t o_magic;
	uint8_t o_major;
	uint8_t o_minor;
	uint32_t o_tsize;
	uint32_t o_dsize;
	uint32_t o_bsize;
	uint32_t o_entry;
	uint32_t o_text;
	uint64_t o_image;
	uint32_t o_alnsec;
	uint32_t o_alnfile;
	uint16_t o_osmajor;
	uint16_t o_osminor;
	uint16_t o_imajor;
	uint16_t o_iminor;
	uint16_t o_smajor;
	uint16_t o_sminor;
	uint32_t o_version;
	uint32_t o_isize;
	uint32_t o_hsize;
	uint32_t o_chksum;
	int16_t o_sub;
	uint16_t o_dllflags;
	uint64_t o_sres;
	uint64_t o_scomm;
	uint64_t o_hres;
	uint64_t o_hcomm;
	uint32_t o_ldflags;
	uint32_t o_nrvasz;
};

union peopthdr {
	struct peopthdr32 hdr32;
	struct peopthdr64 hdr64;
};

static void mz_memread(struct mz *m, LPVOID data)
{
	struct mz *from = data;
	m->e_magic = le16toh(from->e_magic);
	m->e_cparhdr = le16toh(from->e_cparhdr);
}

static int mz_validate(const struct mz *m)
{
	return m->e_magic == 0x5a4d;
}

static void dos_memread(struct dos *d, LPVOID data)
{
	struct dos *from = data;
	mz_memread(&d->mz, data);
}

static inline int dos_validate(const struct dos *d)
{
	return mz_validate(&d->mz);
}

static void parse_pe(LPVOID data, SIZE_T size)
{
	// TODO parse setup
	printf("TODO parse: filesize: %llu bytes\n", (unsigned long long)size);

	if (size <= sizeof(struct dos)) {
		// cannot be MS-DOS file
		return;
	}

	struct dos dos;
	dos_memread(&dos, data);

	if (!dos_validate(&dos)) {
		printf("invalid MS-DOS file. magic: %hX\n", dos.mz.e_magic);
	}
}

Uint32 custom_event;

#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))

/* Localisation Context magic */
struct lc {
	const char *texts[];
};

/** Localised errors grouped by key pair values. If value is NULL, identical to key. */
static const char *lc_tbl[] = {
	"MSAoE.exe not found", NULL,
	"Starting setup", "Setup is initializing. This may take a few minutes",
};

struct lc lc = {
	lc_tbl
};

static inline bool streq(const char *s1, const char *s2)
{
	return strcmp(s1, s2) == 0;
}

/** Try to localise string. Returns key if nothing found. */
static const char *lc_str(const char *key)
{
	unsigned argc = ARRAY_SIZE(lc_tbl);
	const char **argv = lc_tbl;

	for (unsigned i = 0; i < argc; i += 2) {
		if (key == argv[i] || streq(key, argv[i])) {
			const char *val = argv[i + 1];
			return val ? val : key;
		}
	}

	return key;
}

#define LF_OEM   0x01 // official CD-ROM default installation path
#define LF_TRIAL 0x02 // official Trial demo

unsigned legacy_flags = 0;

// TODO remove
static void probe_legacy_files(void)
{
	unsigned type = LF_OEM;
	HANDLE file = CreateFile("C:\\Program Files (x86)\\Microsoft Games\\Age of Empires\\EULA.RTF", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

	if (file == INVALID_HANDLE_VALUE) {
		type = LF_TRIAL;
		file = CreateFile("MSAoE.exe", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	}

	if (file == INVALID_HANDLE_VALUE) {
		show_error("Cannot start game", "Cannot find any legitimate installed version of Age of Empires or offline installer");
		return;
	}

	legacy_flags |= type;

	LARGE_INTEGER file_size;

	if (!GetFileSizeEx(file, &file_size)) {
		// TODO use LOG_F
		LOG("Cannot determine filesize");
		goto free_handle;
	}

	if (file_size.QuadPart == 0) {
		// TODO use LOG_F
		// file is empty, unreadable or corrupted
		LOG("Unexpected empty file");
		goto free_handle;
	}

	HANDLE mapping = CreateFileMapping(file, NULL, PAGE_READONLY, 0, 0, NULL);
	if (!mapping) {
		// TODO use LOG_F
		LOG("Cannot open file mapping");
		goto free_handle;
	}

	LPVOID data = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, file_size.QuadPart);
	if (!data) {
		LOG("Unable to map file to memory");
		goto free_mapping;
	}

	parse_pe(data, file_size.QuadPart);
	UnmapViewOfFile(data);

free_mapping:
	CloseHandle(mapping);
free_handle:
	CloseHandle(file);
}

static void *parse_setup(void *arg)
{
	(void)arg;
	int code = 1;

#if _WIN32
	LARGE_INTEGER file_size;
	HANDLE file = CreateFile("MSAoE.exe", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

	if (file == INVALID_HANDLE_VALUE) {
		// ignore, maybe try another file
		LOG("MSAoE.exe not found");
		return NULL;
	}

	if (!GetFileSizeEx(file, &file_size)) {
		// TODO print error
		LOG("Cannot determine filesize for MSAoE.exe");
		goto free_handle;
	}

	if (file_size.QuadPart == 0) {
		// file is empty
		LOG("MSAoE.exe should be readable and not empty");
		goto free_handle;
	}

	HANDLE mapping = CreateFileMapping(file, NULL, PAGE_READONLY, 0, 0, NULL);
	if (!mapping) {
		// cannot map file, too big? OOM?
		LOG("Cannot open file mapping for MSAoE.exe");
		goto free_handle;
	}

	LPVOID data = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, file_size.QuadPart);
	if (!data) {
		LOG("Unable to map MSAoE.exe to memory");
		goto free_mapping;
	}

	parse_pe(data, file_size.QuadPart);

	UnmapViewOfFile(data);

	code = 0;
free_mapping:
	CloseHandle(mapping);
free_handle:
	CloseHandle(file);
#endif

	SDL_Event ev = { 0 };
	ev.type = custom_event;
	ev.user.code = code;
	SDL_PushEvent(&ev);

	return NULL;
}

static int setup_menu_event_process(SDL_Event event)
{
	switch (event.type) {
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
		printf("mb down (%.2f, %.2f): idx %u\n", event.button.x, event.button.y, event.button.button);
		break;
	}
	return 1;
}

static void SDL_ResizeWindow(SDL_Window *win, int w, int h)
{
	int x, y, wp, hp; // width prev, height prev

	if (!SDL_GetWindowSize(win, &wp, &hp))
		return;

	if (!SDL_GetWindowPosition(win, &x, &y))
		x = y = 0;

	int dw = w - wp, dh = h - hp;

	SDL_SetWindowSize(win, w, h);
	SDL_SetWindowPosition(win, x - dw / 2, y - dh / 2);
	SDL_SetRenderLogicalPresentation(gfx, w, h, SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

static int event_process_high_prio(SDL_Window *win, SDL_Event event, int *running)
{
	const struct MenuInfo *mi = &menu_infos[menu_state];

	switch (event.type) {
	case SDL_EVENT_QUIT:
		*running = 0;
		return 1;
	case SDL_EVENT_KEY_UP:
		if (event.key.scancode == SDL_SCANCODE_F11 && (mi->options & MO_TOGGLE_FULLSCREEN))
			toggle_fullscreen(win, gfx);

		break;
	}

	return 0; // not processed
}

static void handle_custom_event(SDL_Window *win, SDL_Renderer *gfx, Sint32 code)
{
	printf("custom event: user code: %d\n", code);
	if (code != 0)
		return;

	// TODO find next menu state
	menu_state = kMenu_main_menu;
	const struct MenuInfo *mi = &menu_infos[menu_state];

	if (!(mi->options & MO_TOGGLE_FULLSCREEN))
		SDL_SetWindowFullscreen(win, 0);

	SDL_ResizeWindow(win, mi->width, mi->height);
	display(gfx);
}

long ftell_to_end(FILE *stream)
{
	//int fseek(FILE*, long offset, int origin);
	//long ftell(FILE*);

	long here = ftell(stream);
	if (here == -1)
		return -1;

	fseek(stream, 0, SEEK_END);
	long end = ftell(stream);
	if (end == -1)
		return -1;

	fseek(stream, here, SEEK_SET);

	return end - here;
}

struct files {
	unsigned count, cap;
	FILE **streams;
};

static void files_init(struct files *f)
{
	f->count = f->cap = 0;
	f->streams = NULL;
}

static void files_free(struct files *f)
{
	for (unsigned i = 0; i < f->count; ++i)
		fclose(f->streams[i]);

	free(f->streams);
}

static FILE *files_open(struct files *fs, const char *path, const char *mode)
{
	FILE *f = fopen(path, mode);
	if (!f)
		return NULL;

	if (fs->count >= fs->cap) {
		unsigned newcap = fs->cap ? 2u * fs->cap : 4u;
		if (newcap < fs->cap)
			goto fail;

		void *ptr = realloc(fs->streams, newcap * sizeof(FILE*));
		if (!ptr)
			goto fail;

		fs->streams = ptr;
		fs->cap = newcap;
	}

	return fs->streams[fs->count++] = f;

fail:
	fclose(f);
	return NULL;
}

struct fnt_cache {
	TTF_Font *fnt_ui_small;
	// TODO add more fonts

	struct cached_text *texts;
	unsigned count, cap;
};

#define FC_INIT {NULL}

typedef struct fnt_cache FntCache;

FntCache fc = FC_INIT;

static void FntCache_free(FntCache *fc)
{
	if (fc->fnt_ui_small)
		TTF_CloseFont(fc->fnt_ui_small);
}

#define COL_BLACK (SDL_Color){ 0, 0, 0, SDL_ALPHA_OPAQUE }

static void CachedText_init(struct cached_text *txt)
{
	txt->str = NULL;
	txt->col = COL_BLACK;
	txt->w = 0;
	txt->h = 0;
	txt->wrap_width = 0;
	txt->tex = NULL;
}

static void CachedText_free(struct cached_text *txt)
{
	if (txt->tex)
		SDL_DestroyTexture(txt->tex);
}

//CachedText_LoadWrapped(&txt, kFnt.., "Setup is initializing.", BLACK, SETUP_WIDTH - 68))
static bool CachedText_Reload(struct cached_text *txt, unsigned fnt_type, const char *s, SDL_Color col, int wrap_width)
{
	bool good = false;
	TTF_Font *fnt = fc.fnt_ui_small;
	(void)fnt_type; // TODO use fnt_type to determine fnt

	SDL_Surface *surf = TTF_RenderText_Blended_Wrapped(fnt, s, 0, col, wrap_width);
	if (!surf)
		return false;

	SDL_Texture *tex = SDL_CreateTextureFromSurface(gfx, surf);
	if (!tex)
		goto free_surf;

	if (txt->tex)
		SDL_DestroyTexture(txt->tex);

	txt->tex = tex;
	SDL_GetTextureSize(tex, &txt->w, &txt->h);
	txt->wrap_width = wrap_width;

	good = true;
free_surf:
	SDL_DestroySurface(surf);
	return good;
}

#define DBG_BUFSZ 128

char dbgtxt_buf[DBG_BUFSZ];

static bool RenderDebugTextWrapped(SDL_Renderer *renderer, float x, float y, const char *text, int wrap_width)
{
	int glyph_size = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
	int columns = wrap_width / glyph_size;

	char *line = dbgtxt_buf;
	if (columns >= DBG_BUFSZ)
		columns = DBG_BUFSZ - 1;

	while (*text) {
		size_t length = 0, last_space = 0;

		while (length < columns && text[length] && text[length] != '\n') {
			if (text[length] == ' ')
				last_space = length;
			++length;
		}

		bool wrapped = length == columns && text[length] != '\0' && text[length] != '\n';

		/* Break at the last space if the next word would cross the edge.
		   Split words that are too long to fit on a line by themselves. */
		if (wrapped && text[length] != ' ' && last_space > 0) {
			length = last_space;
		}

		if (length > 0) {
			memcpy(line, text, length);
			line[length] = '\0';

			if (!SDL_RenderDebugText(renderer, x, y, line)) {
				return false;
			}
		}

		text += length;
		if (wrapped) {
			while (*text == ' ')
				++text;
		}
		if (*text == '\n')
			++text;

		y += glyph_size;
	}

	return true;
}

enum fnt_type {
	kFT_ui_small,
	//kFT_ui_big,
	// TODO add other types
};

static int probe_fonts(unsigned n, ...)
{
	va_list ap;
	va_start(ap, n);

	for (unsigned i = 0; i < n; ++i) {
		unsigned type = va_arg(ap, unsigned);
		float pt = va_arg(ap, double);
		const char *path = va_arg(ap, char *);

		// TODO load
		printf("try load type %u @ %.2fpt at \"%s\"\n", type, pt, path);

		TTF_Font *fnt = TTF_OpenFont(path, pt);
		if (!fnt)
			continue;

		// TODO also skip if this type is loaded already

		// TODO stub
		fc.fnt_ui_small = fnt;
		break;
	}

	va_end(ap);

	return fc.fnt_ui_small != NULL;
}

#include <commdlg.h>

static bool WaitForUserToChooseFont(void)
{
	SDL_SetRenderDrawColor(gfx, 255, 255, 255, SDL_ALPHA_OPAQUE);
	SDL_RenderClear(gfx);

	const int margin = 16;

	SDL_SetRenderDrawColor(gfx, 0, 0, 0, SDL_ALPHA_OPAQUE);
	RenderDebugTextWrapped(gfx, margin, margin,
		"No user fonts found.\nClick anywhere to select one manually", SETUP_WIDTH - 2 * margin);

	SDL_RenderPresent(gfx);

	while (1) {
		SDL_Event event;
		SDL_WaitEvent(&event);

		switch (event.type) {
			case SDL_EVENT_QUIT:
				return false;
			case SDL_EVENT_MOUSE_BUTTON_DOWN: {
				// TODO check if unicode or ascii i.e. GetOpenFileName(A/W) makes more sense
				// TODO is 4096 enough?? do we want to allow longer paths?
				char path[4096];

				OPENFILENAMEA dlg = { 0 };
				dlg.lStructSize = sizeof(dlg);
				dlg.hwndOwner = NULL;

				dlg.lpstrFilter = "Font files (*.fon;*.ttf)\0*.fon;*.ttf\0";
				dlg.nFilterIndex = 1;

				path[0] = '\0';
				dlg.lpstrFile = path;
				dlg.nMaxFile = sizeof(path);

				dlg.lpstrTitle = "Choose a font";
				dlg.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

				if (!GetOpenFileNameA(&dlg)) {
					DWORD error = CommDlgExtendedError();
					if (error) {
						fprintf(stderr, "failed to get font file: code 0x%X\n", error);
						show_error("Invalid font", "Internal error occurred while loading font");
					}
				} else if (probe_fonts(1, kFT_ui_small, 10.0, path)) {
					return true;
				}

				break;
			}
		}
	}
}

#define CFG_READ_OK 0
#define CFG_READ_NOTHING_FOUND 1 // all paths have been checked and none of them exist

static int cfg_try_paths(int n, const char **paths)
{
	struct files fs;
	files_init(&fs);

	for (int i = 0; i < n; ++i) {
		const char *path = paths[i];
		if (!path || !*path)
			continue;

		FILE *f = files_open(&fs, path, "rb");
		if (!f) {
			perror(path);
			continue;
		}

		// TODO parallel parse files
		// TODO skip/postpone parsing file if large
	}

	files_free(&fs);
	return CFG_READ_NOTHING_FOUND;
}

static void parse_debug_argv(int argc, char **argv)
{
	if (!argv)
		return;

	for (int i = 1; i < argc; ++i) {
		if (streq("--drivers", argv[i])) {
			unsigned count = SDL_GetNumRenderDrivers();
			for (unsigned i = 0; i < count; ++i) {
				printf("driver %u: %s\n", i, SDL_GetRenderDriver(i));
			}
		}
	}
}

typedef struct legacy {
	HANDLE oemEula;
	HANDLE demoExe;
	unsigned flags;

	// TODO add other drs files
	HANDLE drs;
	HANDLE drs_mapping;
	LPVOID drs_data;
} Legacy;

Legacy legacy = {
	INVALID_HANDLE_VALUE,
	INVALID_HANDLE_VALUE,
	0,
	INVALID_HANDLE_VALUE,
	INVALID_HANDLE_VALUE,
	NULL,
};

static HANDLE open_file_if_not_empty(const char *path, LONGLONG *fsize)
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

static void Legacy_probe_files(Legacy *l)
{
	// Only official install will have an EULA
	// FIXME use SHGetKnownFolderPath FOLDERID_ProgramFiles
	// FIXME allow user to specify custom path(s) in config.ini
	HANDLE file = open_file_if_not_empty("C:\\Program Files (x86)\\Microsoft Games\\Age of Empires\\EULA.RTF", NULL);
	if (file != INVALID_HANDLE_VALUE) {
		l->oemEula = file;
		l->flags |= LF_OEM;
	}

	file = open_file_if_not_empty("MSAoE.exe", NULL);
	if (file != INVALID_HANDLE_VALUE) {
		l->demoExe = file;
		l->flags |= LF_TRIAL;
	}
}

static void close_handles(unsigned n, /* handle0, handle1, */...)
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

static void Legacy_free(Legacy *l)
{
	if (l->drs_data)
		UnmapViewOfFile(l->drs_data);

	close_handles(4, l->demoExe, l->oemEula, l->drs, l->drs_mapping);
}

typedef struct str {
	char *data;
	unsigned count, cap;
} Str;

#define STR_INIT {NULL, 0, 0}

static void Str_init(Str *s)
{
	s->data = NULL;
	s->count = s->cap = 0;
}

static void Str_free(Str *s)
{
	if (s->cap)
		free(s->data);
}

static bool Str_reserve(Str *s, unsigned cap)
{
	char *ptr;

	if (cap < s->cap || !(ptr = realloc(s->data, cap)))
		return false;

	s->data = ptr;
	s->cap = cap;

	return true;
}

static bool Str_getvar(Str *s, const char *name)
{
	DWORD length = GetEnvironmentVariableA(name, s->data, 0);
	if (length <= 0)
		return false;

	Str_reserve(s, length);
	s->count = GetEnvironmentVariableA(name, s->data, length);

	return s->count + 1u == length;
}

static int strfmt(Str *s, const char *fmt, ...)
{
	va_list ap, copy;
	va_start(ap, fmt);

	va_copy(copy, ap);
	int n = vsnprintf(s->data, 0, fmt, copy);
	va_end(copy);

	if (n > 0) {
		Str_reserve(s, ++n);
		n = vsnprintf(s->data, n, fmt, ap);
	}

	va_end(ap);
	return n;
}

Str ini_path;

static void win_find_local_ini(void)
{
	Str s;
	Str_init(&s);

	Str_getvar(&s, "USERPROFILE");
	strfmt(&ini_path, "%s\\Documents\\My Games\\Age of Empires\\%s", s.data, "config.ini");

	FILE *f = fopen(ini_path.data, "rb");
	if (!f) {
		perror(ini_path.data);
	} else {
		// TODO parse ini
		fclose(f);
	}

	Str_free(&s);
}

// TODO currently this method can only be called once
// FIXME ensure it can be called again
static void Legacy_parse_oem(Legacy *legacy)
{
	LONGLONG file_size;
	// TODO determine path using SH known folder shizzle
	HANDLE file = open_file_if_not_empty("C:\\Program Files (x86)\\Microsoft Games\\Age of Empires\\data\\Interfac.drs", &file_size);

	if (file == INVALID_HANDLE_VALUE)
		return;

	HANDLE mapping = CreateFileMapping(file, NULL, PAGE_READONLY, 0, 0, NULL);
	if (!mapping)
		goto free;

	LPVOID data = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, file_size);
	if (!data)
		goto free_mapping;

	Assets_init(data, file_size); // FIXME extract this so this method can be called again

	if (!Assets_load(kMenu_main_menu))
		fprintf(stderr, "failed to load main menu\n");

	legacy->drs = file;
	legacy->drs_mapping = mapping;
	return;

free_mapping:
	CloseHandle(mapping);
free:
	CloseHandle(file);
}

static void *fun(void *arg)
{
	printf("%s: stub: arg=%p\n", __func__, arg);
	Legacy *l = arg;

	if (l->flags & LF_OEM) {
		// TODO read original game
		Legacy_parse_oem(l);

		SDL_Event ev = { 0 };
		ev.type = custom_event;
		ev.user.code = 0; // TODO no hardcoded user.code
		SDL_PushEvent(&ev);
	}

	if (l->flags & LF_TRIAL) {
		// TODO read MSAoE
	}

	return NULL;
}

static void globals_cleanup(void)
{
	Assets_free();
	Legacy_free(&legacy);
	Str_free(&ini_path);
}

int main(int argc, char **argv)
{
	win_find_local_ini();

	CachedText_init(&txt_setup); // TODO refactor into font cache
	Legacy_probe_files(&legacy);

	printf("legacy flags: 0x%X\n", legacy.flags);

	if (!SDL_Init(SDL_INIT_VIDEO)) {
		show_error("SDL_Init failed", SDL_GetError());
		return 1;
	}

	int ret = 1;
	SDL_Window *win = SDL_CreateWindow("Open Age of Empires Remake SDL3", SETUP_WIDTH, SETUP_HEIGHT, 0);
	
	if (!win) {
		show_error("SDL_CreateWindow failed", SDL_GetError());
		goto fail;
	}

	parse_debug_argv(argc, argv);

	gfx = SDL_CreateRenderer(win, "software");
	if (!gfx) {
		show_error("SDL_CreateRenderer failed", SDL_GetError());
		goto fail;
	}

	if (!SDL_SetRenderVSync(gfx, 1))
		// log and ignore as the game would still work, just looks uglier
		fprintf(stderr, "Cannot change vsync: %s\n", SDL_GetError());

	SDL_SetRenderLogicalPresentation(gfx, SETUP_WIDTH, SETUP_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX);

	if (!TTF_Init()) {
		show_error("TTF_Init failed", SDL_GetError());
		goto fail;
	}

	if (!probe_fonts(1, kFT_ui_small, 10.0, "C:\\Windows\\Fonts\\SSERIFE.FON")) {
		show_error("TTF_OpenFont failed", SDL_GetError());
		if (!WaitForUserToChooseFont())
			goto fail;
	}

	if (!CachedText_Reload(&txt_setup, kFT_ui_small, lc_str("Starting setup"), COL_BLACK, SETUP_WIDTH - 68)) {
		show_error("Cannot render text", SDL_GetError());
		goto fail_probe;
	}

	display(gfx);

	custom_event = SDL_RegisterEvents(1);
	struct async_task *t = async_start(fun, &legacy);

	for (int running = 1; running;) {
		SDL_Event event;
		SDL_WaitEvent(&event);

		if (event_process_high_prio(win, event, &running))
			continue;

		switch (event.type) {
		default:
			if (event.type == custom_event) {
				handle_custom_event(win, gfx, event.user.code);
			} else {
				const struct MenuInfo *mi = &menu_infos[menu_state];
				if (mi->event_process)
					running = mi->event_process(event);
			}
			break;
		}
	}

	async_await(t, NULL);
	ret = 0;

//fail_ttf:
	CachedText_free(&txt_setup);

	FntCache_free(&fc);
fail_probe:
	TTF_Quit();
fail:
	if (tex_background)
		SDL_DestroyTexture(tex_background);

	if (gfx)
		SDL_DestroyRenderer(gfx);
	if (win)
		SDL_DestroyWindow(win);

	SDL_Quit();
	globals_cleanup();

	return ret;
}
