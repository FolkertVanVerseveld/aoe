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
#include "legacy/pe.h"
#include "legacy.h"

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

SDL_MyContext sdl_ctx = SDL_MYCTX_INIT;

struct cached_text {
	const char *str;
	SDL_Color col;
	float w, h;
	int wrap_width;
	SDL_Texture *tex;
};

struct cached_text txt_setup;
unsigned old_menu_state = 0;

ResourceBackground *bkg = NULL;
// TODO move this into image cache
SDL_Texture *tex_background = NULL;

static void display(SDL_Renderer *gfx)
{
	if (old_menu_state != menu_state) {
		printf("menu changed: %u -> %u\n", old_menu_state, menu_state);
		old_menu_state = menu_state;

		if ((bkg = Background_get(gfx, menu_state)) != NULL)
			tex_background = bkg->tex;
	}

	// TODO dispatch rendering using menu info
	if (menu_state == kMenu_main_menu) {
		SDL_FRect dst = { 0 };
		SDL_GetTextureSize(tex_background, &dst.w, &dst.h);
		SDL_RenderTexture(gfx, tex_background, NULL, &dst);

		DrawBorder(dst, bkg->bevel);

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

static void toggle_fullscreen(SDL_MyContext *ctx)
{
	SDL_Window *win = ctx->win;
	Uint64 v = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN;
	SDL_SetWindowFullscreen(win, v == 0);
	display(ctx->gfx);
}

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

static bool ResizeWindow(SDL_MyContext *ctx, int w, int h)
{
	int x, y, wp, hp;
	SDL_Window *win = ctx->win;

	if (!win || !SDL_GetWindowSize(win, &wp, &hp))
		return false;

	if (!SDL_GetWindowPosition(win, &x, &y))
		x = y = 0;

	float scale = ctx->scale;
	SDL_DisplayID id = SDL_GetDisplayForWindow(win);
	if (id || (id = SDL_GetPrimaryDisplay()) != 0) {
		float s = SDL_GetDisplayContentScale(id);
		if (s >= MIN_CONTENT_SCALE)
			scale = s;
	}

	int rw = w, rh = h;
	w = (int)(scale * w);
	h = (int)(scale * h);

	int dw = w - wp, dh = h - hp;

	SDL_SetWindowSize(win, w, h);
	SDL_SetWindowPosition(win, x - dw / 2, y - dh / 2);
	SDL_SetRenderLogicalPresentation(ctx->gfx, rw, rh, ctx->rmode);

	ctx->scale = scale;
	return true;
}

static int event_process_high_prio(SDL_MyContext *ctx, SDL_Event event, int *running)
{
	const struct MenuInfo *mi = &menu_infos[menu_state];

	switch (event.type) {
	case SDL_EVENT_QUIT:
		*running = 0;
		return 1;
	case SDL_EVENT_KEY_UP:
		if (event.key.scancode == SDL_SCANCODE_F11 && (mi->options & MO_TOGGLE_FULLSCREEN))
			toggle_fullscreen(ctx);

		break;
	}

	return 0; // not processed
}

static void handle_custom_event(SDL_MyContext *ctx, Sint32 code)
{
	printf("custom event: user code: %d\n", code);
	if (code != 0)
		return;

	// TODO find next menu state
	menu_state = kMenu_main_menu;
	const struct MenuInfo *mi = &menu_infos[menu_state];

	if (!(mi->options & MO_TOGGLE_FULLSCREEN))
		SDL_SetWindowFullscreen(ctx->win, 0);

	ResizeWindow(ctx, mi->width, mi->height);
	display(ctx->gfx);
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

	SDL_Texture *tex = SDL_CreateTextureFromSurface(sdl_ctx.gfx, surf);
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
	SDL_Renderer *gfx = sdl_ctx.gfx;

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

extern HANDLE open_file_if_not_empty(const char *path, LONGLONG *fsize);
extern void close_handles(unsigned n, ...);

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

extern void Legacy_load_cb(Legacy *l, Uint32 custom_event);

static void *t_legacy_load(void *arg)
{
	printf("%s: stub: arg=%p\n", __func__, arg);
	Legacy *l = arg;

	Legacy_load_cb(l, custom_event);

	return NULL;
}

extern Legacy *legacy;

static void globals_cleanup(void)
{
	Assets_free();
	Legacy_free(legacy);
	Str_free(&ini_path);
}

static bool SDL_MyCreateWindow(SDL_MyContext *ctx, const char *title, int w, int h, SDL_WindowFlags flags, int rw, int rh, SDL_RendererLogicalPresentation rmode, int vsync)
{
	SDL_DisplayID id = SDL_GetPrimaryDisplay();
	float scale = DEFAULT_CONTENT_SCALE;

	if (id) {
		float s = SDL_GetDisplayContentScale(id);
		if (s >= MIN_CONTENT_SCALE)
			scale = s;
	}

	w = (int)(scale * w);
	h = (int)(scale * h);

	SDL_Window *win = SDL_CreateWindow(title, w, h, flags);
	if (!win)
		goto fail_win;

	SDL_Renderer *gfx = SDL_CreateRenderer(win, "software");
	if (!gfx)
		goto fail_gfx;

	if (!SDL_SetRenderVSync(gfx, vsync))
		fprintf(stderr, "Cannot change vsync: %s\n", SDL_GetError());

	SDL_SetRenderLogicalPresentation(gfx, rw, rh, rmode);

	ctx->win = win;
	ctx->gfx = gfx;
	ctx->flags = flags;
	ctx->rw = rw;
	ctx->rh = rh;
	ctx->rmode = rmode;
	ctx->vsync = vsync;
	ctx->scale = scale;

	return true;

fail_gfx:
	SDL_DestroyWindow(win);
fail_win:
	return false;
}

static void SDL_DestroyMyContext(SDL_MyContext *ctx)
{
	SDL_DestroyRenderer(ctx->gfx);
	SDL_DestroyWindow(ctx->win);
}

int main(int argc, char **argv)
{
	win_find_local_ini();

	CachedText_init(&txt_setup); // TODO refactor into font cache
	unsigned loaded = Legacy_probe_files(legacy);
	printf("legacy flags: 0x%X\n", loaded);

	if (!SDL_Init(SDL_INIT_VIDEO)) {
		show_error("SDL_Init failed", SDL_GetError());
		return 1;
	}

	int ret = 1;
	parse_debug_argv(argc, argv);

	if (!SDL_MyCreateWindow(&sdl_ctx, "Open Age of Empires Remake SDL3", SETUP_WIDTH, SETUP_HEIGHT, 0, SETUP_WIDTH, SETUP_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX, 1)) {
		show_error("SDL_MyCreateWindow failed", SDL_GetError());
		goto fail_ctx;
	}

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

	display(sdl_ctx.gfx);

	custom_event = SDL_RegisterEvents(1);
	struct async_task *t = async_start(t_legacy_load, legacy);

	for (int running = 1; running;) {
		SDL_Event event;
		SDL_WaitEvent(&event);

		if (event_process_high_prio(&sdl_ctx, event, &running))
			continue;

		switch (event.type) {
		default:
			if (event.type == custom_event) {
				handle_custom_event(&sdl_ctx, event.user.code);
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
	SDL_DestroyMyContext(&sdl_ctx);
fail_ctx:
	SDL_Quit();
	globals_cleanup();

	return ret;
}
