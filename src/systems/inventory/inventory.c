#include "inventory.h"
#include <string.h>

void inventory_reset(Inventory *inv) { memset(inv, 0, sizeof(*inv)); }

bool inventory_has_items(const Inventory *inv) {
    static const Inventory empty = {0};
    return memcmp(inv->equipped, empty.equipped, sizeof(inv->equipped)) ||
           memcmp(inv->pocket, empty.pocket, sizeof(inv->pocket)) ||
           memcmp(inv->pack, empty.pack, sizeof(inv->pack));
}

bool inventory_has_auto_eat(const Inventory *inv) {
    static const Inventory empty = {0};
    return memcmp(inv->auto_eat, empty.auto_eat, sizeof(inv->auto_eat)) != 0;
}

void inventory_grid_dimensions(const Inventory *inv, int grid, int *width, int *height) {
    *width = *height = 0;
    if (grid == INV_GRID_POCKET) {
        *width = INV_POCKET_W;
        *height = INV_POCKET_H;
    } else if (grid == INV_GRID_PACK) {
        const InventoryItemInfo *bag = inventory_item_info((InventoryItem)inv->equipped[INV_SLOT_PACK]);
        if (bag) { *width = bag->pack_width; *height = bag->pack_height; }
    }
}

static const uint8_t *grid_row(const Inventory *inv, int grid, int y) {
    return grid == INV_GRID_POCKET ? inv->pocket[y] : inv->pack[y];
}

static const uint8_t *extra_row(const Inventory *inv, int grid, int y) {
    return grid == INV_GRID_POCKET ? inv->pocket_extra[y] : inv->pack_extra[y];
}

InventorySize inventory_footprint(const InventoryItemInfo *info, bool rotated) {
    return rotated ? (InventorySize){info->height,info->width} : (InventorySize){info->width,info->height};
}

static int rotation_index(InventoryPosition p) {
    if (p.slot == INV_GRID_POCKET && (unsigned)p.x < INV_POCKET_W && (unsigned)p.y < INV_POCKET_H)
        return p.y*INV_POCKET_W+p.x;
    if (p.slot == INV_GRID_PACK && (unsigned)p.x < INV_MAX_W && (unsigned)p.y < INV_MAX_H)
        return INV_POCKET_CELLS+p.y*INV_MAX_W+p.x;
    return -1;
}

bool inventory_anchor_rotated(const Inventory *inv, InventoryPosition anchor) {
    int index = rotation_index(anchor);
    return index >= 0 && (inv->rotated[index/8] & (1u << (index%8))) != 0;
}

static int anchor_index(InventoryPosition p) {
    if (p.slot >= 0) return p.slot < INV_SLOT_COUNT ? p.slot : -1;
    int index = rotation_index(p);
    return index >= 0 ? INV_SLOT_COUNT+index : -1;
}

unsigned inventory_anchor_wear(const Inventory *inv, InventoryPosition anchor) {
    int index = anchor_index(anchor);
    return index >= 0 ? inv->wear[index] : 0;
}

bool inventory_anchor_auto_eat(const Inventory *inv, InventoryPosition anchor) {
    if (!inv) return false;
    int cell = anchor_index(anchor);
    return cell >= 0 && (inv->auto_eat[cell/8] & (1u << (cell%8))) != 0;
}

unsigned inventory_wear_limit(const InventoryItemInfo *info) {
    return info && !info->indestructible ? (unsigned)info->durability*INV_WEAR_POINT : 0;
}

InventoryItem inventory_grid_item(const Inventory *inv, int grid, int x, int y) {
    int width, height;
    inventory_grid_dimensions(inv, grid, &width, &height);
    if (x < 0 || y < 0 || x >= width || y >= height) return INV_ITEM_NONE;
    return (InventoryItem)grid_row(inv, grid, y)[x];
}

static int hook_count(const Inventory *inv, InventorySlot slot) {
    const InventoryItemInfo *garment = inventory_item_info((InventoryItem)inv->equipped[slot]);
    return garment ? garment->hooks : 0;
}

