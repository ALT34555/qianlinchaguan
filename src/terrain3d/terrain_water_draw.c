#include "terrain_water_mesh.h"
#include "terrain_waterfall_mesh.h"
#include "terrain_water_mist.h"
#include "ground_detail.h"
#include <stdlib.h>
#include "systems/world/cave_water.h"
#include "terrain_render_passes.h"
#include "terrain_ice_cells.h"
#include "water_reflection.h"
#include "core/dev_tools.h"
#include "core/math_util.h"
#include <math.h>

typedef struct {
    float x,y,z,distance,seed;
    float strength,mist;
} SpringDraw;

static int collect_springs(const RegionData *c,float ox,float oz,const float cam[3],
                           SpringDraw *out,int capacity) {
    int count=0;
    if(c->water_form==WATER_FORM_CUTOFF||!c->source_effects) return 0;
    for(int i=0;i<c->spring_count&&count<capacity;i++) {
        SpringEmitter s=c->springs[i];
        float x=ox+s.x,z=oz+s.z;
        float distance=hypotf(x-cam[0],z-cam[2]);
        if(distance>=260) continue;
        float gx=(s.x+CHUNK_SIZE*.5f)/c->step,gz=(s.z+CHUNK_SIZE*.5f)/c->step;
        int ix=qlcg_clampi((int)gx,0,CHUNK_CELLS-1);
        int iz=qlcg_clampi((int)gz,0,CHUNK_CELLS-1);
        if(qlcg_cell_draws_ice(c,ix,iz)) continue;
        int idx=((int)floorf(gz+.5f)+1)*c->width+(int)floorf(gx+.5f)+1;
        if(!c->source_effects[idx].spring) continue;
        float y=qlcg_region_water_at(c,s.x,s.z);
        if(!isfinite(y)||y<=-1e8f) continue;
        distance=hypotf(distance,y-cam[1]);
        if(distance>=260) continue;
        out[count++]=(SpringDraw){x,y,z,distance,(s.seed&65535)/65536.0f,s.strength,s.mist};
    }
    return count;
}

static void draw_spray(TerrainRenderer *tr, const TerrainVisualFrame *frame, int pixel_height,
                       const SpringDraw *emitters, int count, bool waterfall) {
    bool draw_mist=frame->settings->water_mist && (!waterfall || !frame->enhanced);
    if (!count || !tr->spring_prog || (!draw_mist && !frame->settings->particles)) return;
    GLuint program=qlcg_visual_program(tr,tr->spring_prog,QL_VIS_SPRING);
    qlcg_gl_program_point_size(true);
    glDepthMask(GL_FALSE);
    qlcg_visual_bind(tr,program);
    glUniformMatrix4fv(qlcg_gl_uniform(program,"uMVP"),1,GL_FALSE,frame->vp);
    glUniform1f(qlcg_gl_uniform(program,"uTime"),frame->time);
    glUniform1f(qlcg_gl_uniform(program,"uLight"),frame->sky.light_scale);
    glUniform1f(qlcg_gl_uniform(program,"uPixels"),(float)pixel_height);
    glUniform1f(qlcg_gl_uniform(program,"uDrops"),frame->settings->particles?1:0);
    glUniform1f(qlcg_gl_uniform(program,"uFallSpray"),waterfall?1:.25f);
    GLint mist=qlcg_gl_uniform(program,"uMist"),strength=qlcg_gl_uniform(program,"uStrength");
    GLint origin=qlcg_gl_uniform(program,"uOrigin"),seed=qlcg_gl_uniform(program,"uSeed");
    GLint distance=qlcg_gl_uniform(program,"uDistance");
    glBindVertexArray(tr->weather_vao);
    for (int i=0;i<count;i++) {
        const SpringDraw *a=emitters+i;
        glUniform1f(mist,draw_mist?a->mist:0);
        glUniform1f(strength,a->strength);
        glUniform3f(origin,a->x,a->y,a->z);
        glUniform1f(seed,a->seed);
        glUniform1f(distance,a->distance);
        int first=frame->settings->particles?0:48;
        glDrawArrays(GL_POINTS,first,(draw_mist?72:48)-first);
    }
    if (waterfall) glUniform1f(qlcg_gl_uniform(program,"uFallSpray"),0);
    glDepthMask(GL_TRUE);
    qlcg_gl_program_point_size(false);
}

