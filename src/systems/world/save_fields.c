#include "save_fields.h"
#include "systems/world/caves/world_caves.h"
#include "core/i18n.h"
#include <string.h>
_Static_assert(LAYER_ID_COUNT==15 && QLCG_MAX_LOCALES==16,"storage schema counts");

void qlcg_fields_options(QlCodec *io, WorldCreatorOptions *s) {
    qlcg_io_string(io,s->world_name,240);
    qlcg_io_string(io,s->ren_ming,256);
    s->height_cm=(int)qlcg_io_i32(io,(int32_t)s->height_cm);
    s->play_mode=(PlayMode)qlcg_io_i32(io,(int32_t)s->play_mode);
    s->seed=(uint32_t)qlcg_io_uint(io,(uint64_t)s->seed,4);
    qlcg_io_string(io,s->seed_str,64);
    s->preset=(WorldPresetId)qlcg_io_i32(io,(int32_t)s->preset);
    s->terrain_recipe=(MacroTerrainRecipe)qlcg_io_i32(io,(int32_t)s->terrain_recipe);
    s->macro_size_idx=(int)qlcg_io_i32(io,(int32_t)s->macro_size_idx);
    s->macro_scale_idx=(int)qlcg_io_i32(io,(int32_t)s->macro_scale_idx);
    s->columns=(int)qlcg_io_i32(io,(int32_t)s->columns);
    s->chunks_per_cell=(int)qlcg_io_i32(io,(int32_t)s->chunks_per_cell);
    s->equator_chunks=(int)qlcg_io_i32(io,(int32_t)s->equator_chunks);
    s->pole_temp=qlcg_io_f32(io,s->pole_temp);
    s->equator_temp=qlcg_io_f32(io,s->equator_temp);
    s->tectonic_activity=(int)qlcg_io_i32(io,(int32_t)s->tectonic_activity);
    s->land_ratio=qlcg_io_f32(io,s->land_ratio);
    s->precipitation=qlcg_io_f32(io,s->precipitation);
    s->astronomy_enabled=qlcg_io_bool(io,s->astronomy_enabled);
    s->astronomy_version=(uint32_t)qlcg_io_uint(io,(uint64_t)s->astronomy_version,4);
    s->creation_time_speed=qlcg_io_f32(io,s->creation_time_speed);
    s->calendar_mode=(CalendarMode)qlcg_io_i32(io,(int32_t)s->calendar_mode);
    s->start_year=(int)qlcg_io_i32(io,(int32_t)s->start_year);
    s->start_month=(int)qlcg_io_i32(io,(int32_t)s->start_month);
    s->start_day=(int)qlcg_io_i32(io,(int32_t)s->start_day);
    s->artificial_enabled=qlcg_io_bool(io,s->artificial_enabled);
    s->spawn_as_flag=qlcg_io_bool(io,s->spawn_as_flag);
    qlcg_io_string(io,s->faction_name,40);
    s->faction_main_color=(uint32_t)qlcg_io_uint(io,(uint64_t)s->faction_main_color,4);
    s->faction_trim_color=(uint32_t)qlcg_io_uint(io,(uint64_t)s->faction_trim_color,4);
    s->initial_civ_limit=(int)qlcg_io_i32(io,(int32_t)s->initial_civ_limit);
    s->natural_expansion=qlcg_io_f32(io,s->natural_expansion);
    s->natural_evolution=qlcg_io_f32(io,s->natural_evolution);
    s->flag_independence=qlcg_io_bool(io,s->flag_independence);
    s->monsoon_direction=(int)qlcg_io_i32(io,(int32_t)s->monsoon_direction);
    qlcg_io_string(io,s->culture,sizeof(s->culture));
    s->axial_tilt_deg=qlcg_io_f32(io,s->axial_tilt_deg);
    s->prograde=qlcg_io_bool(io,s->prograde);
    for (int i=0;i<QLCG_MAX_LOCALES;i++) {
        qlcg_io_string(io,s->culture_choices[i],sizeof(s->culture_choices[i]));
    }
    s->map_mode=(WorldMapMode)qlcg_io_i32(io,(int32_t)s->map_mode);
    s->world_seed=(uint32_t)qlcg_io_uint(io,(uint64_t)s->world_seed,4);
    s->plane_x=(int32_t)qlcg_io_i32(io,(int32_t)s->plane_x);
    s->plane_z=(int32_t)qlcg_io_i32(io,(int32_t)s->plane_z);
}

