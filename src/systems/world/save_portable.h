#ifndef QLCG_SAVE_PORTABLE_H
#define QLCG_SAVE_PORTABLE_H
#include "save_fields.h"
enum { QLCG_FACTION_SAVE_VERSION=17 };
long qlcg_portable_header_size(void);
bool qlcg_portable_header_write(FILE *file, const SaveSlotInfo *slot);
bool qlcg_portable_header_read(FILE *file, SaveSlotInfo *slot, long limit);
typedef struct {
    long offset;
    size_t size;
    uint32_t crc;
} QlcgSaveSection;
typedef struct {
    QlcgSaveSection sections[2][QLCG_SAVE_SLOT_COUNT];
} QlcgSaveShares;
bool qlcg_portable_body_write(FILE *file, const MacroWorld *world);
bool qlcg_portable_body_write_shared(FILE *file, const MacroWorld *world, QlcgSaveShares *shares);
bool qlcg_portable_body_copy(FILE *in, long limit, FILE *out, QlcgSaveShares *shares);
bool qlcg_portable_body_read(FILE *file, MacroWorld *world, const WorldCreatorOptions *opt, int deltas, long limit);
bool qlcg_portable_rivers(FILE *file, MacroWorld *world, long limit);
#endif
