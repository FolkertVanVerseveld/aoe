#if _WIN32

#include "../../legacy.h"
#include "../../ui.h"

#include <stdarg.h>

#include <Windows.h>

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
	unsigned flags;

	// TODO add other drs files
	MappedFile drs;
};

Legacy legacy_win = {
	INVALID_HANDLE_VALUE,
	MAPPED_FILE_INIT,
	0,
	INVALID_HANDLE_VALUE,
	INVALID_HANDLE_VALUE,
	NULL,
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

unsigned Legacy_probe_files(Legacy *l)
{
	// Only official install will have an EULA
	// FIXME use SHGetKnownFolderPath FOLDERID_ProgramFiles
	// FIXME allow user to specify custom path(s) in config.ini
	HANDLE file = open_file_if_not_empty("C:\\Program Files (x86)\\Microsoft Games\\Age of Empires\\EULA.RTF", NULL);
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
	Assets_init(m->data, m->file_size); // FIXME extract this so this method can be called again

	if (!Assets_load(kMenu_main_menu))
		fprintf(stderr, "failed to load main menu\n");
}

void Legacy_load_cb(Legacy *l, Uint32 custom_event)
{
	printf("%s: stub: legacy=%p\n", __func__, l);

	if (l->flags & LF_OEM) {
		parse_oem(l);

		SDL_Event ev = { 0 };
		ev.type = custom_event;
		ev.user.code = 0; // TODO no hardcoded user.code
		SDL_PushEvent(&ev);
	}

	if (l->flags & LF_TRIAL) {
		// TODO read MSAoE
		// TODO push event
	}

	return NULL;
}

#endif