bool inventory_slot_enabled(const Inventory *inv, InventorySlot slot) {
    if ((unsigned)slot >= INV_SLOT_COUNT) return false;
    if (slot >= INV_SLOT_BODY_HOOK_1 && slot <= INV_SLOT_BODY_HOOK_3)
        return slot - INV_SLOT_BODY_HOOK_1 < hook_count(inv, INV_SLOT_BODY);
    if (slot == INV_SLOT_TOOL_1) return hook_count(inv, INV_SLOT_LEGS) >= 1;
    if (slot >= INV_SLOT_LEG_HOOK_2) return slot - INV_SLOT_LEG_HOOK_2 + 2 <= hook_count(inv, INV_SLOT_LEGS);
    return true;
}

InventoryItem inventory_equipped(const Inventory *inv, InventorySlot slot) {
    bool legacy = slot == INV_SLOT_BODY_HOOK_2 && inv->equipped[INV_SLOT_BODY] == INV_ITEM_LIFE_VEST;
    return legacy || inventory_slot_enabled(inv, slot) ? (InventoryItem)inv->equipped[slot] : INV_ITEM_NONE;
}

bool inventory_equipment_works(const Inventory *inv, InventorySlot slot) {
    InventoryItem item = inventory_equipped(inv,slot);
    if (!item) return false;
    unsigned limit = inventory_wear_limit(inventory_item_info(item));
    return !limit || inv->wear[slot] < limit;
}

InventorySlot inventory_active_slot(const Inventory *inv, InventoryItem item) {
    const InventoryItemInfo *info = inventory_item_info(item);
    if (!inv || !info) return INV_SLOT_COUNT;
    unsigned wear_limit=inventory_wear_limit(info);
    int slots=info->category<=INV_CATEGORY_ACCESSORIES ? INV_SLOT_MAIN_HAND : INV_SLOT_TOOL_1;
    for (int i=0;i<slots;++i)
        if (inventory_equipped(inv,(InventorySlot)i)==item && (!wear_limit || inv->wear[i]<wear_limit))
            return (InventorySlot)i;
    return INV_SLOT_COUNT;
}

bool inventory_has_equipped(const Inventory *inv, InventoryItem item) {
    return inventory_active_slot(inv,item) != INV_SLOT_COUNT;
}

void inventory_wear_equipped(Inventory *inv, InventorySlot slot, unsigned wear) {
    unsigned limit = inventory_wear_limit(inventory_item_info(inventory_equipped(inv,slot)));
    if (!limit || inv->wear[slot] >= limit) return;
    unsigned left = limit-inv->wear[slot];
    inv->wear[slot] += (uint16_t)(wear < left ? wear : left);
}

InventoryItem inventory_at(const Inventory *inv, InventoryPosition *p) {
    if (p->slot >= 0) return inventory_equipped(inv, (InventorySlot)p->slot);
    int w, h;
    inventory_grid_dimensions(inv, p->slot, &w, &h);
    if (p->x < 0 || p->y < 0 || p->x >= w || p->y >= h) return INV_ITEM_NONE;
    int max_w, max_h;
    inventory_item_max_footprint(&max_w, &max_h);
    int reach = max_w > max_h ? max_w : max_h;
    for (int y = p->y; y >= 0 && p->y-y < reach; --y) {
        const uint8_t *row = grid_row(inv, p->slot, y);
        for (int x = p->x; x >= 0 && p->x-x < reach; --x) {
            if (!row[x]) continue;
            const InventoryItemInfo *d = inventory_item_info((InventoryItem)row[x]);
            if (!d) continue;
            InventorySize size = inventory_footprint(d, inventory_anchor_rotated(inv,(InventoryPosition){x,y,p->slot}));
            if (p->x < x+size.width && p->y < y+size.height) {
                p->x = x; p->y = y;
                return (InventoryItem)row[x];
            }
        }
    }
    return INV_ITEM_NONE;
}

static unsigned anchor_quantity(const Inventory *inv, InventoryPosition p) {
    return p.slot >= 0 ? 1u : 1u + extra_row(inv, p.slot, p.y)[p.x];
}

