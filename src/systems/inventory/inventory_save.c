#include "inventory_save.h"
#include <string.h>

enum { PACK_START = INV_SLOT_COUNT + INV_POCKET_CELLS, AUTO_EAT_INDEX = 0x2000, WORN_INDEX = 0x4000, ROTATED_INDEX = 0x8000 };
_Static_assert((int)INV_CELL_COUNT < AUTO_EAT_INDEX, "inventory index range");
_Static_assert((int)INV_CELL_COUNT == (int)INV_LEGACY_BYTES, "legacy inventory cells");

typedef struct { uint8_t *item, *extra; } SavedCell;

static SavedCell cell_at(Inventory *inv, int i) {
    if (i < INV_SLOT_COUNT) return (SavedCell){&inv->equipped[i], NULL};
    if (i < PACK_START) {
        i -= INV_SLOT_COUNT;
        int y = i/INV_POCKET_W, x = i%INV_POCKET_W;
        return (SavedCell){&inv->pocket[y][x], &inv->pocket_extra[y][x]};
    }
    i -= PACK_START;
    int y = i/INV_MAX_W, x = i%INV_MAX_W;
    return (SavedCell){&inv->pack[y][x], &inv->pack_extra[y][x]};
}

bool inventory_legacy_valid(const Inventory *inv) {
    for (int i = 0; i < INV_SLOT_COUNT; ++i) if (inv->equipped[i] >= INV_BUILTIN_END) return false;
    for (int y = 0; y < INV_POCKET_H; ++y) for (int x = 0; x < INV_POCKET_W; ++x)
        if (inv->pocket[y][x] >= INV_BUILTIN_END) return false;
    for (int y = 0; y < INV_MAX_H; ++y) for (int x = 0; x < INV_MAX_W; ++x)
        if (inv->pack[y][x] >= INV_BUILTIN_END) return false;
    return inventory_validate(inv);
}

unsigned inventory_save_version(const Inventory *inv) {
    static const Inventory empty = {0};
    if (memcmp(inv->auto_eat,empty.auto_eat,sizeof(inv->auto_eat))) return INV_SAVE_AUTO_EAT;
    if (memcmp(inv->wear,empty.wear,sizeof(inv->wear))) return INV_SAVE_WEAR;
    if (memcmp(inv->rotated,empty.rotated,sizeof(inv->rotated))) return INV_SAVE_ROTATION;
    if (inv->capacity_g || memcmp(inv->pocket_extra,empty.pocket_extra,sizeof(inv->pocket_extra)) ||
        memcmp(inv->pack_extra,empty.pack_extra,sizeof(inv->pack_extra))) return INV_SAVE_STACKS;
    if (inventory_item_end() == INV_BUILTIN_END) return INV_SAVE_LEGACY;
    for (int i=0; i<INV_SLOT_COUNT; ++i) if (inv->equipped[i]>=INV_BUILTIN_END) return INV_SAVE_STACKS;
    for (int y=0; y<INV_POCKET_H; ++y) for (int x=0; x<INV_POCKET_W; ++x)
        if (inv->pocket[y][x]>=INV_BUILTIN_END) return INV_SAVE_STACKS;
    for (int y=0; y<INV_MAX_H; ++y) for (int x=0; x<INV_MAX_W; ++x)
        if (inv->pack[y][x]>=INV_BUILTIN_END) return INV_SAVE_STACKS;
    return INV_SAVE_LEGACY;
}

bool inventory_uses_extended_fields(const Inventory *inv) {
    return inventory_save_version(inv) > INV_SAVE_LEGACY;
}

void inventory_legacy_fields(QlCodec *io, Inventory *inv) {
    Inventory decoded = {0};
    Inventory *bag = io->reading ? &decoded : inv;
    if (!io->reading && (inventory_uses_extended_fields(bag) || !inventory_legacy_valid(bag))) {
        io->ok=false;
        return;
    }
    qlcg_io_bytes(io, bag->equipped, sizeof(bag->equipped));
    qlcg_io_bytes(io, bag->pocket, sizeof(bag->pocket));
    qlcg_io_bytes(io, bag->pack, sizeof(bag->pack));
    if (io->reading && io->ok) {
        if (inventory_legacy_valid(bag)) *inv = decoded;
        else io->ok = false;
    }
}

