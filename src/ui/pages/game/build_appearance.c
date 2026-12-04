#include "build_internal.h"
#include "core/mesh_ray.h"
#include "systems/world/model/buildings/items/roofs/roof_mesh.h"
#include <stdlib.h>
#include <math.h>

static uint32_t preview_revision;

static const QlcgBuildingAppearance *saved_appearance(const QlcgSettlementPart *part) {
    return build.surface.roof?&qlcg_lot_material_world(build.world)->roof_finishes:&part->appearance;
}

void build_surface_tool_set(void) {
    if (!build_can_edit_surface()) return;
    build_stroke_end();
    build.action=build_surface_tool()?B_SELECT:B_ITEM_EDIT;
    build.surface=(BuildSurface){0};
    build.styles=false;build.has_start=false;build.area_drag=false;
    build.moving=-1;build.moving_plant=false;build.message[0]=0;
}

const QlcgSettlementPart *build_surface_selected(void) {
    const BuildSurface *edit=&build.surface;
    if (!build_surface_tool() || !edit->sources) return NULL;
    const QlcgLot *lot=build_lot();
    if (!lot || lot->revision!=edit->revision || edit->part<0 || edit->part>=lot->count ||
        lot->parts[edit->part].model!=edit->model ||
        (build.hidden_parts && !build_part_pickable(lot,build.cx,build.cz,edit->part))) return NULL;
    return lot->parts+edit->part;
}

static void load_source(bool select_family) {
    BuildSurface *edit=&build.surface;
    QlcgSurfaceFinish finish=edit->draft.slots[edit->source];
    edit->material=qlcg_surface_material(finish,edit->source);
    edit->rgb=(finish&QLCG_DYE_SET)?qlcg_surface_dye_rgb(finish,build.faction->main_color,build.faction->trim_color):
        qlcg_building_surface_rgb(qlcg_lot_model(edit->model),edit->source);
    if(edit->roof && !(finish&QLCG_DYE_SET)) {
        const LpGeometry *g=qlcg_lot_model(edit->model)->geometry;
        for(unsigned i=0;g && i<g->roof_run_count;i++) if(qlcg_roof_run_material(g->roof_runs+i)==edit->source) {
            const uint8_t *rgb=g->colors+3*g->indices[3*g->roof_runs[i].first];
            edit->rgb=(uint32_t)rgb[0]<<16|(uint32_t)rgb[1]<<8|rgb[2];
            break;
        }
    }
    if(!(finish&QLCG_DYE_SET) && edit->source==QLCG_BMAT_GLASS && edit->material==QLCG_BMAT_PAPER &&
       qlcg_building_window_pane_material(edit->model)>=0) edit->rgb=QLCG_WINDOW_PAPER_RGB;
    if(select_family) {
        edit->family=(finish&QLCG_FINISH_CUSTOM)?SURFACE_CUSTOM_FAMILY:
            (int)qlcg_building_material_info(edit->material)->family;
        edit->saved_material=0;
    }
}

static void focus_source(const QlcgLot *lot) {
    BuildSurface *edit=&build.surface;
    edit->has_point=false;
    const RegionData *chunk=qlcg_region_chunk_at(build.region,(build.cx-build.region->center_cx)*CHUNK_SIZE,
        (build.cz-build.region->center_cz)*CHUNK_SIZE,NULL,NULL);
    QlcgSettlementPart part;
    if (!chunk || !qlcg_lot_scene_part(lot->parts,edit->part,&part)) return;
    const QlcgSettlementPart *root=lot->parts+edit->part;
    while (root->parent>=0) root=lot->parts+root->parent;
    float base,dx,dz;
    if (!qlcg_settlement_part_base(chunk,root,&base,&dx,&dz)) return;
    const QlcgBuildingModel *model=qlcg_lot_model(edit->model);
    const LpGeometry *g=model?model->geometry:NULL;
    if (!g) return;
    int start=0;
    if(edit->roof && g->roof_run_count) {
        while((unsigned)start<g->roof_run_count && qlcg_roof_run_material(g->roof_runs+start)!=edit->source) start++;
        if((unsigned)start==g->roof_run_count) return;
        start=3*(int)g->roof_runs[start].first;
    } else for (unsigned i=0;i<model->material_span_count;i++) {
        if ((int)qlcg_material_code(model->material_spans[i])==edit->source) break;
        start+=3*(int)qlcg_material_triangles(model->material_spans[i]);
    }
    if (start+2>=g->index_count) return;
    float center[3]={0};
    for (int i=0;i<3;i++) {
        const float *v=g->positions+3*g->indices[start+i];
        for (int j=0;j<3;j++) center[j]+=v[j]*part.scale/3;
    }
    float c=cosf(part.yaw),s=sinf(part.yaw);
    float x=part.x+c*center[0]-s*center[2],z=part.z+s*center[0]+c*center[2];
    edit->point[0]=chunk->center_x+x;
    edit->point[1]=base+part.y+center[1]+dx*(x-root->x)+dz*(z-root->z);
    edit->point[2]=chunk->center_z+z;
    edit->has_point=true;
}