unsigned inventory_quantity(const Inventory *inv, InventoryPosition p) {
    return inventory_at(inv, &p) ? anchor_quantity(inv, p) : 0;
}

typedef struct {
    InventoryItem item;
    unsigned quantity;
    uint16_t wear;
    bool rotated;
    bool auto_eat;
} ItemStack;

static ItemStack anchor_stack(const Inventory *inv, InventoryPosition p, InventoryItem item) {
    if (!item) return (ItemStack){0};
    return (ItemStack){item,anchor_quantity(inv,p),(uint16_t)inventory_anchor_wear(inv,p),
                       inventory_anchor_rotated(inv,p),inventory_anchor_auto_eat(inv,p)};
}

static void set_stack(Inventory *inv, InventoryPosition p, ItemStack stack) {
    uint8_t id = stack.quantity ? (uint8_t)stack.item : 0;
    uint8_t extra = id ? (uint8_t)(stack.quantity-1) : 0;
    int cell = anchor_index(p);
    const InventoryItemInfo *d = inventory_item_info((InventoryItem)id);
    inv->wear[cell] = id ? stack.wear : 0;
    uint8_t ebit = (uint8_t)(1u << (cell%8));
    if (id && d && d->food && stack.auto_eat) inv->auto_eat[cell/8] |= ebit;
    else inv->auto_eat[cell/8] &= (uint8_t)~ebit;
    if (p.slot >= 0) {
        inv->equipped[p.slot] = id;
        return;
    }
    int index = cell-INV_SLOT_COUNT;
    uint8_t bit = (uint8_t)(1u << (index%8));
    if (id && stack.rotated) inv->rotated[index/8] |= bit;
    else inv->rotated[index/8] &= (uint8_t)~bit;
    if (p.slot == INV_GRID_POCKET) {
        inv->pocket[p.y][p.x] = id;
        inv->pocket_extra[p.y][p.x] = extra;
    } else {
        inv->pack[p.y][p.x] = id;
        inv->pack_extra[p.y][p.x] = extra;
    }
}

bool inventory_set_auto_eat(Inventory *inv, InventoryPosition p, bool enabled) {
    if (!inv) return false;
    InventoryItem item = inventory_at(inv, &p);
    const InventoryItemInfo *d = inventory_item_info(item);
    if (!item || !d || !d->food) return false;
    int cell = anchor_index(p);
    if (cell < 0) return false;
    uint8_t bit = (uint8_t)(1u << (cell%8));
    if (enabled) inv->auto_eat[cell/8] |= bit;
    else inv->auto_eat[cell/8] &= (uint8_t)~bit;
    return true;
}

uint64_t inventory_weight_g(const Inventory *inv) {
    uint64_t total = 0;
    for (int i = 0; i < INV_SLOT_COUNT; ++i) {
        const InventoryItemInfo *d = inventory_item_info((InventoryItem)inv->equipped[i]);
        if (d) total += d->weight_g;
    }
    for (int grid = INV_GRID_POCKET; grid >= INV_GRID_PACK; --grid) {
        int w, h;
        inventory_grid_dimensions(inv, grid, &w, &h);
        for (int y = 0; y < h; ++y) {
            const uint8_t *row = grid_row(inv, grid, y), *extra = extra_row(inv, grid, y);
            for (int x = 0; x < w; ++x) if (row[x]) {
                const InventoryItemInfo *d = inventory_item_info((InventoryItem)row[x]);
                if (d) total += (uint64_t)d->weight_g * (1u + extra[x]);
            }
        }
    }
    return total;
}

uint32_t inventory_capacity_g(const Inventory *inv) {
    return inv->capacity_g ? inv->capacity_g : INV_DEFAULT_CAPACITY_G;
}

bool inventory_overloaded(const Inventory *inv) {
    return inventory_weight_g(inv) >= inventory_capacity_g(inv);
}

bool inventory_scope_applies(InventoryScope scope, bool self, bool own_faction) {
    return scope == INV_SCOPE_ALL || (scope == INV_SCOPE_SELF && self) ||
           (scope == INV_SCOPE_FACTION && (self || own_faction));
}

