#include "systems/world/world_lot.h"
#include "systems/world/world_polity.h"
#include "systems/world/world_town.h"
/* 舆图按存档顺序合成图层 */
#include "atlas_view.h"
#include "../systems/world/astronomy.h"
#include "atlas_tiles.h"
#include "atlas_rain.h"
#include "atlas_vegetation.h"
#include "../systems/world/world_infinite.h"
#include "../systems/world/world_claims.h"
#include "../systems/world/world_civ_economy.h"
#include "../systems/world/climate_zone.h"
#include "../ui/ui_widgets.h"
#include "../ui/ui_sprite.h"
#include "../systems/world/faction_naming.h"
#include "../core/math_util.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

/* 中景隔级抽稀，近景保留四倍距 */
float qlcg_atlas_contour_unit(int level, int columns) {
    static const float units[3][12] = {
        {240,240,180,128,96,64,48,32,32,24,24,16},
        {560,480,480,360,360,320,320,240,240,120,120,100},
        {1024,960,720,512,400,320,320,256,256,128,128,64}
    };
    int size = columns <= 256 ? 0 : columns <= 512 ? 1 : 2;
    int l = qlcg_clampi(level, 4, QLCG_MAX_ATLAS_ZOOM);
    float u = units[size][qlcg_clampi(l, 4, 15) - 4];
    if (l > 15) u = ldexpf(u, 15 - l + qlcg_clampi((l - 14) / 2, 1, 2));
    return u;
}

/* 密度倍率与下限（与着色器一致） */
float qlcg_atlas_contour_step(int level, int columns, int density) {
    if (density <= 0) return 0.0f;
    float mult = (density == 1) ? 2.0f
               : (density == 2) ? 1.0f
               : (density == 3) ? 0.5f : 0.35f;
    return qlcg_maxf(QLCG_ATLAS_CONTOUR_MIN, qlcg_atlas_contour_unit(level, columns) * mult);
}

/* 统一投影入口：球面判背面，平面保持旧裁剪 */
static bool proj_point(const AtlasRenderer *ar, const MacroWorld *w, double wx, double wz,
                       float vp_x, float vp_y, float vp_w, float vp_h,
                       float *sx, float *sy) {
    if (ar->planet_view == PLANET_VIEW_GLOBE)
        return qlcg_atlas_world_to_screen_vis(ar, w, wx, wz, vp_x, vp_y, vp_w, vp_h, sx, sy);
    qlcg_atlas_world_to_screen(ar, w, wx, wz, vp_x, vp_y, vp_w, vp_h, sx, sy);
    return true;
}


