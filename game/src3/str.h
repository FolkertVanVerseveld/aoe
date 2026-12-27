#ifndef AOE_STR_H
#define AOE_STR_H 1

#include <stdbool.h>

typedef struct str {
	char *data;
	unsigned count, cap;
} Str;

#define STR_INIT { NULL, 0, 0 }

bool str_init_s(Str *s, const char *str);
void str_free(Str *s);

#endif