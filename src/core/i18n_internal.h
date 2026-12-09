/* 国际化内置词表内部契约 */
#ifndef QLCG_I18N_INTERNAL_H
#define QLCG_I18N_INTERNAL_H

#include "i18n.h"
#include <stddef.h>

typedef struct {
    const char *key;
    const char *zh;
    const char *en;
} BuiltinPair;

typedef struct {
    const char *simplified;
    const char *traditional;
} ZhSpelling;

extern const BuiltinPair qlcg_i18n_builtin[];
extern const int qlcg_i18n_builtin_count;
extern const ZhSpelling qlcg_i18n_zh_hant[];
extern const size_t qlcg_i18n_zh_hant_count;

int qlcg_i18n_compare_spelling(const void *key, const void *entry);
int qlcg_i18n_next_format_arg(const char **text);
bool qlcg_i18n_same_format_args(const char *source, const char *translation, int arg);

#endif