static void draw_claims(const AtlasRenderer *ar,const MacroWorld *w,UiContext *ui,
                        AtlasViewport view,float opacity,int filter) {
    size_t worlds=w->planes?w->planes->count:1;
    float scale=calc_zoom_scale(ar,w,view.w);
    float wrap=ar->planet_view!=PLANET_VIEW_GLOBE&&!qlcg_world_flat(w)?w->circumference*scale:0;
    float margin=CHUNK_SIZE*scale;
    if(ar->planet_view==PLANET_VIEW_GLOBE)
        margin=CHUNK_SIZE*qlcg_atlas_globe_radius(ar,view.w,view.h)*6.2831853f/w->circumference;
    if (!filter && margin<1.5f*ui->met.size) return;
    float vertical=ar->planet_view==PLANET_VIEW_MERCATOR?margin*53:margin;
    static const int corners[4][2]={{0,0},{1,0},{1,1},{0,1}};
    for(size_t tile=0;tile<worlds;tile++) {
        const MacroWorld *source=w->planes?w->planes->items[tile]:w;
        if(!source->opt.artificial_enabled) continue;
        double period=w->circumference+(double)w->circumference/w->columns;
        double offset_x=((double)source->opt.plane_x-w->opt.plane_x)*period;
        double offset_z=((double)source->opt.plane_z-w->opt.plane_z)*period;
        size_t count;
        const QlcgChunkClaim *claims=qlcg_claims_list(source,&count);
        for(size_t i=0;i<count;i++) {
            const QlcgChunkClaim *claim=claims+i;
            if((filter==FILTER_COMMUNITY_CENTER&&claim->type!=QLCG_CENTER_CHUNK)||
               claim->faction>=source->faction_count) continue;
            const TerritoryFaction *f=source->factions+claim->faction;
            if(!qlcg_faction_has_territory(f)) continue;
            double wx=(double)claim->cx*CHUNK_SIZE+offset_x,wz=(double)claim->cz*CHUNK_SIZE+offset_z;
            float center_x,center_y;
            if(!proj_point(ar,w,wx+.5*CHUNK_SIZE,wz+.5*CHUNK_SIZE,view.x,view.y,view.w,view.h,&center_x,&center_y)) continue;
            if(center_x<view.x-margin-2||center_x>view.x+view.w+margin+2||
               center_y<view.y-vertical-2||center_y>view.y+view.h+vertical+2) continue;
            if(w->opt.play_mode==PLAY_MODE_SURVIVAL&&
               !qlcg_world_chunk_explored(w,(int)floor(wx/CHUNK_SIZE+.5),(int)floor(wz/CHUNK_SIZE+.5))) continue;
            const QlcgLot *lot=filter?NULL:qlcg_lot_local(source,claim->cx,claim->cz);
            int cell=qlcg_world_cell_at_wxz(source,(claim->cx+.5f)*CHUNK_SIZE,(claim->cz+.5f)*CHUNK_SIZE);
            int base=qlcg_district_base_owner(source,cell,claim->cx,claim->cz);
            bool exception=base!=claim->faction;
            if (!filter && !claim->edges && !lot && !exception) continue;
            float px[4],py[4];bool vis[4];int visible=0;
            float left=INFINITY,right=-INFINITY,top=INFINITY,bottom=-INFINITY;
            for(int k=0;k<4;k++) {
                vis[k]=proj_point(ar,w,wx+corners[k][0]*CHUNK_SIZE,wz+corners[k][1]*CHUNK_SIZE,
                                  view.x,view.y,view.w,view.h,px+k,py+k);
                if(!vis[k]) continue;
                if(wrap>0) px[k]=center_x+remainderf(px[k]-center_x,wrap);
                left=fminf(left,px[k]);right=fmaxf(right,px[k]);
                top=fminf(top,py[k]);bottom=fmaxf(bottom,py[k]);visible++;
            }
            if(!visible||right<view.x-2||left>view.x+view.w+2||bottom<view.y-2||top>view.y+view.h+2) continue;
            int depth=ar->display.border_depth-1;
            const TerritoryFaction *owner=filter?f:qlcg_polity_at_depth(source,f,depth);
            uint32_t main_color=owner->main_color;
            uint32_t color=ui_rgb_hex(main_color,(uint8_t)(255*opacity));
            if(!filter && lot && visible==4 && lot->type!=LOT_LAND &&
                (lot->type!=LOT_FLAG || claim->type==QLCG_CENTER_CHUNK)) {
                const ChunkTypeDef *def=qlcg_lot_type_def(lot->type);
                if(def) ui_draw_poly(ui,px,py,4,ui_rgb_hex(def->map_color>>8,116));
            }
            if(visible==4 && (filter==FILTER_COMMUNITY_CENTER || (exception && !source->districts))) {
                const TerritoryFaction *fill=qlcg_polity_at_depth(source,f,ar->polity_depth);
                ui_draw_poly(ui,px,py,4,ui_rgb_hex(fill->main_color,(uint8_t)(120*opacity)));
            }
            if (filter!=FILTER_COMMUNITY_CENTER && source->districts && ar->uploaded_border_depth==ar->display.border_depth) continue;
            float width=fmaxf(1.4f,1.6f*ui->met.size);
            for(int edge=0;edge<4;edge++) {
                int next=(edge+1)%4;
                if((filter!=FILTER_COMMUNITY_CENTER&&!(claim->edges&(1<<edge)))||!vis[edge]||!vis[next]) continue;
                int nx=claim->cx+qlcg_claim_directions[edge][0],nz=claim->cz+qlcg_claim_directions[edge][1];
                int neighbor=qlcg_district_owner(source,nx,nz);
                if (filter!=FILTER_COMMUNITY_CENTER && neighbor==claim->faction) continue;
                float shift_x=0,shift_y=0;
                if ((unsigned)neighbor<(unsigned)source->faction_count) {
                    if (!filter && qlcg_polity_at_depth(source,source->factions+neighbor,depth)==owner) continue;
                    float dx=px[next]-px[edge],dy=py[next]-py[edge],length=hypotf(dx,dy);
                    if(length>0) {
                        float nx=-dy/length,ny=dx/length;
                        float inward=(center_x-px[edge])*nx+(center_y-py[edge])*ny;
                        float shift=copysignf(fminf(width*.5f,fabsf(inward)*.8f),inward);
                        shift_x=nx*shift;shift_y=ny*shift;
                    }
                }
                ui_draw_line(ui,px[edge]+shift_x,py[edge]+shift_y,px[next]+shift_x,py[next]+shift_y,width,color);
            }
        }
    }
}