static bool select_surface(int cx,int cz,int index,int source,bool roof) {
    build.surface.sources=0;
    if (!build_surface_tool() || !build_contains(cx,cz)) return false;
    const QlcgLot *lot=qlcg_lot_at(build.world,cx,cz);
    if (!build_part_belongs(lot,cx,cz,index)) return false;
    const QlcgSettlementPart *part=lot->parts+index;
    if (!qlcg_extra_load(part->model)) return false;
    const QlcgBuildingModel *model=qlcg_lot_model(part->model);
    uint32_t sources=qlcg_building_surface_mask(model);
    const QlcgBuildingItem *item=qlcg_building_item_from_handle(part->model);
    if(item && item->subtype==QLCG_ITEM_ROOF_TILE) {
        source=qlcg_roof_tile_material(part->model);roof=true;
    }
    if(roof && (unsigned)source<QLCG_BMAT_COUNT) sources=1u<<source;
    if (source<0) {
        for (source=0;source<QLCG_BMAT_COUNT && !(sources&(1u<<source));source++) {}
    }
    if ((unsigned)source>=QLCG_BMAT_COUNT || !(sources&(1u<<source))) return false;
    build.cx=cx;build.cz=cz;build.message[0]=0;
    build.surface=(BuildSurface){.part=index,.model=part->model,.source=source,.sources=sources,
        .revision=lot->revision,.roof=roof};
    build.surface.draft=*saved_appearance(part);
    load_source(true);
    focus_source(lot);
    return true;
}

bool build_surface_select(int cx,int cz,int index,int source) {
    return select_surface(cx,cz,index,source,false);
}

void build_surface_step(int step) {
    if (!build_surface_selected()) return;
    BuildSurface *edit=&build.surface;
    if (!(edit->sources&(edit->sources-1))) return;
    do {edit->source=(edit->source+step+QLCG_BMAT_COUNT)%QLCG_BMAT_COUNT;}
    while (!(edit->sources&(1u<<edit->source)));
    load_source(true);
    focus_source(build_lot());
}

typedef struct { QlcgSurfaceFinish finish; uint8_t depth; } BuildFinish;

static BuildFinish finish_at(const QlcgBuildingAppearance *appearance,int source) {
    return (BuildFinish){appearance->slots[source],appearance->texture_depths[source]};
}

static bool same_finish(BuildFinish a,BuildFinish b) {
    return a.finish==b.finish && a.depth==b.depth;
}

static void set_draft(BuildFinish draft,BuildFinish saved) {
    BuildSurface *edit=&build.surface;
    if (same_finish(draft,finish_at(&edit->draft,edit->source))) return;
    if (!qlcg_surface_assign_with_depth(&edit->draft,edit->source,draft.finish,draft.depth)) return;
    uint32_t bit=1u<<edit->source;
    edit->changed=same_finish(draft,saved)?edit->changed&~bit:edit->changed|bit;
    edit->preview_revision=++preview_revision;
    if (!edit->preview_revision) edit->preview_revision=++preview_revision;
    load_source(false);
}

