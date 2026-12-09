#include "doll_cave.h"
#include "systems/world/caves/cave_deposits.h"
#include "systems/world/caves/cave_ore.h"
#include "systems/world/chunk_types.h"
#include "systems/world/climate/climate_season.h"

bool qlcg_doll_cave_weather(const MacroWorld *w,int cx,int cz,int64_t minute,float *temperature) {
    if (temperature) *temperature=20;
    if (!w->temperature || !w->cell_count) return false;
    int cell=qlcg_world_cell_at_wxz(w,(cx+.5f)*CHUNK_SIZE,(cz+.5f)*CHUNK_SIZE);
    QlcgClimateSeason season;
    qlcg_climate_season_at(w,cell,w->plant_calendar,&season);
    WeatherSystem ws;
    qlcg_weather_init(&ws,w->opt.seed);
    qlcg_weather_bind_world(&ws,w);
    ChunkWeather weather=qlcg_sample_chunk_weather(&ws,minute*60000.,cx,cz,season.temperature,
                                                  qlcg_world_flat(w)?0:w->equator_chunks);
    if (temperature) *temperature=weather.temperature;
    return weather.intensity>=.60f ||
        (weather.temperature<=-5.f && qlcg_natural_physics_level(weather.weather_id)>=3);
}

int qlcg_doll_cave_mine_element(const MacroWorld *w,const QlcgCaveVisit *visit,CavePoint feet) {
    feet.y+=.9f;
    return qlcg_cave_ore_reachable_element(w,visit->id,visit->ore_segment,
                                           (QlcgCaveOreKind)visit->ore_kind,visit->ore_point,feet,4.f);
}

bool qlcg_doll_cave_mine_ready(const MacroWorld *w,const QlcgCaveVisit *visit,CavePoint feet) {
    return qlcg_doll_cave_mine_element(w,visit,feet)>=0;
}

bool qlcg_doll_cave_mine_depleted(const MacroWorld *w,const QlcgCaveVisit *visit) {
    uint8_t mask=qlcg_cave_deposit_mask(w,visit->id,visit->ore_segment,visit->ore_point.x,visit->ore_point.z);
    return mask==UINT8_MAX || (mask && !qlcg_cave_ore_cluster_available(w,visit->id,visit->ore_segment,visit->ore_point));
}