/* UI 提交后恢复舆图管线 */
static void draw_map_pass(const AtlasRenderer *ar, int id, float opacity, const AtlasTileView *tv, bool *textures_dirty) {
    const GLuint textures[] = { ar->data_tex0, ar->data_tex1, ar->sat_tex, tv->tex };
    glUseProgram(ar->prog);
    if(*textures_dirty) {
        for (int i = 0; i < 4; i++) {
            glActiveTexture(GL_TEXTURE0 + i);
            glBindTexture(GL_TEXTURE_2D, textures[i]);
        }
        *textures_dirty=false;
    }
    glEnable(GL_BLEND);
    if (id == LAYER_DAYLIGHT || id == LAYER_CONTOURS) glBlendFunc(GL_ZERO, GL_SRC_COLOR);
    else glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUniform1i(qlcg_gl_uniform(ar->prog, "uLayerId"), id);
    glUniform1f(qlcg_gl_uniform(ar->prog, "uLayerOpacity"), opacity);
    glBindVertexArray(ar->vao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glActiveTexture(GL_TEXTURE0);
}

enum { CHUNK_LABEL_CACHE=2048 };

typedef struct {
    const MacroWorld *world,*owner;
    int cx,cz;
    uint32_t delta,surface,territory,owner_delta,owner_surface,owner_territory,farms,draw;
    bool artificial;
    const ChunkTypeDef *type;
} ChunkLabel;

struct AtlasChunkCache {
    uint32_t draw;
    ChunkLabel items[CHUNK_LABEL_CACHE];
};

void qlcg_atlas_chunk_labels_release(AtlasRenderer *ar) {
    free(ar->chunk_labels);
    ar->chunk_labels=NULL;
}

static void draw_chunk_label(AtlasRenderer *ar,const MacroWorld *w,UiContext *ui,
                             const AtlasLayerSetting *layer,AtlasViewport vp,float font,int cx,int cz) {
    double wx=(cx+.5)*CHUNK_SIZE,wz=(cz+.5)*CHUNK_SIZE,lx,lz;
    float px,py;
    if (!qlcg_atlas_world_to_screen_vis(ar,w,wx,wz,vp.x,vp.y,vp.w,vp.h,&px,&py) ||
        px<vp.x || px>vp.x+vp.w || py<vp.y || py>vp.y+vp.h || !qlcg_world_chunk_explored(w,cx,cz)) return;
    const MacroWorld *owner=qlcg_infinite_resolve(w,wx,wz,&lx,&lz);
    if (!owner) return;
    unsigned hash=qlcg_hash_u32((uint32_t)cx*73856093u^(uint32_t)cz*19349663u);
    struct AtlasChunkCache *cache=ar->chunk_labels;
    ChunkLabel *entry=&cache->items[hash%CHUNK_LABEL_CACHE];
    bool same=entry->world==w && entry->owner==owner && entry->cx==cx && entry->cz==cz;
    if (same && entry->draw==cache->draw) return;
    uint32_t farms=qlcg_civ_farms_revision(owner);
    if (!same || entry->farms!=farms || entry->delta!=w->delta_version || entry->surface!=w->surface_revision ||
        entry->territory!=w->territory_revision || entry->owner_delta!=owner->delta_version ||
        entry->owner_surface!=owner->surface_revision || entry->owner_territory!=owner->territory_revision ||
        entry->artificial!=w->opt.artificial_enabled) {
        ChunkInspectInfo info;
        qlcg_world_inspect_chunk(w,cx,cz,&info);
        *entry=(ChunkLabel){w,owner,cx,cz,w->delta_version,w->surface_revision,w->territory_revision,
            owner->delta_version,owner->surface_revision,owner->territory_revision,farms,0,w->opt.artificial_enabled,qlcg_inspect_display_type(&info)};
    }
    entry->draw=cache->draw;
    if (!entry->type) return;
    uint8_t alpha=(uint8_t)(layer->opacity*235.0f);
    ui_draw_text_px_center(ui,UI_FACE_MONO,font,true,px+1,py+1,entry->type->code,ui_rgba(24,27,25,alpha));
    ui_draw_text_px_center(ui,UI_FACE_MONO,font,true,px,py,entry->type->code,ui_rgba(248,244,232,alpha));
}

static void draw_chunk_labels(AtlasRenderer *ar,const MacroWorld *w,UiContext *ui,
                              const AtlasLayerSetting *layer,AtlasViewport vp) {
    if (!ar->chunk_labels) ar->chunk_labels=calloc(1,sizeof(*ar->chunk_labels));
    if (!ar->chunk_labels) return;
    if (++ar->chunk_labels->draw==0) {
        memset(ar->chunk_labels,0,sizeof(*ar->chunk_labels));
        ar->chunk_labels->draw=1;
    }
    float scale=fmaxf(1,ui->met.scale);
    int nx=(int)fmaxf(1,floorf(vp.w/(72*scale))),nz=(int)fmaxf(1,floorf(vp.h/(56*scale)));
    if (ar->planet_view==PLANET_VIEW_GLOBE) {
        for (int z=0;z<nz;z++) for (int x=0;x<nx;x++) {
            double wx,wz;
            if (qlcg_atlas_screen_to_world_d(ar,w,vp.x+(x+.5f)*vp.w/nx,
                vp.y+(z+.5f)*vp.h/nz,vp.x,vp.y,vp.w,vp.h,&wx,&wz))
                draw_chunk_label(ar,w,ui,layer,vp,10*scale,(int)floor(wx/CHUNK_SIZE),(int)floor(wz/CHUNK_SIZE));
        }
        return;
    }
    double bounds[4];
    qlcg_atlas_planar_bounds(ar,w,vp.w,vp.h,bounds);
    int x0=(int)floor(bounds[0]/CHUNK_SIZE),x1=(int)floor(bounds[2]/CHUNK_SIZE);
    int z0=(int)floor(bounds[1]/CHUNK_SIZE),z1=(int)floor(bounds[3]/CHUNK_SIZE);
    int sx=(int)fmax(1,ceil((x1-x0+1)/(double)nx)),sz=(int)fmax(1,ceil((z1-z0+1)/(double)nz));
    x0=(int)ceil(x0/(double)sx)*sx;
    z0=(int)ceil(z0/(double)sz)*sz;
    for (int z=z0;z<=z1;z+=sz) for (int x=x0;x<=x1;x+=sx) {
        int cx=x;
        if (!qlcg_world_flat(w) && w->equator_chunks>0) {
            int width=w->equator_chunks;
            cx=(x+width/2)%width;
            if (cx<0) cx+=width;
            cx-=width/2;
        }
        draw_chunk_label(ar,w,ui,layer,vp,10*scale,cx,z);
    }
}

static void draw_vector_layer(AtlasRenderer *ar, const MacroWorld *w, UiContext *ui,
                              const AtlasLayerSetting *layer,
                              float vp_x, float vp_y, float vp_w, float vp_h) {
        /* 文明图层 */
        if (layer->id == LAYER_CIVILIZATION && w->opt.artificial_enabled) {
            draw_claims(ar,w,ui,(AtlasViewport){vp_x,vp_y,vp_w,vp_h},layer->opacity,0);
            qlcg_atlas_draw_water_claims(ar,w,ui,(AtlasViewport){vp_x,vp_y,vp_w,vp_h},layer->opacity,false);
            qlcg_atlas_draw_polities(ar,w,ui,(AtlasViewport){vp_x,vp_y,vp_w,vp_h},layer->opacity);
        }

        if (layer->id==LAYER_CHUNKS && ar->zoom>=10.5f)
            draw_chunk_labels(ar,w,ui,layer,(AtlasViewport){vp_x,vp_y,vp_w,vp_h});

}

/* 玩家箭头与投影切线 */
static void draw_player_marker(const AtlasRenderer *ar, const MacroWorld *w, UiContext *ui,
                               const AtlasPlayerMarker *player,
                               float x, float y, float width, float height) {
    if (!player) return;
    float sx, sy;
    if (!proj_point(ar, w, player->wx, player->wz, x, y, width, height, &sx, &sy)) return;
    float dx = sinf(player->yaw), dy = -cosf(player->yaw);
    if (ar->planet_view == PLANET_VIEW_GLOBE) {
        float lat = (float)(-player->wz / w->circumference * 6.283185307179586);
        float dl = (float)(player->wx / w->circumference * 6.283185307179586 - ar->globe_lon);
        float fx = dx, fz = dy;
        dx = cosf(lat) * cosf(dl) * fx + sinf(lat) * sinf(dl) * fz;
        dy = -sinf(ar->globe_lat) * cosf(lat) * sinf(dl) * fx +
             (cosf(ar->globe_lat) * cosf(lat) + sinf(ar->globe_lat) * sinf(lat) * cosf(dl)) * fz;
    } else if (ar->planet_view == PLANET_VIEW_MERCATOR) {
        float lat = (float)fmax(-1.55, fmin(1.55, player->wz / w->circumference * 6.283185307179586));
        dy *= 3.141592653589793f / (2.9f * cosf(lat));
    }
    float length = hypotf(dx, dy);
    if (length < 1e-6f) return;
    dx /= length;
    dy /= length;
    const float ax[4] = {11, -7, -3, -7}, ay[4] = {0, -7, 0, 7};
    float px[4], py[4];
    for (int i = 0; i < 4; i++) {
        px[i] = sx + ax[i] * dx - ay[i] * dy;
        py[i] = sy + ax[i] * dy + ay[i] * dx;
    }
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) % 4;
        ui_draw_line(ui, px[i] + 1, py[i] + 1, px[j] + 1, py[j] + 1, 4, ui_rgba(0, 0, 0, 100));
    }
    ui_draw_poly(ui, px, py, 4, ui_rgba(194, 51, 63, 255));
    for (int i = 0; i < 4; i++) {
        int j = (i + 1) % 4;
        ui_draw_line(ui, px[i], py[i], px[j], py[j], 2, ui_rgba(255, 255, 255, 255));
    }
}

