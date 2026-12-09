#include "world_farm_surface.h"
#include "world_lot.h"
#include "core/math_util.h"
#include "systems/model/plants/plant_def.h"
#include <math.h>
#include <string.h>

void qlcg_farm_crop_position(const QlcgFarmPlot *plot,float c,float s,int col,int row,float position[2]) {
    float center=(QLCG_FARM_CROP_ROWS-1)*.5f;
    float u=(col-center)*plot->width/QLCG_FARM_CROP_ROWS;
    float v=(row-center)*plot->depth/QLCG_FARM_CROP_ROWS;
    position[0]=plot->x+u*c-v*s;
    position[1]=plot->z+u*s+v*c;
}

int qlcg_farm_crop_season(const QlcgFarmPlot *plot,bool player_owned) {
    return plot->stage==PD_STATE_NORMAL && (!player_owned || plot->seasonal_garden) ? plot->season : PD_SEASON_NONE;
}

void qlcg_farm_surface_footprint(const QlcgFarmPlot *plot,float points[QLCG_FARM_FOOTPRINT_POINTS][2]) {
    float c=cosf(plot->yaw),s=sinf(plot->yaw);
    points[0][0]=plot->x;points[0][1]=plot->z;
    for (int k=1;k<QLCG_FARM_FOOTPRINT_POINTS;k++) {
        float u=(k&1?-.5f:.5f)*plot->width,v=(k<3?-.5f:.5f)*plot->depth;
        points[k][0]=plot->x+u*c-v*s;
        points[k][1]=plot->z+u*s+v*c;
    }
}

bool qlcg_farm_surface_dry(float ground,float water) {
    return isfinite(ground)&&(!isfinite(water)||water<=ground+.02f);
}

static bool farm_piece(QlcgFarmPiece *surface,const QlcgFarmPlot *plot) {
    if(!plot||!plot->farm_type_id)return false;
    const QlcgFarmlandType *type=qlcg_farmland_type_find(plot->farm_type_id);
    if(!type)return false;
    surface->plot=*plot;surface->type=type;
    surface->cosine=cosf(plot->yaw);surface->sine=sinf(plot->yaw);
    return true;
}

bool qlcg_farm_surface_plot(QlcgFarmSurface *surface,const QlcgFarmPlot *plot) {
    memset(surface,0,sizeof(*surface));
    return farm_piece(&surface->first,plot);
}
bool qlcg_farm_surface_at(QlcgFarmSurface *surface,const MacroWorld *world,int cx,int cz) {
    memset(surface,0,sizeof(*surface));
    if(!world || !world->opt.artificial_enabled) return false;
    QlcgFarmPlot plot;
    if(qlcg_civ_farm_at(world,cx,cz,&plot)) farm_piece(&surface->first,&plot);
    const QlcgLot *lot=qlcg_lot_at(world,cx,cz);
    for(unsigned i=0;lot && i<lot->parcel_count;i++) {
        const QlcgParcel *p=lot->parcels+i;
        if(!qlcg_chunk_is_farm(p->type)) continue;
        int dx=(int)floor((p->x+32)/32.),dz=(int)floor((p->z+32)/32.);
        if((!dx && !dz) || !qlcg_civ_farm_at(world,cx+dx,cz+dz,&plot)) continue;
        plot.x+=32*dx;plot.z+=32*dz;
        if(!surface->type) farm_piece(&surface->first,&plot);
        else if(surface->extra_count<8 && farm_piece(surface->extra+surface->extra_count,&plot)) surface->extra_count++;
    }
    return surface->type!=NULL;
}

static void local_position(const QlcgFarmPiece *surface,float x,float z,float *rx,float *rz) {
    float dx=x-surface->plot.x,dz=z-surface->plot.z;
    *rx=dx*surface->cosine+dz*surface->sine;*rz=-dx*surface->sine+dz*surface->cosine;
}

bool qlcg_farm_surface_inside(const QlcgFarmSurface *surface,float x,float z,float padding) {
    if(!surface||!surface->type)return false;
    for(int i=-1;i<surface->extra_count;i++) {
        const QlcgFarmPiece *p=i<0?&surface->first:surface->extra+i;
        float rx,rz;local_position(p,x,z,&rx,&rz);
        if(fabsf(rx)<p->plot.width*.5f+padding && fabsf(rz)<p->plot.depth*.5f+padding) return true;
    }
    return false;
}

void qlcg_farm_surface_sample(const QlcgFarmSurface *surface,float x,float z,float ground,float water,uint8_t farm[4]) {
    memset(farm,0,4);
    if(!surface||!surface->type||!qlcg_farm_surface_dry(ground,water))return;
    float rx=0,rz=0,edge=0;
    const QlcgFarmPiece *piece=&surface->first;
    for(int i=-1;i<surface->extra_count;i++) {
        piece=i<0?&surface->first:surface->extra+i;
        local_position(piece,x,z,&rx,&rz);
        edge=fminf(piece->plot.width*.5f-fabsf(rx),piece->plot.depth*.5f-fabsf(rz));
        if(edge>0) break;
    }
    float mask=qlcg_smoothf(0,1,edge);
    if(mask<=0)return;
    float ridge=.5f+.5f*cosf(rx/piece->type->ridge_period*6.28318530718f);
    float shade=1-.28f*piece->type->ridge_strength*ridge;
    farm[0]=(uint8_t)(mask*255+.5f);
    for(int i=0;i<3;i++)farm[i+1]=(uint8_t)(((piece->type->soil_rgb>>(16-i*8))&255)*shade+.5f);
}

void qlcg_farm_surface_color(const uint8_t farm[4],uint8_t color[3]) {
    if(!farm[0])return;
    for(int i=0;i<3;i++)color[i]=(uint8_t)((color[i]*(255-farm[0])+farm[i+1]*farm[0]+127)/255);
}