enum { FALL_RANGE=245, FALL_SLOT_SIDE=2*(FALL_RANGE/CHUNK_SIZE+2)+1 };
typedef struct { int slot,count; float distance; } VisibleFall;

static int river_openings(const TerrainChunkGPU *gpu,const RegionData *c,GLuint program,float ox,float oz) {
    GLfloat paths[QLCG_CAVE_CHUNK_MAX][4],spans[QLCG_CAVE_CHUNK_MAX][4];
    int count=0;
    for(int i=0;i<c->caves->count && i<QLCG_CAVE_CHUNK_MAX;i++){
        const QlcgCave *v=c->caves->caves+i;
        if(v->kind!=CAVE_KIND_CURTAIN || gpu->falls.widths[i]<=0)continue;
        float x=v->segs[0].bx,z=v->segs[0].bz,dx=v->portal_x[0]-x,dz=v->portal_z[0]-z;
        float len=fmaxf(.01f,hypotf(dx,dz));
        paths[count][0]=x+ox;
        paths[count][1]=z+oz;
        paths[count][2]=dx/len;
        paths[count][3]=dz/len;
        spans[count][0]=gpu->falls.widths[i];
        spans[count][1]=len;
        spans[count][2]=v->water_level;
        spans[count][3]=v->lip_level;
        count++;
    }
    if(count){
        glUniform4fv(qlcg_gl_uniform(program,"uOpeningPath[0]"),count,paths[0]);
        glUniform4fv(qlcg_gl_uniform(program,"uOpeningSpan[0]"),count,spans[0]);
    }
    return count;
}

static int back_to_front(const void *left,const void *right) {
    const VisibleFall *a=left,*b=right;
    return (a->distance<b->distance)-(a->distance>b->distance);
}

static void draw_waterfalls(TerrainRenderer *tr,const RegionStream *st,const TerrainVisualFrame *frame,
                            const float mvp[16],VisibleFall *items,int count) {
    if(!count || !tr->waterfall_prog)return;
    GLuint prog=tr->waterfall_prog;
    qsort(items,count,sizeof(*items),back_to_front);
    qlcg_visual_bind(tr,prog);
    glDepthMask(GL_FALSE);
    glUniformMatrix4fv(qlcg_gl_uniform(prog,"uMVP"),1,GL_FALSE,mvp);
    glUniform3fv(qlcg_gl_uniform(prog,"uCamPos"),1,frame->camera);
    glUniform3fv(qlcg_gl_uniform(prog,"uSunDir"),1,frame->sky.sun_dir);
    glUniform1f(qlcg_gl_uniform(prog,"uTime"),frame->time);
    glUniform1i(qlcg_gl_uniform(prog,"uPaint"),frame->paint);
    glUniform1i(qlcg_gl_uniform(prog,"uUnderwater"),frame->underwater);
    glUniform1f(qlcg_gl_uniform(prog,"uLightScale"),frame->sky.light_scale);
    glUniform3fv(qlcg_gl_uniform(prog,"uFogCol"),1,frame->sky.horizon);
    glUniform2f(qlcg_gl_uniform(prog,"uFogRange"),frame->fog[0],frame->fog[1]);
    const float deep[]={.26f,.58f,.60f},white[]={.94f,.98f,.98f};
    glUniform3fv(qlcg_gl_uniform(prog,"uDeep"),1,frame->paint?frame->colors.sky:deep);
    glUniform3fv(qlcg_gl_uniform(prog,"uSpume"),1,frame->paint?frame->colors.paper:white);
    GLint offset=qlcg_gl_uniform(prog,"uChunkOffset");
    for(int i=0;i<count;i++){
        int slot=items[i].slot;const RegionData *c=st->slots[slot].data;
        glUniform3f(offset,(float)((double)c->center_x-tr->anchor_x),0,(float)((double)c->center_z-tr->anchor_z));
        glBindVertexArray(tr->chunks[slot].falls.vao);
        glDrawArrays(GL_TRIANGLES,0,items[i].count);
    }
    glDepthMask(GL_TRUE);
}

