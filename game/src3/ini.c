#include "ini.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "str.h"

#define IO_INI_LINE_SIZE 1024

typedef struct io_ini {
	FILE *file;
	char section[128];
	char line[IO_INI_LINE_SIZE];
	char *key, *value;
	Ini_keyval kv;
} IO_ini;

IO_ini *io_ini_open(const char *path)
{
	FILE *f;
	IO_ini *ini;

	if (!(f = fopen(path, "r")))
		return NULL;

	if (!(ini = malloc(sizeof *ini))) {
		fclose(f);
		return NULL;
	}

	ini->section[0] = '\0';
	ini->file = f;

	return ini;
}

void io_ini_close(IO_ini *ini)
{
	if (!ini)
		return;

	if (ini->file)
		fclose(ini->file);
	ini->file = NULL;

	free(ini);
}

static char *ltrim(char *s)
{
	while (isspace((unsigned char)*s))
		++s;

	return s;
}

static char *trim(char *s)
{
	s = ltrim(s);
	char *end = s + strlen(s);
	while (end > s && isspace((unsigned char)end[-1]))
		*--end = '\0';
	return s;
}

char *ini_scan_str(const Ini_keyval *kv)
{
	return kv->type == kv_str ? kv->val.str : NULL;
}

double ini_scan_dbl(const Ini_keyval *kv, double def)
{
	return kv->type == kv_double ? kv->val.dbl : def;
}

static void ini_kv_set(Ini_keyval *kv, char *section, char *key, char *val)
{
	kv->section = section;
	kv->key = key;

	// determine value type
	if (sscanf(val, "%lf", &kv->val.dbl) == 1) {
		kv->type = kv_double;
	} else if (sscanf(val, "%lld", &kv->val.i64) == 1) {
		kv->type = kv_int;
	} else {
		kv->type = kv_str;
		kv->val.str = val;
	}
}

Ini_keyval *io_ini_next(IO_ini *ini)
{
	while (fgets(ini->line, sizeof(ini->line), ini->file)) {
		if (!strchr(ini->line, '\n') && !feof(ini->file)) {
			int c;
			do {
				c = fgetc(ini->file);
			} while (c != '\n' && c != EOF);
			ini->section[0] = '\0';
			continue;
		}
		char *line = trim(ini->line);
		if (!*line || *line == ';' || *line == '#')
			continue;
		if (*line == '[') {
			ini->section[0] = '\0';
			char *end = strchr(line, ']');
			if (!end || end[1])
				continue;
			*end = '\0';
			char *name = trim(line + 1);
			if (strlen(name) < sizeof(ini->section))
				memcpy(ini->section, name, strlen(name) + 1);
			continue;
		}

		char *eq = strchr(line, '=');
		if (!eq)
			continue;
		*eq = '\0';
		ini->key = trim(line);
		ini->value = trim(eq + 1);
		if (*ini->key && *ini->value) {
			ini_kv_set(&ini->kv, ini->section, ini->key, ini->value);
			return &ini->kv;
		}
	}
	return NULL;
}
