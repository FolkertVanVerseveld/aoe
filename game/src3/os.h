#ifndef AOE_OS_H
#define AOE_OS_H 1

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

#endif