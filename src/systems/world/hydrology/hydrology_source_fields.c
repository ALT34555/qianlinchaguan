#include "hydrology_sources.h"
/* 源流字段序列化 */
#include "hydrology_source_fields.h"
#include <math.h>

static void cave_source(RiverBuffer *b,CaveSourceOrigin *c) {
    qlcg_river_values(b,&c->form,1,4);
    if(!c->form || b->failed)return;
    qlcg_river_values(b,&c->ix,1,4);
    qlcg_river_values(b,&c->iz,1,4);
    qlcg_river_values(b,&c->portal,1,4);
    qlcg_river_values(b,&c->generated,1,4);
    qlcg_river_values(b,&c->cave_id,1,4);
    float v[]={c->ax,c->ay,c->az,c->bx,c->by,c->bz,c->half_width,c->depth,c->head,c->finish};
    qlcg_river_values(b,v,sizeof(v)/sizeof(*v),4);
    for(int i=0;i<(int)(sizeof(v)/sizeof(*v));i++)if(!isfinite(v[i]))b->failed=1;
    if(c->form<CAVE_OUTFLOW_STREAM || c->form>CAVE_OUTFLOW_FALL || c->portal<0 || c->portal>1 ||
       c->generated<0 || c->generated>1 || v[6]<.5f || v[6]>2 || v[7]<.05f || v[7]>.6f ||
       v[8]<v[4]+v[7] || v[9]<1 || v[9]>32)b->failed=1;
    if(b->reading && !b->failed) {
        c->ax=v[0];c->ay=v[1];c->az=v[2];
        c->bx=v[3];c->by=v[4];c->bz=v[5];
        c->half_width=v[6];c->depth=v[7];c->head=v[8];c->finish=v[9];
    }
}

void qlcg_river_SourceMaterial(RiverBuffer *b, SourceMaterial *v) {
    qlcg_river_values(b,&v->across,1,8);
    qlcg_river_values(b,&v->depth,1,8);
    qlcg_river_values(b,&v->relief,1,8);
    qlcg_river_values(b,&v->roughness,1,8);
    qlcg_river_values(b,&v->sediment,1,8);
}

void qlcg_river_RiverSource(RiverBuffer *b, RiverSource *v) {
    qlcg_river_values(b,&v->x,1,8);
    qlcg_river_values(b,&v->z,1,8);
    qlcg_river_values(b,&v->level,1,8);
    qlcg_river_values(b,&v->half_width,1,8);
    qlcg_river_values(b,&v->min_half_width,1,8);
    qlcg_river_values(b,&v->depth,1,8);
    qlcg_river_values(b,&v->discharge,1,8);
    qlcg_river_values(b,&v->direction_x,1,8);
    qlcg_river_values(b,&v->direction_z,1,8);
    qlcg_river_values(b,&v->spring_radius,1,8);
    qlcg_river_values(b,&v->surface_level,1,8);
    qlcg_river_values(b,&v->pool_rx,1,8);
    qlcg_river_values(b,&v->pool_rz,1,8);
    qlcg_river_values(b,&v->pool_yaw,1,8);
    qlcg_river_values(b,&v->pool_level,1,8);
    qlcg_river_values(b,&v->pool_depth,1,8);
    qlcg_river_values(b,&v->pool_phase,1,8);
    qlcg_river_values(b,&v->connected,1,4);
    qlcg_river_values(b,&v->snowmelt,1,4);
    qlcg_river_values(b,&v->spring_form,1,4);
    qlcg_river_values(b,&v->spring_style,1,4);
    qlcg_river_values(b,&v->mirror,1,4);
    qlcg_river_values(b,&v->pool,1,4);
    qlcg_river_values(b,&v->damp_only,1,4);
    qlcg_river_values(b,&v->planned,1,4);
    qlcg_river_values(b,&v->plan_kind,1,4);
    qlcg_river_values(b,&v->seed,1,4);
    qlcg_river_values(b,&v->material,1,4);
    qlcg_river_padding(b,4);
    qlcg_river_SourceMaterial(b,&v->finish);
    cave_source(b,&v->cave);
}
