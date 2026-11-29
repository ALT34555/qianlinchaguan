/* 阵营命名策略与显示回退 */
#include "faction_naming.h"
#include "world_culture.h"
#include "../dolls/doll_sim.h"
#include "../../core/math_util.h"
#include "../../core/i18n.h"
#include <stdio.h>
#include <string.h>

static const uint32_t CIV_MAIN_COLORS[] = {
    0x3B7A57u, 0x4B6C8Cu, 0x8A5A96u, 0xB87333u,
    0x568203u, 0x9E4747u, 0x2E6F78u, 0xA67B3Bu,
    0x685286u, 0x3F704Du, 0x8C4A32u, 0x4A6B82u,
    0x9B7643u, 0x5C7858u, 0x7A546Eu, 0x3D647Au
};

static const uint32_t CIV_TRIM_COLORS[] = {
    0xE8D8B8u, 0xECE6D8u, 0xF0D890u, 0xE7B8A3u,
    0xBCD7AEu, 0xB5DCD6u, 0xB6D1E8u, 0xDAC5E6u
};

static void assign_natural_colors(TerritoryFaction *faction) {
    uint32_t key = qlcg_hash_str(faction->uid);
    uint32_t main = qlcg_hash_u32(key);
    uint32_t trim = qlcg_hash_u32(key ^ 0x9E3779B9u);
    faction->main_color = CIV_MAIN_COLORS[main % (sizeof(CIV_MAIN_COLORS) / sizeof(*CIV_MAIN_COLORS))];
    faction->trim_color = CIV_TRIM_COLORS[trim % (sizeof(CIV_TRIM_COLORS) / sizeof(*CIV_TRIM_COLORS))];
}

void qlcg_faction_init_identity(TerritoryFaction *faction, uint32_t seed,
                                const char *salt, const char *name) {
    char base[96], keyed[112];
    snprintf(base, sizeof(base), "%u:%d,%d:%s", seed,
             faction->cx, faction->cz, salt);
    snprintf(keyed, sizeof(keyed), "%s:faction", base);
    snprintf(faction->uid, sizeof(faction->uid), "%08x%08x",
             qlcg_hash_str(base), qlcg_hash_str(keyed));
    faction->era = QLCG_CIV_PRIMITIVE;
    faction->history_kind = QLCG_HISTORY_NONE;
    faction->depth = 0;
    faction->polity_root=(uint16_t)faction->id;
    faction->direct_children=0;
    faction->subtree_size=1;
    faction->parent_uid[0] = '\0';
    memcpy(faction->polity_uid, faction->uid, sizeof(faction->polity_uid));
    if (!faction->is_player) assign_natural_colors(faction);
    for (int role=0;role<3;role++) faction->occupations[role]=1;
    faction->leader_id=qlcg_doll_resident_id(faction,0);
    faction->generations=0;
    faction->leader_name[0] = 0;
    faction->origin_type_id = 0;
    faction->culture[0] = '\0';
    faction->auto_name[0] = '\0';
    qlcg_faction_set_name(faction, name);
}

void qlcg_faction_migrate_colors(TerritoryFaction *faction) {
    if (faction->is_player) return;
    if (faction->main_color == 0x7A548EFFu && faction->trim_color == 0xF0D890FFu) {
        assign_natural_colors(faction);
        return;
    }
    if (faction->trim_color != 0xE8D8B8FFu) return;
    for (size_t i = 0; i < sizeof(CIV_MAIN_COLORS) / sizeof(*CIV_MAIN_COLORS); ++i) {
        if (faction->main_color == ((CIV_MAIN_COLORS[i] << 8) | 0xFFu)) {
            assign_natural_colors(faction);
            return;
        }
    }
}

static void copy_name(char *out, size_t cap, const char *name) {
    if (!name) name = "";
    size_t length = strlen(name);
    if (length >= cap) {
        length = cap - 1;
        while (length && ((unsigned char)name[length] & 0xC0) == 0x80) --length;
    }
    memmove(out, name, length);
    out[length] = '\0';
}

void qlcg_faction_set_name(TerritoryFaction *faction, const char *name) {
    copy_name(faction->name, sizeof(faction->name), name);
}

