#define SLOT(s) (1u << INV_SLOT_##s)
#define HANDS (SLOT(MAIN_HAND) | SLOT(OFF_HAND))
#define ACCESSORIES (HANDS | SLOT(ACCESSORY_1) | SLOT(ACCESSORY_2) | SLOT(ACCESSORY_3))
#define TOOLS (HANDS | SLOT(TOOL_1) | SLOT(BODY_HOOK_1) | SLOT(BODY_HOOK_2) | SLOT(BODY_HOOK_3) | SLOT(LEG_HOOK_2) | SLOT(LEG_HOOK_3))
#define ITEM(symbol,key,w,h,limit,grams,group,mask,...) [INV_ITEM_##symbol] = { \
    .id="core:" #key, .name_key="inv.item." #key ".name", .model.base=INV_ITEM_##symbol, \
    .width=w, .height=h, .stack_limit=limit, .weight_g=grams, .category=INV_CATEGORY_##group, .slots=mask, __VA_ARGS__ }
#define HELP(key) .help_key="inv.item." #key ".help"

static const InventoryItemInfo builtin_items[INV_BUILTIN_END] = {
    ITEM(SMALL_PACK,small_pack,1,1,1,500,PACKS,SLOT(PACK)|HANDS, HELP(small_pack), .pack_width=10,.pack_height=16, .indestructible=true),
    ITEM(MEDIUM_PACK,medium_pack,1,1,1,900,PACKS,SLOT(PACK)|HANDS, HELP(medium_pack), .pack_width=15,.pack_height=20, .indestructible=true),
    ITEM(LARGE_PACK,large_pack,1,1,1,1400,PACKS,SLOT(PACK)|HANDS, HELP(large_pack), .pack_width=18,.pack_height=28, .indestructible=true),
    ITEM(HEADLAMP,headlamp,1,1,1,180,CLOTHING,SLOT(HEAD)|HANDS, HELP(headlamp), .durability=100, .armor_rating=6, .warmth=1),
    ITEM(LIFE_VEST,life_vest,1,1,1,600,CLOTHING,SLOT(BODY)|HANDS, HELP(life_vest), .hooks=1, .durability=160, .armor_rating=18, .warmth=5),
    ITEM(WITHERING_GLOVES,withering_gloves,1,1,1,120,CLOTHING,SLOT(HANDS)|HANDS, HELP(withering_gloves), .durability=120, .armor_rating=6, .warmth=2),
    ITEM(SPEED_PANTS,speed_pants,1,1,1,400,CLOTHING,SLOT(LEGS)|HANDS, HELP(speed_pants), .hooks=1, .durability=160, .armor_rating=12, .warmth=4),
    ITEM(TOOL_BELT,tool_belt,1,1,1,450,CLOTHING,SLOT(LEGS)|HANDS, HELP(tool_belt), .hooks=1, .indestructible=true, .armor_rating=4, .warmth=1),
    ITEM(SPRING_SHOES,spring_shoes,1,1,1,800,CLOTHING,SLOT(FEET)|HANDS, HELP(spring_shoes), .durability=120, .armor_rating=8, .warmth=2),
    ITEM(WINGS,wings,1,1,1,1300,ACCESSORIES,ACCESSORIES, HELP(wings), .durability=120),
    ITEM(STARGAZING_GLASSES,stargazing_glasses,1,1,1,100,ACCESSORIES,ACCESSORIES, HELP(stargazing_glasses), .durability=120),
    ITEM(NIGHT_VISION_GLASSES,night_vision_glasses,1,1,1,250,ACCESSORIES,ACCESSORIES, HELP(night_vision_glasses), .durability=100),
    ITEM(AQUATIC_RING,aquatic_ring,1,1,1,25,ACCESSORIES,ACCESSORIES, HELP(aquatic_ring), .durability=140),
    ITEM(HOE,hoe,2,1,1,1400,TOOLS,TOOLS, HELP(hoe), .durability=180, .attack_power=8, .attack_cooldown_ms=540, .attack_reach_m=2.8f, .damage_type=INV_DMG_BLUNT, .armor_pen=2),
    ITEM(SHOVEL,shovel,2,1,1,1800,TOOLS,TOOLS, HELP(shovel), .durability=180, .attack_power=8, .attack_cooldown_ms=560, .attack_reach_m=3.0f, .damage_type=INV_DMG_BLUNT, .armor_pen=2),
    ITEM(AXE,axe,2,1,1,1600,TOOLS,TOOLS, HELP(axe), .durability=160, .attack_power=12, .attack_cooldown_ms=650, .attack_reach_m=3.0f, .damage_type=INV_DMG_SLASH, .armor_pen=4),
    ITEM(PICKAXE,pickaxe,2,1,1,2400,TOOLS,TOOLS, HELP(pickaxe), .durability=200, .attack_power=11, .attack_cooldown_ms=680, .attack_reach_m=3.0f, .damage_type=INV_DMG_BLUNT, .armor_pen=8),
    ITEM(SICKLE,sickle,1,1,1,500,TOOLS,TOOLS, HELP(sickle), .durability=140, .attack_power=7, .attack_cooldown_ms=500, .attack_reach_m=2.5f, .damage_type=INV_DMG_SLASH),
    ITEM(LONGSWORD,longsword,3,1,1,1400,TOOLS,TOOLS, HELP(longsword), .durability=160, .attack_power=16, .attack_cooldown_ms=500, .attack_reach_m=3.6f, .damage_type=INV_DMG_SLASH, .armor_pen=5),
    ITEM(SHORTSWORD,shortsword,1,1,1,850,TOOLS,TOOLS, HELP(shortsword), .durability=140, .attack_power=11, .attack_cooldown_ms=400, .attack_reach_m=2.7f, .damage_type=INV_DMG_SLASH, .armor_pen=2),
    ITEM(KNIFE,knife,1,1,1,250,TOOLS,TOOLS, HELP(knife), .durability=100, .attack_power=7, .attack_cooldown_ms=340, .attack_reach_m=1.9f, .damage_type=INV_DMG_SLASH),
    ITEM(SOIL,soil,1,1,20,1000,MATERIALS,HANDS, HELP(soil), .materials=1),
    ITEM(WOOD,wood,1,1,10,2000,MATERIALS,HANDS, HELP(wood), .materials=3),
    ITEM(STONE,stone,1,1,10,1500,MATERIALS,HANDS, HELP(stone), .materials=3),
    ITEM(FIBER,fiber,1,1,50,50,MATERIALS,HANDS, HELP(fiber), .materials=1),
    ITEM(SAPLING,sapling,1,1,1,350,MATERIALS,HANDS, HELP(sapling)),
    ITEM(MACHETE,machete,2,1,1,950,TOOLS,TOOLS, HELP(machete), .durability=160, .attack_power=13, .attack_cooldown_ms=480, .attack_reach_m=2.6f, .damage_type=INV_DMG_SLASH, .armor_pen=2),
    ITEM(SPEAR,spear,5,1,1,1600,TOOLS,TOOLS, HELP(spear), .durability=150, .attack_power=17, .attack_cooldown_ms=580, .attack_reach_m=4.8f, .damage_type=INV_DMG_PIERCE, .armor_pen=12),
    ITEM(HALBERD,halberd,5,1,1,2500,TOOLS,TOOLS, HELP(halberd), .durability=190, .attack_power=26, .attack_cooldown_ms=760, .attack_reach_m=4.5f, .damage_type=INV_DMG_CLEAVE, .armor_pen=14),
    ITEM(GRAIN,grain,1,1,20,200,MATERIALS,HANDS, HELP(grain), .food=3, .food_satiety=240),
    ITEM(PRODUCE,produce,1,1,12,350,MATERIALS,HANDS, HELP(produce), .food=2, .food_satiety=180),
    ITEM(COAL,coal,1,1,16,650,MATERIALS,HANDS, .energy=CAVE_COAL_ENERGY),
    ITEM(COPPER_ORE,copper_ore,1,1,10,1800,MATERIALS,HANDS, .stock_id="ore.copper"),
    ITEM(IRON_ORE,iron_ore,1,1,10,2000,MATERIALS,HANDS, .stock_id="ore.iron"),
    ITEM(TORCH,torch,1,1,1,450,TOOLS,SLOT(MAIN_HAND), .model.grip={0,.19f,0}, .indestructible=true),
    ITEM(FLAG,flag,3,1,1,650,TOOLS,HANDS, .indestructible=true),
    ITEM(STEEL,steel,1,1,12,2000,MATERIALS,HANDS, .materials=6),
    ITEM(OIL,oil,1,1,12,900,MATERIALS,HANDS, .energy=12),
    ITEM(TIGER_TALLY,tiger_tally,1,1,1,150,TOOLS,HANDS, .indestructible=true),
    ITEM(SCEPTER,scepter,2,1,1,500,TOOLS,HANDS, .indestructible=true),
};
#undef HELP
#undef ITEM
#undef TOOLS
#undef ACCESSORIES
#undef HANDS
#undef SLOT
