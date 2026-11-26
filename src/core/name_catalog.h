#ifndef QLCG_NAME_CATALOG_H
#define QLCG_NAME_CATALOG_H

#include <stdint.h>

const char *qlcg_builtin_flag_text(const char *culture, const char *key);
const char *qlcg_builtin_flag_place_name(int locale, uint32_t draw);

#endif