void build_surface_stage(int material,uint32_t color,bool dye) {
    const QlcgSettlementPart *part=build_surface_selected();
    if (!part) return;
    BuildSurface *edit=&build.surface;
    edit->restore_color=dye;
    BuildFinish draft=finish_at(&edit->draft,edit->source);
    if (dye) draft.finish=(draft.finish&~(QlcgSurfaceFinish)QLCG_DYE_MASK)|QLCG_DYE_SET|(color&QLCG_DYE_MASK);
    else {
        const QlcgBuildingMaterialInfo *info=qlcg_building_material_info(material);
        if(!info) return;
        draft=(BuildFinish){qlcg_surface_replace(draft.finish,edit->source,material),0};
        edit->family=info->family;
        edit->saved_material=0;
    }
    set_draft(draft,finish_at(saved_appearance(part),edit->source));
}

QlcgMaterialControls build_surface_controls(void) {
    const BuildSurface *edit=&build.surface;
    QlcgSurfaceFinish finish=edit->draft.slots[edit->source];
    QlcgMaterialControls controls=qlcg_surface_controls(finish,edit->source,edit->draft.texture_depths[edit->source]);
    if(!(finish&QLCG_FINISH_CUSTOM) && edit->source==QLCG_BMAT_GLASS && edit->material==QLCG_BMAT_GLASS) {
        const QlcgSettlementPart *part=build_surface_selected();
        QlcgWindowOpening opening;
        if(part && part->parent>=0 && (part->flags&QLCG_PART_SURFACE) && qlcg_building_window_opening(part->model,&opening))
            controls.value[QLCG_MCTL_TRANSPARENCY]=(finish&QLCG_DYE_SET)?35:55;
    }
    return controls;
}

static void stage_custom(QlcgSavedMaterial preset,unsigned id) {
    const QlcgSettlementPart *part=build_surface_selected();
    if(!part) return;
    BuildSurface *edit=&build.surface;
    QlcgSurfaceFinish finish=qlcg_surface_replace(edit->draft.slots[edit->source],edit->source,preset.material);
    edit->restore_color=false;
    edit->saved_material=id;
    BuildFinish draft={qlcg_surface_custom(finish,preset.controls),preset.texture_depth};
    set_draft(draft,finish_at(saved_appearance(part),edit->source));
}

void build_surface_adjust(QlcgMaterialControls controls) {
    stage_custom((QlcgSavedMaterial){qlcg_material_pack(controls),(uint8_t)build.surface.material,controls.texture_depth},0);
}

void build_surface_use_material(unsigned index) {
    const MacroWorld *home=qlcg_lot_material_world(build.world);
    if(home && index<home->saved_material_count) stage_custom(home->saved_materials[index],index+1);
}

bool build_surface_save_material(void) {
    if(!build_surface_selected()) return false;
    BuildSurface *edit=&build.surface;
    QlcgMaterialControls controls=build_surface_controls();
    QlcgSavedMaterial material={qlcg_material_pack(controls),(uint8_t)edit->material,controls.texture_depth};
    MacroWorld *home=qlcg_lot_material_world(build.world);
    if(!qlcg_lot_save_material(home,material)) return false;
    edit->saved_material=home->saved_material_count;
    edit->preset_page=(int)((edit->saved_material-1)/SURFACE_PRESETS_PER_PAGE);
    edit->family=SURFACE_CUSTOM_FAMILY;
    edit->texture_picker=false;
    return true;
}

static bool commit_finish(BuildFinish finish,BuildFinish saved) {
    BuildSurface *edit=&build.surface;
    if (!build_contains(build.cx,build.cz)) return false;
    if(edit->roof && !same_finish(finish,saved)) {
        if(!build_roof_finish(edit->source,finish.finish,finish.depth)) return false;
    } else if (!same_finish(finish,saved)) {
        QlcgLot next;
        if (!qlcg_lot_copy(&next,build_lot())) return false;
        bool ok=qlcg_surface_assign_with_depth(&next.parts[edit->part].appearance,edit->source,finish.finish,finish.depth) &&
            build_plan_lot(build.cx,build.cz,&next);
        free(next.parts);
        if (!ok) return false;
        edit->revision=build_lot()->revision;
    }
    set_draft(finish,finish);
    edit->changed&=~(1u<<edit->source);
    return true;
}

