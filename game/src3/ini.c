#include "ini.h"

#include <ctype.h>
#include <stdint.h>
#include <string.h>

#include "str.h"

bool io_ini_open(IO_ini *ini, const char *path)
{
	ini->section[0] = '\0';
	ini->file = fopen(path, "r");
	return ini->file != NULL;
}

void io_ini_close(IO_ini *ini)
{
	if (ini->file)
		fclose(ini->file);
	ini->file = NULL;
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

enum ini_kvType {
	kIT_unknown,
	kIT_str,
	kIT_int,
	kIT_double,
};

typedef struct ini_kv {
	Str key;
	union ini_val {
		Str str;
		int64_t i64;
		double  d;
	} val;
	unsigned val_type;
} Ini_keyval;

static bool ini_kv_set(Ini_keyval *kv, char *key, char *val)
{
	Str k = STR_INIT, v = STR_INIT;
	unsigned type = kIT_unknown;

	if (str_init_s(&k, key)) {
		// determine value type
		if (sscanf(val, "%lf", &kv->val.d) == 1) {
			type = kIT_double;
		} else if (sscanf(val, "%lld", &kv->val.i64) == 1) {
			type = kIT_int;
		} else if (str_init_s(&v, val)) {
			type = kIT_str;
			kv->val.str = v;
		}
	}

	if (type == kIT_unknown) {
		str_free(&v);
		str_free(&k);
		return false;
	}

	kv->key = k;
	kv->val_type = type;
	return true;
}

static inline void ini_kv_free(Ini_keyval *kv)
{
	str_free(&kv->val);
	str_free(&kv->key);
}

bool io_ini_next(IO_ini *ini)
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
			Ini_keyval kv;
			ini_kv_set(&kv, ini->key, ini->value);
			return true;
		}
	}
	return false;
}