void qlcg_fields_civilization(QlCodec *io,WorldCreatorOptions *s) {
    s->civ_era=(uint8_t)qlcg_io_uint(io,s->civ_era,1);
    uint8_t depth=(uint8_t)qlcg_io_uint(io,s->polity_depth_max,1);
    s->civ_degree=(uint8_t)qlcg_io_uint(io,s->civ_degree,1);
    int limit=s->initial_civ_limit>=0 && s->civ_era>QLCG_CIV_PRIMITIVE?
              QLCG_POLITY_DEPTH_MAX:qlcg_civ_depth_limit(s->civ_degree);
    if (s->civ_degree>QLCG_CIV_DEGREE_MAX || s->civ_era!=qlcg_civ_degree_era(s->civ_degree) ||
        depth>limit || (s->civ_degree && !depth)) io->ok=false;
    s->civ_fraction=(uint16_t)qlcg_io_uint(io,s->civ_fraction,2);
    s->calendar_linked=qlcg_io_bool(io,s->calendar_linked);
    if (s->civ_fraction>=10000 || (s->civ_fraction && (!s->civ_degree || s->civ_degree>=9))) io->ok=false;
    s->polity_depth_max=s->civ_era?depth:0;
    if (s->artificial_enabled!=(s->civ_era!=QLCG_CIV_NONE)) io->ok=false;
}

void qlcg_fields_delta(QlCodec *io, SparseDeltaRecord *s) {
    s->type=(EngToolType)qlcg_io_i32(io,(int32_t)s->type);
    s->wx=qlcg_io_f32(io,s->wx);
    s->wz=qlcg_io_f32(io,s->wz);
    s->ex=qlcg_io_f32(io,s->ex);
    s->ez=qlcg_io_f32(io,s->ez);
    s->radius=qlcg_io_f32(io,s->radius);
    s->delta_h=qlcg_io_f32(io,s->delta_h);
    s->width_m=qlcg_io_f32(io,s->width_m);
}

void qlcg_fields_faction(QlCodec *io, TerritoryFaction *s) {
    s->active=qlcg_io_bool(io,s->active);
    if (!s->active) return;
    s->id=(int)qlcg_io_i32(io,(int32_t)s->id);
    s->is_player=qlcg_io_bool(io,s->is_player);
    qlcg_io_string(io,s->uid,17);
    qlcg_io_string(io,s->name,sizeof(s->name));
    s->main_color=(uint32_t)qlcg_io_uint(io,(uint64_t)s->main_color,4);
    s->trim_color=(uint32_t)qlcg_io_uint(io,(uint64_t)s->trim_color,4);
    s->flag_cell=(int)qlcg_io_i32(io,(int32_t)s->flag_cell);
    s->cx=(int)qlcg_io_i32(io,(int32_t)s->cx);
    s->cz=(int)qlcg_io_i32(io,(int32_t)s->cz);
    s->wx=qlcg_io_f32(io,s->wx);
    s->wz=qlcg_io_f32(io,s->wz);
    s->level=(int)qlcg_io_i32(io,(int32_t)s->level);
    s->origin_type_id=(int)qlcg_io_i32(io,(int32_t)s->origin_type_id);
    qlcg_io_string(io,s->culture,sizeof(s->culture));
    qlcg_io_string(io,s->auto_name,96);
    qlcg_io_bytes(io,s->occupations,3);
    s->leader_id=(uint32_t)qlcg_io_uint(io,s->leader_id,4);
    s->generations=(uint32_t)qlcg_io_uint(io,s->generations,4);
}

