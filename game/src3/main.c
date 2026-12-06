#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3_ttf/SDL_ttf.h>

#include <stdio.h>
#include <stdint.h>
#include "../src/engine/endian.h"

#define DEFAULT_WIDTH 800
#define DEFAULT_HEIGHT 640

#define SETUP_WIDTH 270
#define SETUP_HEIGHT 120

#define SETUP_MENU_WIDTH 640
#define SETUP_MENU_HEIGHT 480

enum MenuState {
	kMenu_setup_init, // 0
	kMenu_setup_start // 1
} menu_state;

#if _WIN32
#include <Windows.h>

static void show_error(const char *title, const char *message)
{
	fprintf(stderr, "%s: %s\n", title, message);
	MessageBox(NULL, message, title, MB_ICONERROR | MB_OK);
}
#else
#include <SDL3/SDL_messagebox.h>

static void show_error(const char *title, const char *message)
{
	fprintf(stderr, "%s: %s\n", title, message);
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, message, NULL);
}
#endif

struct CachedText {
	SDL_Color col;
	SDL_Texture *tex;
} txt_setup;

static void CachedTextFree(struct CachedText *txt)
{
	if (txt->tex)
		SDL_DestroyTexture(txt->tex);
}

static void display(SDL_Renderer *gfx)
{
	SDL_SetRenderDrawColor(gfx, 128, 128, 128, SDL_ALPHA_OPAQUE);
	SDL_RenderClear(gfx);

	if (txt_setup.tex) {
		float w, h;
		SDL_GetTextureSize(txt_setup.tex, &w, &h);
		SDL_FRect dst = { 68, 40, w, h };

		SDL_RenderTexture(gfx, txt_setup.tex, NULL, &dst);
	} else {
		// TODO load font later or remove completely?
		SDL_SetRenderDrawColor(gfx, 0, 0, 0, SDL_ALPHA_OPAQUE);
		SDL_RenderDebugText(gfx, 68, 40, "Setup is initializing. This may take a few minutes");
	}

	SDL_RenderPresent(gfx);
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

static void parse_setup(void)
{
#if _WIN32
	LARGE_INTEGER file_size;
	HANDLE file = CreateFile("MSAoE.exe", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

	if (file == INVALID_HANDLE_VALUE) {
		// ignore, maybe try another file
		return;
	}

	if (!GetFileSizeEx(file, &file_size)) {
		// TODO print error
		goto free_handle;
	}

	if (file_size.QuadPart == 0) {
		// file is empty
		goto free_handle;
	}

	HANDLE mapping = CreateFileMapping(file, NULL, PAGE_READONLY, 0, 0, NULL);
	if (!mapping) {
		// cannot map file, too big? OOM?
		goto free_handle;
	}

	LPVOID data = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, file_size.QuadPart);
	if (!data) {
		goto free_mapping;
	}

	parse_pe(data, file_size.QuadPart);

	UnmapViewOfFile(data);

free_mapping:
	CloseHandle(mapping);
free_handle:
	CloseHandle(file);
#endif
}

int main(int argc, char **argv)
{
	parse_setup();

	if (!SDL_Init(SDL_INIT_VIDEO)) {
		show_error("SDL_Init failed", SDL_GetError());
		return 1;
	}

	int ret = 1;
	SDL_Window *win = SDL_CreateWindow("Open Age of Empires Remake SDL3", SETUP_WIDTH, SETUP_HEIGHT, 0);
	SDL_Renderer *gfx = NULL;
	
	if (!win) {
		show_error("SDL_CreateWindow failed", SDL_GetError());
		goto fail;
	}

	unsigned count = SDL_GetNumRenderDrivers();
	for (unsigned i = 0; i < count; ++i) {
		printf("driver %u: %s\n", i, SDL_GetRenderDriver(i));
	}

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

	TTF_Font *fnt = TTF_OpenFont("C:\\Windows\\Fonts\\SSERIFE.FON", 10.0f);// SSERIFE.FON // segoeui.ttf", 12.0f);
	if (!fnt) {
		show_error("TTF_OpenFont failed", SDL_GetError());
		goto fail;
	}

	SDL_Surface *surf = TTF_RenderText_Blended_Wrapped(fnt, "Setup is initializing. This may take a few minutes", 0, (SDL_Color) { 0, 0, 0, SDL_ALPHA_OPAQUE }, SETUP_WIDTH - 68);
	if (!surf) {
		show_error("Cannot render text", SDL_GetError());
		goto fail;
	}

	txt_setup.tex = SDL_CreateTextureFromSurface(gfx, surf);

	float w, h;
	SDL_GetTextureSize(txt_setup.tex, &w, &h);

	if (!txt_setup.tex)
		show_error("Cannot create texture", SDL_GetError());

	SDL_DestroySurface(surf);

	TTF_CloseFont(fnt);

	display(gfx);

	for (int running = 1; running;) {
		SDL_Event event;
		SDL_WaitEvent(&event);

		switch (event.type) {
		case SDL_EVENT_QUIT:
			running = 0;
			break;
		case SDL_EVENT_KEY_UP:
			if (event.key.scancode == SDL_SCANCODE_F11) {
				Uint64 v = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN;
				SDL_SetWindowFullscreen(win, v == 0);
				display(gfx);
			}
			break;
		}
	}

	ret = 0;

fail_ttf:
	CachedTextFree(&txt_setup);

	TTF_Quit();
fail:
	if (gfx)
		SDL_DestroyRenderer(gfx);
	if (win)
		SDL_DestroyWindow(win);

	SDL_Quit();
	return ret;
}