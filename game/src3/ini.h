#ifndef AOE_INI_H
#define AOE_INI_H 1

#include <stdint.h>

struct io_ini;
typedef struct io_ini IO_ini;

enum ini_kvType {
	kv_unknown,
	kv_str,
	kv_int,
	kv_double,
};

typedef struct ini_kv {
	char *section, *key;
	union ini_val {
		char *str;
		int64_t i64;
		double dbl;
	} val;
	unsigned type;
} Ini_keyval;

IO_ini *io_ini_open(const char *path);
// Key and value remain valid until the next call. Section names are literal.
Ini_keyval *io_ini_next(IO_ini *ini);
void io_ini_close(IO_ini *ini);

char *ini_scan_str(const Ini_keyval *kv);
double ini_scan_dbl(const Ini_keyval *kv, double def);

#endif