bool inventory_movement_blocked(const Inventory *inv, InventoryScope scope, bool self, bool own_faction) {
    return !inventory_scope_applies(scope,self,own_faction) && inventory_overloaded(inv);
}

typedef struct {
    int width, height;
    uint32_t rows[INV_MAX_H];
} GridLayout;

static uint32_t footprint(int x, int w) { return ((1u << w)-1u) << x; }

static bool area_free(const GridLayout *layout, int y, int h, uint32_t mask) {
    for (int i = y; i < y+h; ++i) if (layout->rows[i] & mask) return false;
    return true;
}

static void occupy(GridLayout *layout, int y, int h, uint32_t mask) {
    for (int i = y; i < y+h; ++i) layout->rows[i] |= mask;
}

static bool grid_layout(const Inventory *inv, int grid, GridLayout *layout) {
    *layout = (GridLayout){0};
    inventory_grid_dimensions(inv, grid, &layout->width, &layout->height);
    int rows = grid == INV_GRID_POCKET ? INV_POCKET_H : INV_MAX_H;
    int columns = grid == INV_GRID_POCKET ? INV_POCKET_W : INV_MAX_W;
    for (int y = 0; y < rows; ++y) {
        const uint8_t *row = grid_row(inv, grid, y), *extra = extra_row(inv, grid, y);
        const uint16_t *wear = inv->wear+anchor_index((InventoryPosition){0,y,grid});
        for (int x = 0; x < columns; ++x) {
            InventoryPosition pos = {x,y,grid};
            bool rotated = inventory_anchor_rotated(inv,pos);
            bool ae = inventory_anchor_auto_eat(inv,pos);
            if (!row[x]) { if (extra[x] || rotated || wear[x] || ae) return false; continue; }
            const InventoryItemInfo *d = inventory_item_info((InventoryItem)row[x]);
            if (!d || extra[x] >= d->stack_limit || (wear[x] && (extra[x] || wear[x]>inventory_wear_limit(d))) ||
                (ae && !d->food)) return false;
            InventorySize size = inventory_footprint(d,rotated);
            if (x+size.width > layout->width || y+size.height > layout->height) return false;
            uint32_t mask = footprint(x, size.width);
            if (!area_free(layout, y, size.height, mask)) return false;
            occupy(layout, y, size.height, mask);
        }
    }
    return true;
}

bool inventory_validate(const Inventory *inv) {
    for (int i = 0; i < INV_SLOT_COUNT; ++i) {
        const InventoryItemInfo *d = inventory_item_info((InventoryItem)inv->equipped[i]);
        bool ae = inventory_anchor_auto_eat(inv,(InventoryPosition){0,0,i});
        if (inv->wear[i] > inventory_wear_limit(d)) return false;
        if (ae && (!inv->equipped[i] || !d || !d->food)) return false;
        if (inv->equipped[i] && (!d || !(d->slots & (1u << i)) || !inventory_equipped(inv,(InventorySlot)i)))
            return false;
    }
    GridLayout layout;
    return grid_layout(inv, INV_GRID_POCKET, &layout) && grid_layout(inv, INV_GRID_PACK, &layout);
}

static unsigned fill_stacks(Inventory *inv, int grid, InventoryItem item, unsigned limit, unsigned count) {
    int w, h;
    unsigned added = 0;
    inventory_grid_dimensions(inv, grid, &w, &h);
    for (int y = 0; y < h && added < count; ++y) {
        const uint8_t *row = grid_row(inv, grid, y), *extra = extra_row(inv, grid, y);
        for (int x = 0; x < w && added < count; ++x) if (row[x] == item) {
            unsigned n = 1u + extra[x];
            InventoryPosition p = {x,y,grid};
            if (n >= limit || inventory_anchor_wear(inv,p)) continue;
            unsigned take = limit-n < count-added ? limit-n : count-added;
            set_stack(inv,p,(ItemStack){item,n+take,0,inventory_anchor_rotated(inv,p),inventory_anchor_auto_eat(inv,p)});
            added += take;
        }
    }
    return added;
}