static bool format_name(char *out, size_t cap, const char *pattern,
                        const char *climate, const char *terrain) {
    if (!pattern || !climate || !terrain) return false;
    size_t used = 0;
    bool has_climate = false, has_terrain = false;
    while (*pattern) {
        const char *part = pattern;
        size_t count = 1;
        if (strncmp(pattern, "{climate}", 9) == 0) {
            part = climate; count = strlen(part); pattern += 9; has_climate = true;
        } else if (strncmp(pattern, "{terrain}", 9) == 0) {
            part = terrain; count = strlen(part); pattern += 9; has_terrain = true;
        } else {
            if (*pattern == '{' || *pattern == '}') return false;
            ++pattern;
        }
        if (used + count >= cap) return false;
        memcpy(out + used, part, count);
        used += count;
    }
    out[used] = '\0';
    return has_climate && has_terrain && used > 0;
}

bool qlcg_culture_checked(const WorldCreatorOptions *opt, const char *code) {
    if (opt->culture[0])
        return strcmp(opt->culture, "mixed") == 0 || strcmp(qlcg_i18n_legacy_code(opt->culture), code) == 0;
    for (int i = 0; i < QLCG_MAX_LOCALES; ++i) {
        if (strncmp(qlcg_i18n_legacy_code(opt->culture_choices[i]), code, sizeof(opt->culture_choices[i])) == 0)
            return true;
    }
    return false;
}

static const char *culture_for_name(const WorldCreatorOptions *opt, uint32_t random) {
    if (opt->culture[0] && strcmp(opt->culture, "mixed") != 0) return qlcg_i18n_legacy_code(opt->culture);

    const char *choices[QLCG_MAX_LOCALES];
    int count = 0;
    int available = qlcg_i18n_culture_count();
    for (int i = 0; i < available; ++i) {
        const char *code = qlcg_i18n_culture_meta(i)->code;
        if (qlcg_culture_checked(opt, code)) choices[count++] = code;
    }
    if (count == 0) return qlcg_i18n_get_locale();
    return choices[random % (uint32_t)count];
}

void qlcg_faction_name_leader(TerritoryFaction *f) {
    if (f->leader_name[0] || !f->auto_name[0]) return;
    const char *culture = f->culture[0] ? f->culture : "hans";
    const char *pattern = qlcg_i18n_name_text(culture, "flags", "leader.format");
    const char *strip = qlcg_i18n_name_text(culture, "flags", "leader.strip");
    const char *place = strstr(pattern, "{place}");
    if (!place) {
        copy_name(f->leader_name, sizeof(f->leader_name), f->auto_name);
        return;
    }
    size_t prefix_length = (size_t)(place - pattern);
    const char *suffix = place + 7;
    size_t length = strlen(f->auto_name), tail = strlen(strip);
    if (tail <= length && !strcmp(f->auto_name + length - tail, strip)) length -= tail;
    size_t affixes = prefix_length + strlen(suffix);
    if (affixes >= sizeof(f->leader_name) - 1) {
        copy_name(f->leader_name, sizeof(f->leader_name), f->auto_name);
        return;
    }
    size_t available = sizeof(f->leader_name) - 1 - affixes;
    if (length > available) {
        length = available;
        while (length && ((unsigned char)f->auto_name[length] & 0xC0) == 0x80) --length;
    }
    snprintf(f->leader_name, sizeof(f->leader_name), "%.*s%.*s%s", (int)prefix_length, pattern, (int)length, f->auto_name, suffix);
}

typedef struct {const char *slots[2*MAX_FACTIONS];} FlagNames;

static const char **name_slot(FlagNames *names,const char *value) {
    unsigned mask=2*MAX_FACTIONS-1,at=qlcg_hash_str(value)&mask;
    while (names->slots[at] && strcmp(names->slots[at],value)) at=(at+1)&mask;
    return names->slots+at;
}