static void flush_map_ui(UiContext *ui,bool *textures_dirty) {
    if(ui->vert_count>0)*textures_dirty=true;
    ui_flush(ui);
}

static void render_viewport(AtlasRenderer *ar, const MacroWorld *w,
                                const CalendarClock *clk, UiContext *ui,
                                float vp_x, float vp_y, float vp_w, float vp_h,
                                bool is_creator_preview, const AtlasPlayerMarker *player) {
    if (!w) return;
    bool textures_dirty=true;
    double t0 = qlcg_time_ms();

    bool survival = w->opt.play_mode == PLAY_MODE_SURVIVAL;
    if(qlcg_world_flat(w)) ar->planet_view=PLANET_VIEW_EQUIRECT;
    if (survival) {
        ar->planet_view = PLANET_VIEW_EQUIRECT;
        float local_zoom = qlcg_atlas_local_zoom(w, vp_w, vp_h);
        ar->zoom = ar->target_zoom = is_creator_preview ? local_zoom : fmaxf(ar->zoom, local_zoom);
        if (is_creator_preview)
            qlcg_atlas_center_on(ar, w, (w->spawn_cx + 0.5) * QLCG_CHUNK_SIZE_M,
                                 (w->spawn_cz + 0.5) * QLCG_CHUNK_SIZE_M, true);
    }

    if(qlcg_atlas_layer_opacity(&ar->display,LAYER_VEGETATION)<=0) qlcg_atlas_vegetation_release(ar);

    /* 全览档随视口比例换算：世界宽或高铺满 88% */
    {
        float prior=ar->overview_zoom;
        float base_scale = vp_w / w->circumference;
        float fit = qlcg_minf(vp_w, vp_h * (qlcg_world_flat(w)?1.0f:2.0f)) * 0.88f / w->circumference;
        if(qlcg_world_flat(w)) {
            double b[4];qlcg_infinite_bounds(w,b);
            fit=(float)(fmin(vp_w/(b[2]-b[0]),vp_h/(b[3]-b[1]))*.88);
        }
        if (base_scale > 0.0f && fit > 0.0f) {
            ar->overview_zoom = qlcg_clampf(2.0f + logf(fit / base_scale) / logf(1.42f),
                                            qlcg_world_flat(w)?-128.0f:(float)QLCG_MIN_ATLAS_ZOOM, (float)QLCG_MAX_ATLAS_ZOOM);
            if(qlcg_world_flat(w) && !survival && fabsf(ar->zoom-prior)<.001f)
                ar->zoom=ar->target_zoom=ar->overview_zoom;
        }
    }
    ar->polity_depth=qlcg_clampi((int)floorf((ar->zoom-ar->overview_zoom)/1.65f),0,
                                w->opt.polity_depth_max>0?w->opt.polity_depth_max-1:0);
    qlcg_atlas_sync_world(ar,w);
    if (ar->world_upload_pending) return;
    ar->last_vp_x = vp_x + ui->global_dx;
    ar->last_vp_y = vp_y + ui->global_dy;
    ar->last_vp_w = vp_w;
    ar->last_vp_h = vp_h;

    /* 按需分配并分帧烘焙 */
    qlcg_atlas_tiles_update(ar, w, vp_x, vp_y, vp_w, vp_h, 6.0);

    /* 雨云图层：降水场纹理（4 小时档，限流重建） */
    qlcg_atlas_rain_sync(ar, w, clk);

    flush_map_ui(ui,&textures_dirty);

    float zscale = calc_zoom_scale(ar, w, vp_w);
    AtlasTileView tile_view = {0};
    qlcg_atlas_tiles_view(ar->tiles,&tile_view);
    float utc_h  = clk && !w->opt.astronomy_enabled ? qlcg_utc_sun_hours(clk->unix_ms) : 12.0f;
    float sun_lon = (12.0f - utc_h) / 24.0f * 6.2831853f;
    float sun_lat = 0.1f;
    if (clk && !w->opt.astronomy_enabled) {
        CalendarSnapshot snap;
        qlcg_calendar_snapshot(clk, 0, &snap);
        sun_lat = sinf(snap.season_phase * 6.2831853f) * 0.409f;
    }

    AstraFrame astro={0};
    if (w->opt.astronomy_enabled) {
        qlcg_astra_sample(&w->opt, clk, 0, 0, NULL, &astro);
        sun_lon = astro.sun_lon; sun_lat = astro.sun_lat;
    }

    float draw_x = ar->last_vp_x, draw_y = ar->last_vp_y;
    float qv[24] = {
        draw_x,        draw_y,        0.0f, 0.0f,
        draw_x + vp_w, draw_y,        1.0f, 0.0f,
        draw_x + vp_w, draw_y + vp_h, 1.0f, 1.0f,
        draw_x,        draw_y,        0.0f, 0.0f,
        draw_x + vp_w, draw_y + vp_h, 1.0f, 1.0f,
        draw_x,        draw_y + vp_h, 0.0f, 1.0f
    };

    glDisable(GL_DEPTH_TEST);
    glUseProgram(ar->prog);
    /* 瓦片层级先于投影取值 */
    glUniform2f(qlcg_gl_uniform(ar->prog, "uScreen"), (float)ui->win_w, (float)ui->win_h);
    glUniform2f(qlcg_gl_uniform(ar->prog, "uVpSize"), vp_w, vp_h);
    glUniform2f(qlcg_gl_uniform(ar->prog, "uCamW"), ar->cam_wx, ar->cam_wz);
    {
        double n=ldexp(1,tile_view.level),world_z=ar->cam_wz,derivative=1;
        if(ar->planet_view==PLANET_VIEW_MERCATOR) {
            double lat=2*atan(exp(ar->cam_wz/((qlcg_world_depth(w)*.5))*1.45))-1.5707963267948966;
            world_z=lat/6.283185307179586*w->circumference;
            derivative=2*1.45/3.141592653589793*cos(lat);
        }
        double tx=(ar->cam_wx/w->circumference+.5)*n;
        double ty=(world_z/w->circumference+qlcg_world_z_offset(w))*n;
        tx-=floor(tx/n)*n;
        glUniform2f(qlcg_gl_uniform(ar->prog,"uTileOrigin"),(float)floor(tx),(float)floor(ty));
        glUniform2f(qlcg_gl_uniform(ar->prog,"uTileFraction"),(float)(tx-floor(tx)),(float)(ty-floor(ty)));
        double step=n/(w->circumference*zscale);
        glUniform2f(qlcg_gl_uniform(ar->prog,"uTilePixelStep"),(float)step,(float)(step*derivative));
    }
    glUniform1f(qlcg_gl_uniform(ar->prog, "uCirc"), w->circumference);
    glUniform1i(qlcg_gl_uniform(ar->prog, "uFlat"), qlcg_world_flat(w));
    glUniform4f(qlcg_gl_uniform(ar->prog,"uFlatRect"),ar->flat_rect[0],ar->flat_rect[1],ar->flat_rect[2],ar->flat_rect[3]);
    glUniform1f(qlcg_gl_uniform(ar->prog,"uFlatCells"),(float)w->columns);
    glUniform1f(qlcg_gl_uniform(ar->prog, "uFlatSun"), astro.sun[1]);
    glUniform1f(qlcg_gl_uniform(ar->prog, "uFlatEclipse"), astro.solar_cover);
    glUniform1i(qlcg_gl_uniform(ar->prog, "uFlatSolarType"), astro.solar_type);
    glUniform1f(qlcg_gl_uniform(ar->prog, "uZoomScale"), zscale);
    glUniform1i(qlcg_gl_uniform(ar->prog, "uViewMode"), (int)ar->planet_view);
    glUniform1i(qlcg_gl_uniform(ar->prog, "uSatMode"), ar->sat_mode ? 1 : 0);
    glUniform2f(qlcg_gl_uniform(ar->prog, "uGlobeRot"), ar->globe_lon, ar->globe_lat);
    glUniform1f(qlcg_gl_uniform(ar->prog, "uGlobeRadius"), qlcg_atlas_globe_radius(ar, vp_w, vp_h));
    glUniform1f(qlcg_gl_uniform(ar->prog, "uSunLon"), sun_lon);
    glUniform1f(qlcg_gl_uniform(ar->prog, "uSunLat"), sun_lat);
    glUniform1i(qlcg_gl_uniform(ar->prog,"uAstro"),w->opt.astronomy_enabled);
    glUniform3f(qlcg_gl_uniform(ar->prog,"uSolarPosition"),astro.sun_world[0],astro.sun_world[1],astro.sun_world[2]);
    glUniform3f(qlcg_gl_uniform(ar->prog,"uLunarPosition"),astro.moon_world[0],astro.moon_world[1],astro.moon_world[2]);
    glUniform1i(qlcg_gl_uniform(ar->prog,"uLunarEclipse"),astro.lunar_type);
    glUniform1f(qlcg_gl_uniform(ar->prog, "uSimTime"), w->sim_time);
    {
        /* 冰层相位 0..4；无冰时刻则整层不画 */
        bool ice_ok = w->ice_time_valid;
        glUniform1f(qlcg_gl_uniform(ar->prog, "uIcePhase"), ice_ok ? w->ice_time.phase : -1.0f);
        glUniform1i(qlcg_gl_uniform(ar->prog, "uIceValid"), ice_ok ? 1 : 0);
    }
    glUniform1i(qlcg_gl_uniform(ar->prog, "uContourDensity"), ar->display.contour_density);
    {
        /* 档位由视图决定，不等瓦片就绪 */
        float ring_px = ar->planet_view == PLANET_VIEW_GLOBE
                      ? qlcg_atlas_globe_radius(ar, vp_w, vp_h) * 6.2831853f
                      : zscale * w->circumference;
        int level = (int)ceilf(log2f(qlcg_maxf(ring_px / ATLAS_TILE_SCREEN_PX, 1.0f)));
        float cstep = qlcg_atlas_contour_step(level, w->columns, ar->display.contour_density);
        glUniform1f(qlcg_gl_uniform(ar->prog, "uContourStep"), cstep);
    }
    glUniform1f(qlcg_gl_uniform(ar->prog,"uDistrictSide"),(float)w->opt.chunks_per_cell);
    glUniform1i(qlcg_gl_uniform(ar->prog, "uQuickFilter"), (int)ar->quick_filter);
    glActiveTexture(GL_TEXTURE0 + 4);
    glBindTexture(GL_TEXTURE_2D, tile_view.meta);
    glActiveTexture(GL_TEXTURE0+6);
    glBindTexture(GL_TEXTURE_2D,tile_view.water);
    glActiveTexture(GL_TEXTURE0 + 5);
    glBindTexture(GL_TEXTURE_2D, ar->rain_tex);
    glActiveTexture(GL_TEXTURE0 + 8);
    glBindTexture(GL_TEXTURE_2D, ar->zone_tex);
    glActiveTexture(GL_TEXTURE0+9);
    glBindTexture(GL_TEXTURE_2D,ar->border_tex);
    glUniform1i(qlcg_gl_uniform(ar->prog, "uDetailLevel"), tile_view.level);
    glUniform1f(qlcg_gl_uniform(ar->prog, "uRiverMix"), tile_view.river_mix);
    glUniform1f(qlcg_gl_uniform(ar->prog, "uTileSamples"), (float)ATLAS_TILE_SAMPLE_PX);

    glBindVertexArray(ar->vao);
    glBindBuffer(GL_ARRAY_BUFFER, ar->vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(qv), qv);
    draw_map_pass(ar, -1, 1.0f, &tile_view,&textures_dirty);

    ui_clip_push(ui, vp_x, vp_y, vp_w, vp_h);

    /* 叠加层：球面与平面共用同一投影入口 */
    {
        if(tile_view.river_mix<1 || qlcg_world_flat(w)) {
            qlcg_atlas_draw_rivers(ar, w, ui, vp_x, vp_y, vp_w, vp_h);
            textures_dirty=true;
        }

        /* 列表从后向前绘制 */
        for (int i = LAYER_ID_COUNT - 1; i >= 0; i--) {
            const AtlasLayerSetting *layer = &ar->display.layers[i];
            if (!layer->on || layer->opacity <= 0.0f) continue;
            if (layer->id == LAYER_CAVES || layer->id == LAYER_MINES) continue;
            if (layer->id == LAYER_RAIN && !ar->rain_tex) continue;
            if (layer->id == LAYER_VEGETATION) {
                qlcg_atlas_draw_vegetation(ar,w,clk,ui,layer->opacity,vp_x,vp_y,vp_w,vp_h);
                textures_dirty=true;
            } else if (layer->id == LAYER_SOURCE_RIVERS) {
                flush_map_ui(ui,&textures_dirty);
                if(tile_view.river_mix>0) draw_map_pass(ar,layer->id,layer->opacity,&tile_view,&textures_dirty);
                if(tile_view.river_mix<1) {
                    qlcg_atlas_draw_sources(ar,w,ui,layer->opacity*(1-tile_view.river_mix),
                                           vp_x,vp_y,vp_w,vp_h);
                    textures_dirty=true;
                }
            } else if (layer->id == LAYER_CIVILIZATION || layer->id == LAYER_CHUNKS) {
                if (layer->id==LAYER_CIVILIZATION && w->jurisdiction) {
                    flush_map_ui(ui,&textures_dirty);
                    draw_map_pass(ar,ar->uploaded_border_depth==ar->display.border_depth?-5:-4,layer->opacity,&tile_view,&textures_dirty);
                }
                draw_vector_layer(ar, w, ui, layer, vp_x, vp_y, vp_w, vp_h);
                textures_dirty=true;
            } else {
                flush_map_ui(ui,&textures_dirty);
                draw_map_pass(ar, layer->id, layer->opacity, &tile_view,&textures_dirty);
            }
        }
        if (w->chunk_claims&&w->opt.artificial_enabled&&(ar->quick_filter==FILTER_COMMUNITY_CENTER||ar->quick_filter==FILTER_CLAIMED)) {
            if (ar->quick_filter==FILTER_CLAIMED && w->jurisdiction) {
                flush_map_ui(ui,&textures_dirty);
                draw_map_pass(ar,ar->uploaded_border_depth==ar->display.border_depth?-6:-4,1,&tile_view,&textures_dirty);
            }
            draw_claims(ar,w,ui,(AtlasViewport){vp_x,vp_y,vp_w,vp_h},1,ar->quick_filter);
            if (ar->quick_filter==FILTER_CLAIMED)
                qlcg_atlas_draw_water_claims(ar,w,ui,(AtlasViewport){vp_x,vp_y,vp_w,vp_h},1,true);
            textures_dirty=true;
        } else if (ar->quick_filter != FILTER_NONE) {
            flush_map_ui(ui,&textures_dirty);
            draw_map_pass(ar, -2, 1.0f, &tile_view,&textures_dirty);
        }

        qlcg_atlas_draw_roads(ar,w,ui,(AtlasViewport){vp_x,vp_y,vp_w,vp_h});
        textures_dirty=true;
        if(ar->astronomy_overlay&&w->opt.astronomy_enabled&&clk) {
            bool refresh=!ar->eclipse_ready||ar->eclipse_seed!=w->opt.seed||ar->eclipse_mode!=clk->mode;
            refresh=refresh||ar->eclipse_tilt!=w->opt.axial_tilt_deg||ar->eclipse_prograde!=w->opt.prograde;
            refresh=refresh||clk->unix_ms<ar->eclipse_checked||clk->unix_ms>ar->eclipse.end;
            if(refresh) {
                ar->eclipse_tilt=w->opt.axial_tilt_deg;ar->eclipse_prograde=w->opt.prograde;
                ar->eclipse_ready=true;ar->eclipse_seed=w->opt.seed;ar->eclipse_mode=clk->mode;ar->eclipse_checked=clk->unix_ms;
                if(qlcg_astra_eclipse_find(&w->opt,clk,&ar->eclipse)) {
                    unsigned char *pixels=malloc(ASTRA_CHART_W*ASTRA_CHART_H*4);
                    if(pixels) {
                        qlcg_astra_eclipse_chart(&w->opt,clk,&ar->eclipse,pixels);
                        if(!ar->eclipse_tex)glGenTextures(1,&ar->eclipse_tex);
                        glActiveTexture(GL_TEXTURE0+7);glBindTexture(GL_TEXTURE_2D,ar->eclipse_tex);
                        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,ASTRA_CHART_W,ASTRA_CHART_H,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);free(pixels);
                        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
                    }
                } else ar->eclipse.end=clk->unix_ms+86400000;
            }
            flush_map_ui(ui,&textures_dirty);glUseProgram(ar->prog);glActiveTexture(GL_TEXTURE0+7);glBindTexture(GL_TEXTURE_2D,ar->eclipse_tex);
            glUniform1i(qlcg_gl_uniform(ar->prog,"uEclipseChart"),7);
            glUniform1i(qlcg_gl_uniform(ar->prog,"uEclipseKind"),ar->eclipse.type?ar->eclipse.kind:0);
            draw_map_pass(ar,-3,1,&tile_view,&textures_dirty);
        }
        /* 活跃自然灾害事件波纹标记 */
        for (int i = 0; i < MAX_ACTIVE_EVENTS; i++) {
            const ActiveNaturalEvent *ev = &w->events[i];
            if (!ev->active || !qlcg_world_chunk_explored(w, (int)floorf(ev->wx / QLCG_CHUNK_SIZE_M),
                                                          (int)floorf(ev->wz / QLCG_CHUNK_SIZE_M))) continue;
            float sx, sy;
            if (!proj_point(ar, w, ev->wx, ev->wz, vp_x, vp_y, vp_w, vp_h, &sx, &sy)) continue;
            if (sx < vp_x || sx > vp_x + vp_w || sy < vp_y || sy > vp_y + vp_h) continue;
            float r_px = qlcg_clampf(ev->radius * zscale, 14.0f, 120.0f);
            ui_draw_circle(ui, sx, sy, r_px * (0.4f + 0.6f * fmodf(w->sim_time * 0.9f, 1.0f)), ui_rgba(220, 68, 52, 95));
            ui_draw_text_center(ui, FONT_BOLD, sx, sy - 10.0f, ev->title, ui_rgba(255, 230, 210, 245));
        }

        /* 出生点与玩家当前位置标记 */
        float sp_sx, sp_sy;
        const MacroWorld *spawn=qlcg_world_flat(w)?qlcg_infinite_find(w,0,0):w;
        double period=w->circumference+(double)w->circumference/w->columns;
        double sp_wx=spawn?(survival?(spawn->spawn_cx+.5)*QLCG_CHUNK_SIZE_M:spawn->spawn_wx):0;
        double sp_wz=spawn?(survival?(spawn->spawn_cz+.5)*QLCG_CHUNK_SIZE_M:spawn->spawn_wz):0;
        if(qlcg_world_flat(w)){sp_wx-=(double)w->opt.plane_x*period;sp_wz-=(double)w->opt.plane_z*period;}
        if (spawn && spawn->spawn_cell>=0 && proj_point(ar, w, sp_wx, sp_wz, vp_x, vp_y, vp_w, vp_h, &sp_sx, &sp_sy)) {
            ui_draw_circle(ui, sp_sx, sp_sy, 6.5f, ui_rgba(232, 184, 72, 245));
            ui_draw_circle(ui, sp_sx, sp_sy, 3.0f, ui_rgba(40, 32, 20, 255));
        }

        if (!is_creator_preview) {
            draw_player_marker(ar, w, ui, player, vp_x, vp_y, vp_w, vp_h);
        }
    }

    ui_clip_pop(ui);
    if (survival) {
        float alpha = ui->global_alpha;
        ui->global_alpha = 1.0f;
        double span = (double)zscale * QLCG_CHUNK_SIZE_M;
        double left = ar->cam_wx / QLCG_CHUNK_SIZE_M - vp_w / (2.0 * span);
        double top = ar->cam_wz / QLCG_CHUNK_SIZE_M - vp_h / (2.0 * span);
        int end_x = (int)ceil(left + vp_w / span);
        int end_z = (int)ceil(top + vp_h / span);
        for (int cz = (int)floor(top); cz < end_z; ++cz) {
            for (int cx = (int)floor(left); cx < end_x; ++cx) {
                float x = vp_x + (float)((cx - left) * span);
                float y = vp_y + (float)((cz - top) * span);
                double lx,lz;
                const MacroWorld *visible=qlcg_infinite_resolve(w,(cx+.5)*QLCG_CHUNK_SIZE_M,(cz+.5)*QLCG_CHUNK_SIZE_M,&lx,&lz);
                bool explored=visible && qlcg_world_chunk_explored(visible,(int)floor(lx/QLCG_CHUNK_SIZE_M),(int)floor(lz/QLCG_CHUNK_SIZE_M));
                if (!explored) {
                    float x0 = fmaxf(x, vp_x), y0 = fmaxf(y, vp_y);
                    float x1 = fminf(vp_x + (float)((cx + 1 - left) * span), vp_x + vp_w);
                    float y1 = fminf(vp_y + (float)((cz + 1 - top) * span), vp_y + vp_h);
                    ui_draw_rect(ui, x0, y0, x1 - x0, y1 - y0, ui_rgba(208, 198, 177, 255));
                } else if (is_creator_preview) {
                    ui_draw_border(ui, x, y, (float)span, (float)span, 1.0f, ui_rgba(36, 28, 19, 64));
                }
            }
        }
        ui->global_alpha = alpha;
    }
    ui_clip_push(ui,vp_x,vp_y,vp_w,vp_h);
    qlcg_atlas_draw_caves(ar,w,ui,vp_x,vp_y,vp_w,vp_h);
    ui_clip_pop(ui);
    flush_map_ui(ui,&textures_dirty);
    ar->last_render_ms = qlcg_time_ms() - t0;
}