static unsigned place_stacks(Inventory *inv, int grid, const InventoryItemInfo *d,
                             ItemStack stack, GridLayout *layout) {
    unsigned count = stack.quantity, added = 0;
    InventorySize size = inventory_footprint(d,stack.rotated);
    for (int y = 0; y+size.height <= layout->height && added < count; ++y) {
        for (int x = 0; x+size.width <= layout->width && added < count; ++x) {
            uint32_t mask = footprint(x, size.width);
            if (!area_free(layout, y, size.height, mask)) continue;
            stack.quantity = count-added < d->stack_limit ? count-added : d->stack_limit;
            occupy(layout, y, size.height, mask);
            set_stack(inv,(InventoryPosition){x,y,grid},stack);
            added += stack.quantity;
        }
    }
    return added;
}

static unsigned add_stacks(Inventory *inv, ItemStack stack) {
    const InventoryItemInfo *d = inventory_item_info(stack.item);
    unsigned count = stack.quantity;
    if (!d || !count) return 0;
    unsigned added = 0;
    if (d->stack_limit > 1 && !stack.wear)
        for (int g = INV_GRID_POCKET; g >= INV_GRID_PACK && added < count; --g)
            added += fill_stacks(inv,g,stack.item,d->stack_limit,count-added);
    for (int g = INV_GRID_POCKET; g >= INV_GRID_PACK && added < count; --g) {
        GridLayout layout;
        if (!grid_layout(inv, g, &layout)) continue;
        stack.quantity = count-added;
        bool preferred = stack.rotated;
        added += place_stacks(inv,g,d,stack,&layout);
        if (added < count && d->width != d->height) {
            stack.quantity = count-added;
            stack.rotated = !preferred;
            added += place_stacks(inv,g,d,stack,&layout);
            stack.rotated = preferred;
        }
    }
    return added;
}

unsigned inventory_add_count(Inventory *inv, InventoryItem item, unsigned count) {
    return add_stacks(inv,(ItemStack){.item=item,.quantity=count});
}

unsigned inventory_add_worn(Inventory *inv, InventoryItem item, unsigned count, uint16_t wear) {
    const InventoryItemInfo *d = inventory_item_info(item);
    if (!inv || !d || !count) return 0;
    unsigned limit = inventory_wear_limit(d);
    if (!limit || wear == 0) return inventory_add_count(inv, item, count);
    if (wear > limit) wear = (uint16_t)limit;
    unsigned added = 0;
    for (unsigned i = 0; i < count; ++i) {
        if (!add_stacks(inv, (ItemStack){.item=item,.quantity=1,.wear=wear})) break;
        ++added;
    }
    return added;
}

unsigned inventory_take_stack(Inventory *inv, InventoryPosition p, unsigned max_count,
                              InventoryItem *out_item, uint16_t *out_wear) {
    if (out_item) *out_item = INV_ITEM_NONE;
    if (out_wear) *out_wear = 0;
    if (!inv) return 0;
    InventoryItem item = inventory_at(inv, &p);
    if (!item) return 0;
    ItemStack stack = anchor_stack(inv, p, item);
    unsigned take = (!max_count || max_count > stack.quantity) ? stack.quantity : max_count;
    stack.quantity -= take;
    if (p.slot >= 0) {
        Inventory next = *inv;
        set_stack(&next, p, stack);
        if (!inventory_validate(&next)) return 0;
        *inv = next;
    } else {
        set_stack(inv, p, stack);
    }
    if (out_item) *out_item = item;
    if (out_wear) *out_wear = stack.wear;
    return take;
}

bool inventory_add(Inventory *inv, InventoryItem item) { return inventory_add_count(inv, item, 1) == 1; }

