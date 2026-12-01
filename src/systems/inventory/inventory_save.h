#ifndef QLCG_INVENTORY_SAVE_H
#define QLCG_INVENTORY_SAVE_H

#include "inventory.h"
#include "core/binary.h"
enum { INV_HEADER_BYTES = 6, INV_SAVE_VERSION = 6 };
bool inventory_has_custom_data(const Inventory *inv);
void inventory_save_fields(QlCodec *io, Inventory *inv);

#endif