static void render_viewed_world(AtlasRenderer *ar,const MacroWorld *w,
                                const CalendarClock *clk,UiContext *ui,
                                float x,float y,float width,float height,
                                bool preview,const AtlasPlayerMarker *player) {
    double dx=0,dz=0;
    const MacroWorld *view=w;
    AtlasPlayerMarker marker=player?*player:(AtlasPlayerMarker){0};
    if(w && qlcg_world_flat(w) && !preview) {
        double lx,lz;
        const MacroWorld *target=qlcg_infinite_resolve(w,ar->cam_wx,ar->cam_wz,&lx,&lz);
        if(target && target!=w) {
            double period=w->circumference+(double)w->circumference/w->columns;
            dx=((double)target->opt.plane_x-w->opt.plane_x)*period;
            dz=((double)target->opt.plane_z-w->opt.plane_z)*period;
            view=target;ar->cam_wx-=dx;ar->cam_wz-=dz;
            marker.wx-=dx;marker.wz-=dz;
        }
    }
    render_viewport(ar,view,clk,ui,x,y,width,height,preview,player?&marker:NULL);
    ar->cam_wx+=dx;ar->cam_wz+=dz;
}

void qlcg_atlas_render_player_viewport(AtlasRenderer *ar, const MacroWorld *w,
                                      const CalendarClock *clk, UiContext *ui,
                                      float x, float y, float width, float height,
                                      const AtlasPlayerMarker *player) {
    render_viewed_world(ar, w, clk, ui, x, y, width, height, false, player);
}

void qlcg_atlas_render_viewport(AtlasRenderer *ar, const MacroWorld *w,
                               const CalendarClock *clk, UiContext *ui,
                               float x, float y, float width, float height,
                               bool is_creator_preview, int player_cx, int player_cz) {
    AtlasPlayerMarker player = {(player_cx + 0.5) * QLCG_CHUNK_SIZE_M,
                                (player_cz + 0.5) * QLCG_CHUNK_SIZE_M, 0};
    render_viewed_world(ar, w, clk, ui, x, y, width, height, is_creator_preview, &player);
    if(w)ui_backdrop_capture(ui);
}
