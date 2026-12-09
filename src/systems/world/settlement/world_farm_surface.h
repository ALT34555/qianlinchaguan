#ifndef QLCG_WORLD_FARM_SURFACE_H
#define QLCG_WORLD_FARM_SURFACE_H
#include "systems/civilization/world_civ_economy.h"
#include "systems/civilization/civ_content.h"

typedef struct {
    QlcgFarmPlot plot;
    const QlcgFarmlandType *type;
    float cosine,sine;
} QlcgFarmPiece;
typedef struct {
    union {
        QlcgFarmPiece first;
        struct { QlcgFarmPlot plot;const QlcgFarmlandType *type;float cosine,sine; };
    };
    int extra_count;
    QlcgFarmPiece extra[8];
} QlcgFarmSurface;

enum { QLCG_FARM_FOOTPRINT_POINTS=5, QLCG_FARM_CROP_ROWS=6 };

void qlcg_farm_surface_footprint(const QlcgFarmPlot *plot,float points[QLCG_FARM_FOOTPRINT_POINTS][2]);
void qlcg_farm_crop_position(const QlcgFarmPlot *plot,float c,float s,int col,int row,float position[2]);
int qlcg_farm_crop_season(const QlcgFarmPlot *plot,bool player_owned);
bool qlcg_farm_surface_dry(float ground,float water);
bool qlcg_farm_surface_plot(QlcgFarmSurface *surface,const QlcgFarmPlot *plot);
bool qlcg_farm_surface_at(QlcgFarmSurface *surface,const MacroWorld *world,int cx,int cz);
bool qlcg_farm_surface_inside(const QlcgFarmSurface *surface,float x,float z,float padding);
void qlcg_farm_surface_sample(const QlcgFarmSurface *surface,float x,float z,float ground,float water,uint8_t farm[4]);
void qlcg_farm_surface_color(const uint8_t farm[4],uint8_t color[3]);
#endif
