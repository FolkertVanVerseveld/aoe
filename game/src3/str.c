#include "str.h"

#include <stdlib.h>
#include <string.h>
#include <limits.h>

bool str_init_s(Str *s, const char *str)
{
	size_t n = strlen(str);
	if (n >= UINT_MAX || !(s->data = malloc(n + 1)))
		return false;

	memcpy(s->data, str, n);
	s->count = s->cap = n;
	// always NUL terminate, don't rely on str..
	s->data[n] = '\0';

	return true;
}

void str_free(Str *s)
{
	if (s->cap)
		free(s->data);
}