void qlcg_fields_layer(QlCodec *io, AtlasLayerSetting *s) {
    s->id=(AtlasLayerId)qlcg_io_i32(io,(int32_t)s->id);
    s->on=qlcg_io_bool(io,s->on);
    s->opacity=qlcg_io_f32(io,s->opacity);
}

static void fields_atlas_count(QlCodec *io, AtlasDisplayState *s, int count) {
    if (io->reading) qlcg_init_atlas_display(s);
    for (int i=0;i<count;i++) {
        qlcg_fields_layer(io,&s->layers[i]);
    }
    s->contour_density=(int)qlcg_io_i32(io,(int32_t)s->contour_density);
}

void qlcg_fields_atlas(QlCodec *io, AtlasDisplayState *s) {
    fields_atlas_count(io,s,LAYER_ID_COUNT);
}

void qlcg_fields_slot(QlCodec *io, SaveSlotInfo *s) {
    qlcg_io_string(io,s->world_name,240);
    qlcg_io_string(io,s->ren_ming,256);
    s->main_color=(uint32_t)qlcg_io_uint(io,(uint64_t)s->main_color,4);
    s->play_mode=(PlayMode)qlcg_io_i32(io,(int32_t)s->play_mode);
    s->seed=(uint32_t)qlcg_io_uint(io,(uint64_t)s->seed,4);
    s->calendar_mode=(CalendarMode)qlcg_io_i32(io,(int32_t)s->calendar_mode);
    s->unix_ms=qlcg_io_f64(io,s->unix_ms);
    s->year=(int)qlcg_io_i32(io,(int32_t)s->year);
    s->month=(int)qlcg_io_i32(io,(int32_t)s->month);
    s->day=(int)qlcg_io_i32(io,(int32_t)s->day);
    qlcg_io_string(io,s->saved_at_str,32);
    s->player_x=qlcg_io_f32(io,s->player_x);
    s->player_y=qlcg_io_f32(io,s->player_y);
    s->player_z=qlcg_io_f32(io,s->player_z);
    s->player_yaw=qlcg_io_f32(io,s->player_yaw);
    s->player_pitch=qlcg_io_f32(io,s->player_pitch);
    {
        enum { ON_FOOT, FLYING, SPIRIT_WALK };
        unsigned mode=s->spirit_walk ? SPIRIT_WALK : (s->flying ? FLYING : ON_FOOT);
        mode=(unsigned)qlcg_io_uint(io,mode,1);
        if (mode>SPIRIT_WALK) io->ok=false;
        s->flying=mode==FLYING || mode==SPIRIT_WALK;
        s->spirit_walk=mode==SPIRIT_WALK;
    }
    qlcg_fields_options(io,&s->opt);
    s->opt.initial_doll=qlcg_io_bool(io,s->opt.initial_doll);
    s->opt.cave_generation=(uint8_t)qlcg_io_uint(io,s->opt.cave_generation,1);
    if(s->opt.cave_generation != QLCG_CAVES_NONE && s->opt.cave_generation != QLCG_CAVES_LANDFORMS) io->ok=false;
    qlcg_fields_atlas(io,&s->atlas_display);
    s->mystery_time_speed=qlcg_io_f32(io,s->mystery_time_speed);
    s->mystery_menu_auto_pause=qlcg_io_bool(io,s->mystery_menu_auto_pause);
    s->delta_count=(int)qlcg_io_i32(io,(int32_t)s->delta_count);
    s->opt.doll_quality=(uint8_t)qlcg_io_uint(io,s->opt.doll_quality,1);
    if (s->opt.doll_quality>=DOLL_QUALITY_COUNT) io->ok=false;
    qlcg_fields_civilization(io,&s->opt);
    s->atlas_display.border_depth=(uint8_t)qlcg_io_uint(io,s->atlas_display.border_depth,1);
}