void inventory_seed_survival(Inventory *inv) {
    inventory_reset(inv);
    inv->equipped[INV_SLOT_PACK] = INV_ITEM_SMALL_PACK;
    for (int i = INV_ITEM_MEDIUM_PACK; i <= INV_ITEM_KNIFE; ++i) inventory_add(inv, (InventoryItem)i);
    inventory_add(inv, INV_ITEM_SAPLING);
    const InventoryItem weapons[] = {INV_ITEM_MACHETE, INV_ITEM_SPEAR, INV_ITEM_HALBERD};
    GridLayout layout;
    grid_layout(inv, INV_GRID_PACK, &layout);
    for (unsigned i = 0; i < sizeof(weapons)/sizeof(*weapons); ++i)
        place_stacks(inv,INV_GRID_PACK,inventory_item_info(weapons[i]),
                     (ItemStack){.item=weapons[i],.quantity=1},&layout);
}

bool inventory_sort_grid(Inventory *inv, int grid) {
    int w, h;
    inventory_grid_dimensions(inv, grid, &w, &h);
    if (!w || !inventory_validate(inv)) return false;
    unsigned counts[INV_ITEM_COUNT][2][2] = {0};
    struct { uint16_t wear, next; bool rotated, auto_eat; } worn[INV_MAX_W*INV_MAX_H+1];
    uint16_t first_worn[INV_ITEM_COUNT] = {0}, worn_count = 0;
    Inventory next = *inv;
    for (int y = 0; y < h; ++y) {
        const uint8_t *row = grid_row(inv, grid, y);
        for (int x = 0; x < w; ++x) if (row[x]) {
            InventoryPosition p = {x,y,grid};
            ItemStack stack = anchor_stack(inv,p,(InventoryItem)row[x]);
            if (stack.wear) {
                ++worn_count;
                worn[worn_count].wear = stack.wear;
                worn[worn_count].next = first_worn[stack.item];
                worn[worn_count].rotated = stack.rotated;
                worn[worn_count].auto_eat = stack.auto_eat;
                first_worn[stack.item] = worn_count;
            } else counts[stack.item][stack.auto_eat][stack.rotated] += stack.quantity;
            set_stack(&next,p,(ItemStack){0});
        }
    }
    GridLayout layout = {.width=w,.height=h};
    int order[INV_ITEM_COUNT], areas[INV_ITEM_COUNT], used = 0;
    for (int i = 1; i < inventory_item_end(); ++i) {
        const unsigned (*groups)[2] = counts[i];
        if (!groups[0][0] && !groups[0][1] && !groups[1][0] && !groups[1][1] && !first_worn[i]) continue;
        const InventoryItemInfo *d = inventory_item_info((InventoryItem)i);
        int area = d->width*d->height, j = used++;
        while (j && areas[j-1] < area) { order[j] = order[j-1]; areas[j] = areas[j-1]; --j; }
        order[j] = i; areas[j] = area;
    }
    for (int j = 0; j < used; ++j) {
        InventoryItem i = (InventoryItem)order[j];
        const InventoryItemInfo *d = inventory_item_info(i);
        for (int marked = 0; marked < 2; ++marked) {
            unsigned *group = counts[i][marked];
            unsigned tail = group[0] % d->stack_limit;
            if (tail && group[1]) {
                unsigned room = d->stack_limit-tail;
                unsigned merge = group[1] < room ? group[1] : room;
                group[0] += merge;
                group[1] -= merge;
            }
            for (int r = 0; r < 2; ++r) if (group[r]) {
                ItemStack stack = {.item=i,.quantity=group[r],.rotated=r != 0,.auto_eat=marked != 0};
                if (place_stacks(&next,grid,d,stack,&layout) != stack.quantity) return false;
            }
        }
        for (uint16_t k = first_worn[i]; k; k = worn[k].next) {
            ItemStack stack = {i,1,worn[k].wear,worn[k].rotated,worn[k].auto_eat};
            if (!place_stacks(&next,grid,d,stack,&layout)) return false;
        }
    }
    *inv = next;
    return true;
}