void qlcg_terrain_draw_water(TerrainRenderer *tr, const RegionData *reg, const TerrainVisualFrame *frame,
                             const TerrainFrustum *frustum, const float relative_mvp[16],
                             const float sky_top[3], const float sky_bot[3], int pixel_height,
                             const TerrainEditArea *edit_area,float edit_opacity) {
    const GameSettings *s=frame->settings;
    const SkyClimate *sky=&frame->sky;
    const float *cam_pos=frame->camera;
    const RegionStream *st=reg->stream;
    float fog_near=frame->fog[0], fog_far=frame->fog[1];
    bool underwater=frame->underwater;
    bool enhanced_mist=frame->enhanced && s->water_mist && !underwater;
    bool fall_spray=!underwater && (s->particles || (s->water_mist && !frame->enhanced));
    TerrainMistBatch mist={0};
    GLuint water_prog=qlcg_visual_program(tr,tr->water_prog,QL_VIS_WATER);
    /* 4a. 冰顶：先于开水画，避免叠色 */
    if (!qlcg_dev_skip_draw(QLCG_DEV_SKIP_ICE) && tr->ice_vis.ice_top_prog) {
        GLuint ip=qlcg_visual_program(tr,tr->ice_vis.ice_top_prog,QL_VIS_ICE);
        QLCG_DEV_ONLY(int dbg_draw = 0;)
        qlcg_visual_bind(tr,ip);
        qlcg_terrain_bind_edit_area(ip,tr,edit_area,edit_opacity);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDisable(GL_CULL_FACE);
        /* 冰顶与水共面：多边形偏移稳定压住水面，消除远处闪烁 */
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-1.0f, -8.0f);
        glUniform1i(qlcg_gl_uniform(ip,"uUnderwater"),underwater?1:0);
        glUniformMatrix4fv(qlcg_gl_uniform(ip, "uMVP"), 1, GL_FALSE, relative_mvp);
        glUniform3f(qlcg_gl_uniform(ip, "uCamPos"), cam_pos[0], cam_pos[1], cam_pos[2]);
        glUniform3f(qlcg_gl_uniform(ip, "uSunDir"), sky->sun_dir[0], sky->sun_dir[1], sky->sun_dir[2]);
        glUniform3f(qlcg_gl_uniform(ip, "uFogCol"), sky_bot[0], sky_bot[1], sky_bot[2]);
        glUniform3f(qlcg_gl_uniform(ip, "uZenith"), sky_top[0], sky_top[1], sky_top[2]);
        glUniform2f(qlcg_gl_uniform(ip, "uFogRange"), fog_near, fog_far);
        glUniform1f(qlcg_gl_uniform(ip, "uLightScale"), sky->light_scale);
        glUniform3f(qlcg_gl_uniform(ip, "uTint"), sky->tint[0], sky->tint[1], sky->tint[2]);
        glUniform1f(qlcg_gl_uniform(ip, "uLift"), tr->ice_lift);
        GLint u_bottom = qlcg_gl_uniform(ip, "uBottom");
        GLint u_off = qlcg_gl_uniform(ip, "uChunkOffset");
        for (int pass = 0; pass < 2; pass++) {
            glUniform1i(u_bottom, pass);
            for (int i = 0; i < st->count; i++) {
                int slot = st->active[i];
                RegionData *c = st->slots[slot].data;
                TerrainChunkGPU *g = &tr->chunks[slot];
                if (g->ice_idx_count <= 0) continue;
                if(!qlcg_frustum_bounds(frustum,&g->bounds))continue;
                int ddx = c->center_cx-st->center_cx, ddz = c->center_cz-st->center_cz;
                if (ddx*ddx+ddz*ddz > (st->radius+0.5f)*(st->radius+0.5f)) continue;
                float cxw = (float)((double)c->center_x - tr->anchor_x);
                float czw = (float)((double)c->center_z - tr->anchor_z);
                float d2 = (cxw-cam_pos[0])*(cxw-cam_pos[0]) + (czw-cam_pos[2])*(czw-cam_pos[2]);
                if (pass == 1 && !underwater && d2 > 60.0f*60.0f) continue;
                /* 冰底只在相机低于该块水面时才可能看见 */
                if (pass == 1) {
                    int mid = (c->height / 2) * c->width + c->width / 2;
                    float wl_c = c->water_levels ? c->water_levels[mid] : -1e9f;
                    if (cam_pos[1] > wl_c + 0.05f) continue;
                }
                glUniform3f(u_off, cxw, 0.0f, czw);
                glBindVertexArray(g->water_vao);
                glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g->ice_ebo);
                glDrawElements(GL_TRIANGLES, g->ice_idx_count, GL_UNSIGNED_INT, 0);
                QLCG_DEV_ONLY(dbg_draw++;)
            }
        }
        qlcg_dev_ice_pass(dbg_draw, underwater, tr->ice_lift);
    }
    glDisable(GL_POLYGON_OFFSET_FILL);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if(frame->paint) glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
    else if(frame->enhanced) glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    qlcg_visual_bind(tr,water_prog);
    qlcg_terrain_bind_edit_area(water_prog,tr,edit_area,edit_opacity);
    qlcg_reflection_uniforms(tr);
    glUniform1f(qlcg_gl_uniform(water_prog,"uSkyReflection"),s->water_reflections?1.0f:0.0f);
    glUniform1i(qlcg_gl_uniform(water_prog,"uWaterDetail"),s->graphics_preset>=PRESET_HIGH);
    glUniform1i(qlcg_gl_uniform(water_prog,"uUnderwater"),underwater?1:0);
    glUniform2f(qlcg_gl_uniform(water_prog,"uWorldOrigin"),(float)fmod(tr->anchor_x,4096.0),(float)fmod(tr->anchor_z,4096.0));
    glUniformMatrix4fv(qlcg_gl_uniform(water_prog, "uMVP"), 1, GL_FALSE, relative_mvp);
    glUniform3f(qlcg_gl_uniform(water_prog, "uCamPos"), cam_pos[0], cam_pos[1], cam_pos[2]);
    glUniform3f(qlcg_gl_uniform(water_prog, "uSunDir"), sky->sun_dir[0], sky->sun_dir[1], sky->sun_dir[2]);
    if(!frame->paint) {
        glUniform3f(qlcg_gl_uniform(water_prog, "uFogCol"), sky_bot[0], sky_bot[1], sky_bot[2]);
        glUniform1f(qlcg_gl_uniform(water_prog, "uLightScale"), sky->light_scale);
        glUniform3f(qlcg_gl_uniform(water_prog, "uZenith"), sky_top[0], sky_top[1], sky_top[2]);
        glUniform3f(qlcg_gl_uniform(water_prog, "uTint"), sky->tint[0], sky->tint[1], sky->tint[2]);
        glUniform3f(qlcg_gl_uniform(water_prog, "uGlowColor"), sky->glow[0], sky->glow[1], sky->glow[2]);
        glUniform1f(qlcg_gl_uniform(water_prog, "uGlow"), sky->glow_amt);
        glUniform3f(qlcg_gl_uniform(water_prog, "uMoonDir"), sky->moon_dir[0], sky->moon_dir[1], sky->moon_dir[2]);
        glUniform1f(qlcg_gl_uniform(water_prog, "uMoon"), sky->moon);
        glUniform1f(qlcg_gl_uniform(water_prog, "uWind"), qlcg_clampf(frame->grass_wind, 0.0f, 1.0f));
        bool has_detail = frame->enhanced && tr->water_detail_tex != 0;
        glUniform1i(qlcg_gl_uniform(water_prog, "uWaterDetailReady"), has_detail ? 1 : 0);
        if(has_detail) {
            glActiveTexture(GL_TEXTURE0 + QLCG_WATER_DETAIL_UNIT);
            glBindTexture(GL_TEXTURE_2D, tr->water_detail_tex);
            glActiveTexture(GL_TEXTURE0);
        }
    }
    glUniform2f(qlcg_gl_uniform(water_prog, "uFogRange"), fog_near, fog_far);
    glUniform1f(qlcg_gl_uniform(water_prog, "uTime"), frame->time);
    glUniform1f(qlcg_gl_uniform(water_prog, "uWaveAmp"), s->water_waves ? 1.0f : 0.0f);
    GLint cave_pass=qlcg_gl_uniform(water_prog,"uCaveWater");glUniform1i(cave_pass,0);
    VisibleFall drops[FALL_SLOT_SIDE*FALL_SLOT_SIDE];int drops_count=0;
    SpringDraw falls[16];int fall_count=0;
    GLint opening_count=qlcg_gl_uniform(water_prog,"uOpeningCount");glUniform1i(opening_count,0);
    GLint water_offset = qlcg_gl_uniform(water_prog, "uChunkOffset");
    GLint water_form = qlcg_gl_uniform(water_prog, "uWaterForm");
    SpringDraw springs[16];
    int spring_count=0;
    glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-1.0f,-8.0f);
    for (int i = 0; i < st->count; i++) {
        int slot = st->active[i];
        RegionData *c = st->slots[slot].data;
        TerrainChunkGPU *gpu=tr->chunks+slot;
        uint32_t revision=qlcg_cave_water_chunk_revision(c);
        if(c->river_stations && gpu->river_revision!=revision)qlcg_water_mesh_refresh_ice(gpu,c);
        bool cave=gpu->cave_visible && c->caves && c->water_world && c->water_world->opt.cave_generation>=QLCG_CAVES_WATER;
        if(gpu->water_idx_count<=0 && !cave && !c->has_source_drop)continue;
        if(!qlcg_frustum_bounds(frustum,&tr->chunks[slot].bounds))continue;
        int dx = c->center_cx-st->center_cx, dz = c->center_cz-st->center_cz;
        if (dx*dx+dz*dz > (st->radius+0.5f)*(st->radius+0.5f)) continue;
        float ox=(float)((double)c->center_x-tr->anchor_x);
        float oz=(float)((double)c->center_z-tr->anchor_z);
        float distance=hypotf(ox-cam_pos[0],oz-cam_pos[2]);
        uint32_t seed=(uint32_t)c->center_cx*73856093u^(uint32_t)c->center_cz*19349663u;
        bool mouth=false,stream_film=false;
        if(gpu->terrain_ready && distance<FALL_RANGE+23 && (c->has_source_drop || cave)){
            bool curtain=false;
            if(cave)for(int k=0;k<c->caves->count && !curtain;k++)curtain=c->caves->caves[k].kind==CAVE_KIND_CURTAIN;
            bool cave_falls=cave && (curtain || c->caves->has_river);
            int count=(cave_falls || c->has_source_drop)?qlcg_waterfall_prepare(gpu,c,cave_falls):0;
            if(count>0){
                bool has_mouth=curtain && count>gpu->falls.stream_count+gpu->falls.river_count;
                stream_film=gpu->falls.stream_count>0 && distance<190;
                mouth=has_mouth && distance<190;
                if(drops_count<(int)(sizeof(drops)/sizeof(*drops)))
                    drops[drops_count++]=(VisibleFall){slot,count,distance};
                if(enhanced_mist && gpu->falls.stream_count>0){
                    for(int j=0;j<TERRAIN_STREAM_IMPACTS;j++)
                        qlcg_water_mist_collect(&mist,frustum,cam_pos,gpu->falls.stream_impacts[j],ox,oz,
                            seed^(157u+j),WATER_MIST_STREAM);
                }
                if(has_mouth && (enhanced_mist || fall_spray)){
                    const TerrainWaterImpact *last=NULL;
                    for(int j=0;j<QLCG_CAVE_CHUNK_MAX;j++){
                        const TerrainWaterImpact *p=gpu->falls.curtain_impacts+j;
                        if(p->strength<=0)continue;
                        last=p;
                        if(enhanced_mist)
                            qlcg_water_mist_collect(&mist,frustum,cam_pos,*p,ox,oz,seed^(229u+j),WATER_MIST_CURTAIN);
                    }
                    if(last && fall_spray && fall_count+spring_count<16)
                        falls[fall_count++]=(SpringDraw){ox+last->x,last->y,oz+last->z,distance,.37f,
                            last->strength,last->strength};
                }
            }
        }
        glUniform3f(water_offset,ox,0,oz);
        glUniform1i(water_form,(int)c->water_form);
        if(cave){
            glUniform1i(water_form,WATER_FORM_NORMAL);
            glUniform1i(cave_pass,1);qlcg_cave_water_draw_chunk(gpu,c);glUniform1i(cave_pass,0);
            glUniform1i(water_form,(int)c->water_form);
        }
        if(!gpu->water_idx_count)continue;
        if(mouth)glUniform1i(opening_count,river_openings(gpu,c,water_prog,ox,oz));
        glBindVertexArray(tr->chunks[slot].water_vao);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, tr->chunks[slot].water_ebo);
        int base=stream_film?gpu->stream_base_count:0,solid=gpu->water_idx_count-base;
        if(solid)glDrawElements(GL_TRIANGLES,solid,GL_UNSIGNED_INT,0);
        if(base){
            glDepthMask(GL_FALSE);
            glDrawElements(GL_TRIANGLES,base,GL_UNSIGNED_INT,(void *)((size_t)solid*sizeof(uint32_t)));
            glDepthMask(GL_TRUE);
        }
        if(mouth)glUniform1i(opening_count,0);
        if(c->water_form!=WATER_FORM_CUTOFF && (enhanced_mist || fall_spray)) {
            for(int j=0;j<4 && (enhanced_mist || fall_count+spring_count<16);j++) {
                TerrainWaterImpact impact=gpu->fall_emitters[j];
                if(impact.drop<=1)continue;
                int ix=qlcg_clampi((int)((impact.x+16)/c->step),0,CHUNK_CELLS-1);
                int iz=qlcg_clampi((int)((impact.z+16)/c->step),0,CHUNK_CELLS-1);
                if(qlcg_cell_draws_ice(c,ix,iz)) continue;
                if(c->river_stations){
                    RiverVertexFlow v=c->river_stations[(iz+1)*c->width+ix+1];
                    if(v.station.source){
                        float supply=qlcg_cave_reach_water_in_chunk(c,v.station,v.supply).flow;
                        if(supply<.01f)continue;
                        impact.strength=sqrtf(supply);
                    }
                }
                impact.y+=.12f;
                if(enhanced_mist)
                    qlcg_water_mist_collect(&mist,frustum,cam_pos,impact,ox,oz,seed^j,WATER_MIST_DROP);
                if(!fall_spray || fall_count+spring_count>=16)continue;
                float distance=hypotf(hypotf(ox+impact.x-cam_pos[0],oz+impact.z-cam_pos[2]),impact.y-cam_pos[1]);
                if(distance<420) falls[fall_count++]=(SpringDraw){ox+impact.x,impact.y,oz+impact.z,distance,
                    (qlcg_hash_u32(seed^j)&65535)/65536.0f,1,1};
            }
        }
        if((s->particles||s->water_mist)&&!underwater&&c->spring_count)
            spring_count+=collect_springs(c,ox,oz,cam_pos,springs+spring_count,16-spring_count-fall_count);
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    if(frame->enhanced) glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    draw_waterfalls(tr,st,frame,relative_mvp,drops,drops_count);
    qlcg_water_mist_draw(tr,frame,relative_mvp,&mist);
    draw_spray(tr,frame,pixel_height,falls,fall_count,true);
    draw_spray(tr,frame,pixel_height,springs,spring_count,false);

    /* 4b. 浮冰、破冰碎片与裂纹 */
    if (!qlcg_dev_skip_draw(QLCG_DEV_SKIP_ICE)) {
        qlcg_ice_visual_draw_flow(tr, frame->vp, cam_pos, sky_bot, fog_near, fog_far, sky->light_scale,
                                  sky->sun_dir, sky->tint, frame->time);
        qlcg_ice_visual_draw_cracks(tr, frame->vp, cam_pos, sky_bot, fog_near, fog_far, sky->light_scale);
    }
}
