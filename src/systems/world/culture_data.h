#ifndef QLCG_CULTURE_DATA_H
#define QLCG_CULTURE_DATA_H
#include "../../core/config.h"
#include <stdint.h>

enum { QLCG_CULTURE_LIMIT = MAX_FACTIONS };

typedef struct {
    int32_t origin_cx, origin_cz;
    char name[81], language[32];
    uint8_t expansion_willingness;
    struct {
        char ritual[81], festival[81];
        uint8_t month, day;
    } observances;
} QlcgCulture;

typedef struct {
    uint16_t count;
    QlcgCulture entries[QLCG_CULTURE_LIMIT];
} QlcgCultureSet;
#endif