bool build_surface_commit(bool reset) {
    const QlcgSettlementPart *part=build_surface_selected();
    if (!part) return false;
    BuildSurface *edit=&build.surface;
    BuildFinish saved=finish_at(saved_appearance(part),edit->source),draft=finish_at(&edit->draft,edit->source);
    if(!reset) return commit_finish(draft,saved);
    if(!same_finish(draft,saved)) {
        set_draft(saved,saved);
    } else if(edit->restore_color) {
        BuildFinish uncolored={saved.finish&~(QlcgSurfaceFinish)QLCG_DYE_MASK,saved.depth};
        return commit_finish(uncolored,saved);
    } else {
        int material=edit->source;
        QlcgWindowOpening opening;
        if(edit->source==QLCG_BMAT_GLASS && qlcg_building_window_opening(part->model,&opening))
            material=qlcg_building_window_pane_material(part->model);
        BuildFinish restored={qlcg_surface_replace(saved.finish,edit->source,material),0};
        if(!commit_finish(restored,saved)) return false;
    }
    load_source(true);
    return true;
}

static float part_ray(const RegionData *chunk,const QlcgLot *lot,int index,const float origin[3],
                      const float dir[3],float limit,int *source,bool *roof) {
    QlcgSettlementPart part;
    if (!qlcg_lot_scene_part(lot->parts,index,&part)) return limit;
    const QlcgBuildingModel *model=qlcg_lot_model(part.model);
    if (!model) return limit;
    const QlcgSettlementPart *root=lot->parts+index;
    while (root->parent>=0) root=lot->parts+root->parent;
    float base,dx,dz;
    if (!qlcg_settlement_part_base(chunk,root,&base,&dx,&dz)) return limit;
    float x=origin[0]-chunk->center_x-part.x,z=origin[2]-chunk->center_z-part.z;
    float y=origin[1]-base-part.y-(part.x-root->x+x)*dx-(part.z-root->z+z)*dz;
    float c=cosf(part.yaw),s=sinf(part.yaw),scale=part.scale;
    float o[]={(x*c+z*s)/scale,y/scale,(z*c-x*s)/scale};
    float d[]={(dir[0]*c+dir[2]*s)/scale,(dir[1]-dir[0]*dx-dir[2]*dz)/scale,(dir[2]*c-dir[0]*s)/scale};
    float lo[3],hi[3];
    for (int i=0;i<3;i++) {lo[i]=(float)model->bounds_min[i]-.001f;hi[i]=(float)model->bounds_max[i]+.001f;}
    if(model->grounding) {lo[1]=-INFINITY;hi[1]=INFINITY;}
    if (qlcg_ray_box_distance(o,d,lo,hi)>=limit || !qlcg_extra_load(part.model)) return limit;
    const LpGeometry *g=model->geometry;
    const float center=base+part.y+(part.x-root->x)*dx+(part.z-root->z)*dz;
    float *grounded=model->grounding?qlcg_settlement_grounded_positions(chunk,&part,model,center,dx,dz):NULL;
    const float *positions=grounded?grounded:g->positions;
    if(grounded) {
        o[1]=(origin[1]-center)/scale;
        d[1]=dir[1]/scale;
    }
    int triangle=-1,start=0;
    float hit=limit;
    for (int j=0;start<g->index_count;) {
        const QlcgBuildingDraw *draw=j<model->draw_count?model->draws+j:NULL;
        int end=draw?draw->start:g->index_count,side=0,face=-1;
        if (draw && start>=draw->start) {end=draw->start+draw->count;side=draw->side;j++;}
        if (end<=start) continue;
        end=qlcg_clampi(end,start,g->index_count);
        float nearest=qlcg_ray_mesh_face(positions,g->indices+start,end-start,o,d,hit,side,&face);
        if(face>=0) {
            float lx=part.x+x,lz=part.z+z;
            float ly=y+part.y,vy=dir[1]-dir[0]*dx-dir[2]*dz;
            if(!qlcg_lot_wall_aperture_at(lot,index,lx+dir[0]*nearest,ly+vy*nearest,lz+dir[2]*nearest)) {
                hit=nearest;
                triangle=start/3+face;
            } else {
                /* 斜视时远侧墙面仍可能可见 */
                for(int k=start;k<end;k+=3) {
                    float t=qlcg_ray_mesh_face(positions,g->indices+k,3,o,d,hit,side,NULL);
                    if(t<hit && !qlcg_lot_wall_aperture_at(lot,index,lx+dir[0]*t,ly+vy*t,lz+dir[2]*t)) {
                        hit=t;
                        triangle=k/3;
                    }
                }
            }
        }
        start=end;
    }
    free(grounded);
    if (triangle<0) return limit;
    if (!source) return hit;
    *source=QLCG_BMAT_OTHER;
    if (part.model!=lot->parts[index].model) {*source=-1;return hit;}
    if(roof) {
        int group=qlcg_roof_prefab_material(g,(unsigned)triangle);
        const QlcgBuildingItem *item=qlcg_building_item_from_handle(part.model);
        if(item && item->subtype==QLCG_ITEM_ROOF_TILE) group=qlcg_roof_tile_material(part.model);
        *roof=group>=0;
        if(*roof) {*source=group;return hit;}
    }
    for (unsigned i=0;i<model->material_span_count;i++) {
        int count=(int)qlcg_material_triangles(model->material_spans[i]);
        if (triangle<count) {*source=qlcg_material_code(model->material_spans[i]);break;}
        triangle-=count;
    }
    return hit;
}

