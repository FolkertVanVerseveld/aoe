#ifndef AOE_INI_H
#define AOE_INI_H 1

#include <stdbool.h>
#include <stdio.h>

#define IO_INI_LINE_SIZE 4096

typedef struct io_ini {
	FILE *file;
	char section[128];
	char line[IO_INI_LINE_SIZE];
	char *key;
	char *value;
} IO_ini;

bool io_ini_open(IO_ini *ini, const char *path);
// Key and value remain valid until the next call. Section names are literal.
bool io_ini_next(IO_ini *ini);
void io_ini_close(IO_ini *ini);

#endif