static void item_fields(QlCodec *io, SavedCell cell) {
    unsigned id = (unsigned)qlcg_io_uint(io, *cell.item < INV_BUILTIN_END ? *cell.item : 0, 1);
    if (!id) {
        char key[INV_ID_BYTES] = {0};
        if (!io->reading) strcpy(key, inventory_item_info((InventoryItem)*cell.item)->id);
        unsigned n = (unsigned)qlcg_io_uint(io, strlen(key), 1);
        if (!n || n >= sizeof(key)) { io->ok = false; return; }
        qlcg_io_bytes(io, key, n);
        id = inventory_item_find(key);
        if (!io->ok || strlen(key) != n || id < INV_BUILTIN_END) { io->ok = false; return; }
    } else if (id >= INV_BUILTIN_END) { io->ok = false; return; }
    unsigned extra = (unsigned)qlcg_io_uint(io, cell.extra ? *cell.extra : 0, 1);
    if ((!cell.extra && extra) || extra >= inventory_item_info((InventoryItem)id)->stack_limit) {
        io->ok = false; return;
    }
    if (io->reading) {
        *cell.item = (uint8_t)id;
        if (cell.extra) *cell.extra = (uint8_t)extra;
    }
}

void inventory_save_fields_version(QlCodec *io, Inventory *inv, unsigned version) {
    Inventory staged = {0};
    Inventory *bag = io->reading ? &staged : inv;
    if (!io->ok || version < INV_SAVE_STACKS || version > INV_SAVE_AUTO_EAT ||
        (!io->reading && !inventory_validate(bag))) { io->ok = false; return; }
    uint32_t capacity = (uint32_t)qlcg_io_uint(io, bag->capacity_g, 4);
    unsigned count = 0;
    if (!io->reading) for (int i = 0; i < INV_CELL_COUNT; ++i) count += *cell_at(bag, i).item != 0;
    count = (unsigned)qlcg_io_uint(io, count, 2);
    if (count > INV_CELL_COUNT) { io->ok = false; return; }
    int at = 0;
    for (unsigned n = 0; n < count && io->ok; ++n) {
        int encoded = 0;
        if (!io->reading) {
            while (!*cell_at(bag, at).item) ++at;
            encoded = at;
            int bit = at-INV_SLOT_COUNT;
            if (bit >= 0 && (bag->rotated[bit/8] & (1u << (bit%8)))) encoded |= ROTATED_INDEX;
            if (bag->wear[at]) encoded |= WORN_INDEX;
            if (bag->auto_eat[at/8] & (1u << (at%8))) encoded |= AUTO_EAT_INDEX;
        }
        encoded = (int)qlcg_io_uint(io, encoded, 2);
        int index = encoded & ~(ROTATED_INDEX|WORN_INDEX|AUTO_EAT_INDEX);
        if (index < at || index >= INV_CELL_COUNT) { io->ok = false; return; }
        if (encoded & ROTATED_INDEX) {
            int bit = index-INV_SLOT_COUNT;
            if (version < INV_SAVE_ROTATION || bit < 0) { io->ok = false; return; }
            if (io->reading) bag->rotated[bit/8] |= (uint8_t)(1u << (bit%8));
        }
        if (encoded & AUTO_EAT_INDEX) {
            if (version < INV_SAVE_AUTO_EAT) { io->ok = false; return; }
            if (io->reading) bag->auto_eat[index/8] |= (uint8_t)(1u << (index%8));
        }
        SavedCell cell = cell_at(bag,index);
        item_fields(io,cell);
        if ((encoded & AUTO_EAT_INDEX) && io->ok && !inventory_item_info((InventoryItem)*cell.item)->food) {
            io->ok = false; return;
        }
        if ((encoded & WORN_INDEX) && io->ok) {
            if (version < INV_SAVE_WEAR) { io->ok = false; return; }
            unsigned wear = (unsigned)qlcg_io_uint(io,bag->wear[index],2);
            if (!wear || wear > UINT8_MAX*INV_WEAR_POINT || (cell.extra && *cell.extra)) {
                io->ok = false;
                return;
            }
            if (io->reading) {
                unsigned limit = inventory_wear_limit(inventory_item_info((InventoryItem)*cell.item));
                if (*cell.item >= INV_BUILTIN_END && wear > limit) wear = limit;
                bag->wear[index] = (uint16_t)wear;
            }
        }
        at = index+1;
    }
    if (io->reading && io->ok) {
        staged.capacity_g = capacity;
        if (inventory_validate(&staged)) *inv = staged;
        else io->ok = false;
    }
}

void inventory_save_fields(QlCodec *io, Inventory *inv) {
    inventory_save_fields_version(io,inv,INV_SAVE_AUTO_EAT);
}
