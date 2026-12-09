#include "building_model.h"
#include "building_pack.h"
#include "systems/model/buildings/items/roofs/roof_mesh.h"
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static SRWLOCK camp_lock=SRWLOCK_INIT;
static void camp_read_lock(void) { AcquireSRWLockShared(&camp_lock); }
static void camp_read_unlock(void) { ReleaseSRWLockShared(&camp_lock); }
static void camp_write_lock(void) { AcquireSRWLockExclusive(&camp_lock); }
static void camp_write_unlock(void) { ReleaseSRWLockExclusive(&camp_lock); }
#else
#include <pthread.h>
static pthread_mutex_t camp_lock=PTHREAD_MUTEX_INITIALIZER;
static void camp_read_lock(void) { pthread_mutex_lock(&camp_lock); }
static void camp_read_unlock(void) { pthread_mutex_unlock(&camp_lock); }
#define camp_write_lock camp_read_lock
#define camp_write_unlock camp_read_unlock
#endif

typedef struct {
    unsigned offset,vertices,indices;
    double radius,height;
} CampMeshSource;

#include "building_model_data.inc"
#include "building_shared_tables.inc"

int qlcg_building_model_count(void) {
    return (int)(sizeof(building_models) / sizeof(building_models[0]));
}

const QlcgBuildingModel *qlcg_building_model_info(int index) {
    return index >= 0 && index < qlcg_building_model_count() ? &building_models[index] : NULL;
}

static bool load_camp_mesh(int index) {
    const CampMeshSource *src=camp_sources+index;
    unsigned char *raw=qlcg_building_float_pack_read("content/data/world/camp_buildings.blm",src->offset,src->vertices,src->indices);
    if(!raw) return false;
    size_t count=(size_t)src->vertices*3;
    LpGeometry g={.vertex_count=(int)src->vertices,.index_count=(int)src->indices,
        .triangle_count=(int)(src->indices/3),.radius=src->radius,.height=src->height};
    g.positions=malloc(count*sizeof(float));g.normals=malloc(count*sizeof(float));
    g.colors=malloc(count);g.indices=malloc(src->indices*sizeof(*g.indices));
    bool ok=g.positions && g.normals && g.colors && g.indices;
    if(ok) {
        for(unsigned i=0;i<src->vertices;i++) {
            const unsigned char *v=raw+i*27;
            memcpy(g.positions+i*3,v,12);memcpy(g.normals+i*3,v+12,12);
            memcpy(g.colors+i*3,v+24,3);
        }
        memcpy(g.indices,raw+src->vertices*27,src->indices*sizeof(*g.indices));
        for(unsigned i=0;i<src->indices;i++) if(g.indices[i]>=src->vertices) { ok=false;break; }
    }
    free(raw);
    if(!ok || !qlcg_building_pack_face_normals(&g)) { qlcg_lp_geometry_free(&g);return false; }
    qlcg_roof_prefab_geometry("content/data/world/camp_buildings.blm",src->offset,&g);
    camp_geometry[index]=g;
    return true;
}

const QlcgBuildingModel *qlcg_building_model_at(int index) {
    const QlcgBuildingModel *model=qlcg_building_model_info(index);
    if(!model) return NULL;
    camp_read_lock();
    bool ready=camp_geometry[index].index_count>0;
    camp_read_unlock();
    if(!ready) {
        camp_write_lock();
        if(!camp_geometry[index].index_count) load_camp_mesh(index);
        camp_write_unlock();
    }
    return model;
}

void qlcg_building_camps_free(void) {
    camp_write_lock();
    for(int i=0;i<qlcg_building_model_count();i++) qlcg_lp_geometry_free(camp_geometry+i);
    camp_write_unlock();
}

static int building_model_index(const char *id) {
    if (!id) return -1;
    for (int i = 0; i < qlcg_building_model_count(); i++)
        if (strcmp(building_models[i].id, id) == 0) return i;
    return -1;
}

const QlcgBuildingModel *qlcg_building_model_find_info(const char *id) {
    return qlcg_building_model_info(building_model_index(id));
}

const QlcgBuildingModel *qlcg_building_model_find(const char *id) {
    return qlcg_building_model_at(building_model_index(id));
}
