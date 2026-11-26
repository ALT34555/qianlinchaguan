#ifndef QLCG_INVENTORY_SAVE_H
#define QLCG_INVENTORY_SAVE_H

#include "inventory.h"
#include "core/binary.h"

enum { INV_LEGACY_BYTES = 561, INV_HEADER_BYTES = 6 };
enum { INV_SAVE_LEGACY = 1, INV_SAVE_STACKS = 2, INV_SAVE_ROTATION = 3, INV_SAVE_WEAR = 4, INV_SAVE_AUTO_EAT = 5 };
unsigned inventory_save_version(const Inventory *inv);
void inventory_save_fields(QlCodec *io, Inventory *inv);
void inventory_save_fields_version(QlCodec *io, Inventory *inv, unsigned version);
void inventory_legacy_fields(QlCodec *io, Inventory *inv);
bool inventory_legacy_valid(const Inventory *inv);
bool inventory_uses_extended_fields(const Inventory *inv);

#endif