static void generate_name(TerritoryFaction *faction,int natural_type,const WorldCreatorOptions *opt,FlagNames *names) {
    uint32_t random = qlcg_hash_str(faction->uid);
    const char *culture = culture_for_name(opt, random);
    copy_name(faction->culture, sizeof(faction->culture), culture);
    faction->origin_type_id = natural_type;
    uint32_t draw=qlcg_hash_u32(random);
    const char *place_name=qlcg_i18n_flag_place_name(culture,draw);
    if (names && place_name && !faction->name[0] && *name_slot(names,place_name)) {
        for (unsigned i=1;i<=64;i++) {
            const char *candidate=qlcg_i18n_flag_place_name(culture,draw+i);
            if (candidate && !*name_slot(names,candidate)) {place_name=candidate;break;}
        }
    }
    if (place_name) {
        copy_name(faction->auto_name, sizeof(faction->auto_name), place_name);
    } else {
        int climate = natural_type / 100, material = natural_type / 10 % 10, terrain = natural_type % 10;
        char climate_key[24], terrain_key[24];
        snprintf(climate_key, sizeof(climate_key), "climate.%d", climate);
        snprintf(terrain_key, sizeof(terrain_key), "terrain.%d.%d", material, terrain);
        bool valid = climate >= 1 && climate <= 5 && material >= 0 && material < 6 && terrain >= 1 && terrain <= 5;
        if (!(valid && format_name(faction->auto_name, sizeof(faction->auto_name),
                qlcg_i18n_name_text(culture, "flags", "format"),
                qlcg_i18n_name_text(culture, "flags", climate_key),
                qlcg_i18n_name_text(culture, "flags", terrain_key)))) {
            char fallback_key[24];
            snprintf(fallback_key, sizeof(fallback_key), "fallback.%u", (random ^ 0x9E3779B9u) % 4);
            copy_name(faction->auto_name, sizeof(faction->auto_name), qlcg_i18n_name_text(culture, "flags", fallback_key));
        }
    }
    qlcg_faction_name_leader(faction);
    if (names && !faction->name[0] && faction->auto_name[0])
        *name_slot(names,faction->auto_name)=faction->auto_name;
}

void qlcg_faction_generate_name(TerritoryFaction *f,int type,const WorldCreatorOptions *opt) {
    generate_name(f,type,opt,NULL);
}

void qlcg_faction_seed_leader_names(MacroWorld *w) {
    for (int i=0;i<w->faction_count;i++) {
        TerritoryFaction *f=w->factions+i;
        if (!f->active || !f->leader_id) continue;
        const char *name=f->is_player && w->opt.ren_ming[0]?w->opt.ren_ming:
            qlcg_culture_pick_name(w,f,f->leader_id,false);
        if (name && *name) copy_name(f->leader_name,sizeof(f->leader_name),name);
    }
}

void qlcg_faction_fill_missing_names(MacroWorld *w) {
    if (!w->chunk_claims) return;
    FlagNames used={0};
    for (int i=0;i<w->faction_count;i++) {
        const TerritoryFaction *f=w->factions+i;
        const char *name=f->name[0]?f->name:f->auto_name;
        if (f->active && *name) *name_slot(&used,name)=name;
    }
    for (int i=0;i<w->faction_count;i++) {
        TerritoryFaction *f=w->factions+i;
        if (f->active && !f->auto_name[0] && (unsigned)f->flag_cell<(unsigned)w->cell_count)
            generate_name(f,w->chunk_type[f->flag_cell],&w->opt,&used);
    }
}

void qlcg_world_set_culture(MacroWorld *world, const WorldCreatorOptions *opt) {
    copy_name(world->opt.culture, sizeof(world->opt.culture), opt->culture);
    memmove(world->opt.culture_choices, opt->culture_choices, sizeof(opt->culture_choices));
    FlagNames used={0};
    for (int i=0;i<world->faction_count;i++) {
        TerritoryFaction *f=world->factions+i;
        if (f->active && f->name[0]) *name_slot(&used,f->name)=f->name;
    }
    for (int i = 0; i < world->faction_count; ++i) {
        TerritoryFaction *faction = &world->factions[i];
        if (!faction->active) continue;
        if (!world->life_clock_ready) faction->leader_name[0]=0;
        generate_name(faction,faction->origin_type_id,&world->opt,&used);
    }
    if (!world->life_clock_ready) {
        qlcg_world_seed_cultures(world);
        qlcg_faction_seed_leader_names(world);
    }
    ++world->territory_revision;
}

const char *qlcg_faction_display_name(const TerritoryFaction *faction) {
    if (faction->name[0]) return faction->name;
    if (faction->auto_name[0]) return faction->auto_name;
    return qlcg_i18n_name_text(faction->culture[0] ? faction->culture : "hans", "flags", "fallback.0");
}