float build_part_ray(const RegionData *chunk,const QlcgLot *lot,int index,const float origin[3],
                     const float dir[3],float limit,int *source) {
    return part_ray(chunk,lot,index,origin,dir,limit,source,NULL);
}

void build_surface_pick(const float origin[3],const float direction[3],float limit) {
    const QlcgLot *area=build_lot();
    if (build.surface.sources && build.surface.picker) {
        if(build.surface.texture_picker) build.surface.texture_picker=false;
        else build.surface.picker=SURFACE_CLOSED;
        return;
    }
    if (!area || area->type!=LOT_CUSTOM) return;
    QlcgParcel rect=build_active_bounds();
    int west=(int)floor(rect.x/32.),north=(int)floor(rect.z/32.);
    int east=(int)floor((rect.x+rect.width-1)/32.),south=(int)floor((rect.z+rect.depth-1)/32.);
    int pick=-1,source=-1,cx=0,cz=0;
    bool roof=false;
    for (int z=north;z<=south;z++) for (int x=west;x<=east;x++) {
        const QlcgLot *lot=qlcg_lot_at(build.world,x,z);
        if (!lot || !lot->count) continue;
        const RegionData *chunk=qlcg_region_chunk_at(build.region,(x-build.region->center_cx)*CHUNK_SIZE,
            (z-build.region->center_cz)*CHUNK_SIZE,NULL,NULL);
        if (!chunk) continue;
        for (int i=0;i<lot->count;i++) {
            if(!build_part_pickable(lot,x,z,i)) continue;
            int material;
            bool roof_hit=false;
            float hit=part_ray(chunk,lot,i,origin,direction,limit,&material,&roof_hit);
            if (hit<limit) {limit=hit;pick=i;source=material;cx=x;cz=z;roof=roof_hit;}
        }
    }
    if (pick<0) {build.surface=(BuildSurface){0};return;}
    if (!build_surface_tool()) build_surface_tool_set();
    if (build.surface.sources && build.cx==cx && build.cz==cz && build.surface.part==pick &&
        build.surface.roof==roof && source>=0 && (build.surface.sources&(1u<<source)) && build_surface_selected()) {
        build.surface.source=source;
        load_source(true);
    } else if (!select_surface(cx,cz,pick,source,roof)) return;
    for (int i=0;i<3;i++) build.surface.point[i]=origin[i]+limit*direction[i];
    build.surface.has_point=true;
}