bool inventory_grid_destination_turned(const Inventory *inv, int grid, InventoryPosition from, bool turn,
                                       InventoryPosition *out) {
    InventoryItem item = inventory_at(inv, &from);
    const InventoryItemInfo *d = inventory_item_info(item);
    int w, h;
    inventory_grid_dimensions(inv, grid, &w, &h);
    if (!d || !w || from.slot == INV_SLOT_PACK) return false;
    if (d->stack_limit > 1 && !inventory_anchor_wear(inv,from))
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            InventoryPosition candidate = {x,y,grid};
            if (from.slot == grid && from.x == x && from.y == y) continue;
            if (grid_row(inv, grid, y)[x] == item && 1u+extra_row(inv, grid, y)[x] < d->stack_limit &&
                !inventory_anchor_wear(inv,candidate)) {
                *out = candidate;
                return true;
            }
        }
    GridLayout layout;
    if (!grid_layout(inv, grid, &layout)) return false;
    InventorySize size = inventory_footprint(d,inventory_anchor_rotated(inv,from) != turn);
    for (int y = 0; y+size.height <= h; ++y) for (int x = 0; x+size.width <= w; ++x)
        if (area_free(&layout, y, size.height, footprint(x, size.width))) {
            *out = (InventoryPosition){x,y,grid};
            return true;
        }
    return false;
}

bool inventory_grid_destination(const Inventory *inv, int grid, InventoryPosition from, InventoryPosition *out) {
    return inventory_grid_destination_turned(inv,grid,from,false,out);
}

static bool same_position(InventoryPosition a, InventoryPosition b) {
    return a.slot == b.slot && (a.slot >= 0 || (a.x == b.x && a.y == b.y));
}

static bool valid_destination(const Inventory *inv, InventoryPosition p) {
    if (p.slot >= 0) return inventory_slot_enabled(inv, (InventorySlot)p.slot);
    int w, h;
    inventory_grid_dimensions(inv, p.slot, &w, &h);
    return p.x >= 0 && p.y >= 0 && p.x < w && p.y < h;
}

bool inventory_add_at(Inventory *inv, InventoryItem item, InventoryPosition to, bool rotated) {
    const InventoryItemInfo *info = inventory_item_info(item);
    if (!info || to.slot >= 0 || !valid_destination(inv,to)) return false;
    InventoryItem previous = inventory_at(inv,&to);
    ItemStack stack = {.item=item,.quantity=1,.rotated=rotated};
    if (previous) {
        if (previous != item) return false;
        stack = anchor_stack(inv,to,previous);
        if (stack.wear || stack.quantity >= info->stack_limit) return false;
        ++stack.quantity;
    } else {
        GridLayout layout;
        InventorySize size = inventory_footprint(info,rotated);
        if (!grid_layout(inv,to.slot,&layout) ||
            to.x+size.width > layout.width || to.y+size.height > layout.height ||
            !area_free(&layout,to.y,size.height,footprint(to.x,size.width))) return false;
    }
    set_stack(inv,to,stack);
    return true;
}

bool inventory_move_turned(Inventory *inv, InventoryPosition from, InventoryPosition to, bool turn) {
    InventoryItem item = inventory_at(inv, &from);
    if (!item || !valid_destination(inv, to)) return false;
    InventoryPosition dest = to;
    InventoryItem previous = inventory_at(inv, &dest);
    if (from.slot == INV_SLOT_BODY_HOOK_2 && !inventory_slot_enabled(inv, INV_SLOT_BODY_HOOK_2) && previous)
        return false;
    bool source_rotated = inventory_anchor_rotated(inv,from);
    const InventoryItemInfo *d = inventory_item_info(item);
    bool rotated = source_rotated != turn;
    if (same_position(from, to) && (to.slot >= 0 || source_rotated == rotated)) return true;
    if (same_position(from, dest)) { previous = INV_ITEM_NONE; dest = to; }
    ItemStack moving = anchor_stack(inv,from,item);
    ItemStack occupied = anchor_stack(inv,dest,previous);
    Inventory next = *inv;
    if (previous == item && d->stack_limit > 1 && !moving.wear && !occupied.wear) {
        unsigned limit = dest.slot < 0 ? d->stack_limit : 1;
        if (occupied.quantity >= limit) return limit == 1 && moving.quantity == 1;
        unsigned room = limit-occupied.quantity;
        unsigned transfer = moving.quantity < room ? moving.quantity : room;
        occupied.quantity += transfer;
        occupied.auto_eat = occupied.auto_eat || moving.auto_eat;
        moving.quantity -= transfer;
        set_stack(&next,dest,occupied);
        set_stack(&next,from,moving);
    } else {
        ItemStack replacement = occupied, incoming = moving;
        if (from.slot >= 0 && occupied.quantity) replacement.quantity = 1;
        if (dest.slot >= 0) incoming.quantity = 1;
        incoming.rotated = rotated;
        set_stack(&next,from,replacement);
        set_stack(&next,dest,incoming);
        if (dest.slot >= 0 && moving.quantity > 1) {
            --moving.quantity;
            if (!previous) set_stack(&next,from,moving);
            else if (add_stacks(&next,moving) != moving.quantity) return false;
        }
        if (from.slot >= 0 && occupied.quantity > 1) {
            --occupied.quantity;
            if (add_stacks(&next,occupied) != occupied.quantity) return false;
        }
    }
    if (!inventory_validate(&next)) return false;
    *inv = next;
    return true;
}

bool inventory_move(Inventory *inv, InventoryPosition from, InventoryPosition to) {
    return inventory_move_turned(inv,from,to,false);
}

bool inventory_discard(Inventory *inv, InventoryPosition p) {
    InventoryItem item = inventory_at(inv, &p);
    if (!item) return false;
    ItemStack stack = anchor_stack(inv,p,item);
    --stack.quantity;
    if (p.slot < 0) {
        set_stack(inv,p,stack);
        return true;
    }
    Inventory next = *inv;
    set_stack(&next,p,stack);
    if (!inventory_validate(&next)) return false;
    *inv = next;
    return true;
}

bool inventory_transfer_one(Inventory *source, InventoryPosition p, Inventory *destination) {
    if (!source || !destination || source == destination) return false;
    InventoryItem item = inventory_at(source,&p);
    if (!item) return false;
    ItemStack stack = anchor_stack(source,p,item);
    stack.quantity = 1;
    stack.auto_eat = false;
    Inventory next = *source;
    if (!inventory_discard(&next,p) || !add_stacks(destination,stack)) return false;
    *source = next;
    return true;
}

static void add_choice(InventoryChoice choices[], InventoryItem item, InventoryPosition p, unsigned n) {
    if (!choices[item].count) choices[item].first = p;
    choices[item].count += (int)n;
}

void inventory_choices(const Inventory *inv, InventoryChoice choices[INV_ITEM_COUNT]) {
    memset(choices, 0, INV_ITEM_COUNT*sizeof(*choices));
    for (int grid = INV_GRID_POCKET; grid >= INV_GRID_PACK; --grid) {
        int w, h;
        inventory_grid_dimensions(inv, grid, &w, &h);
        for (int y = 0; y < h; ++y) {
            const uint8_t *row = grid_row(inv, grid, y), *extra = extra_row(inv, grid, y);
            for (int x = 0; x < w; ++x) if (row[x])
                add_choice(choices, (InventoryItem)row[x], (InventoryPosition){x,y,grid}, 1u+extra[x]);
        }
    }
    for (int i = 0; i < INV_SLOT_COUNT; ++i) {
        InventoryItem item = inventory_equipped(inv, (InventorySlot)i);
        if (!item) continue;
        Inventory copy = *inv;
        InventoryPosition p = {0,0,i};
        if (inventory_discard(&copy, p)) add_choice(choices, item, p, 1);
    }
}

bool inventory_craft_torch(Inventory *inv) {
    if (!inv || inventory_equipped(inv, INV_SLOT_MAIN_HAND) != INV_ITEM_COAL) return false;
    InventoryChoice choices[INV_ITEM_COUNT];
    inventory_choices(inv, choices);
    if (!choices[INV_ITEM_WOOD].count) return false;
    Inventory next = *inv;
    if (!inventory_discard(&next, choices[INV_ITEM_WOOD].first)) return false;
    set_stack(&next,(InventoryPosition){.slot=INV_SLOT_MAIN_HAND},(ItemStack){.item=INV_ITEM_TORCH,.quantity=1});
    if (!inventory_validate(&next)) return false;
    *inv = next;
    return true;
}
