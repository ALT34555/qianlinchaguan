/* 舆图政体层级与旗名避让 */
#include "atlas_view.h"
#include "systems/world/world_infinite.h"
#include "systems/world/world_polity.h"
#include "systems/world/faction_naming.h"
#include "ui/ui_sprite.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const TerritoryFaction *flag;
    float x,y;
} FlagMark;

struct AtlasPolityMarks {
    FlagMark *items;
    size_t capacity;
    uint8_t *occupied;
    size_t cells;
};

void qlcg_atlas_polity_marks_release(AtlasRenderer *ar) {
    struct AtlasPolityMarks *marks=ar->polity_marks;
    if (!marks) return;
    free(marks->items);free(marks->occupied);free(marks);
    ar->polity_marks=NULL;
}

static int importance(const void *a,const void *b) {
    const TerritoryFaction *p=((const FlagMark *)a)->flag,*q=((const FlagMark *)b)->flag;
    if (p->is_player!=q->is_player) return q->is_player-p->is_player;
    if (p->depth!=q->depth) return p->depth-q->depth;
    if (p->subtree_size!=q->subtree_size) return q->subtree_size-p->subtree_size;
    return strcmp(p->uid,q->uid);
}

typedef struct {int left,top,right,bottom;} GridBox;

static GridBox bounds(AtlasViewport rect,float step,int cols,int rows) {
    return (GridBox){qlcg_clampi((int)floorf(rect.x/step),0,cols-1),
        qlcg_clampi((int)floorf(rect.y/step),0,rows-1),
        qlcg_clampi((int)floorf((rect.x+rect.w)/step),0,cols-1),
        qlcg_clampi((int)floorf((rect.y+rect.h)/step),0,rows-1)};
}

static bool space_free(const uint8_t *grid,int cols,GridBox box) {
    for (int y=box.top;y<=box.bottom;y++) for (int x=box.left;x<=box.right;x++)
        if (grid[y*cols+x]) return false;
    return true;
}

static void occupy(uint8_t *grid,int cols,GridBox box) {
    for (int y=box.top;y<=box.bottom;y++)
        memset(grid+y*cols+box.left,1,(size_t)(box.right-box.left+1));
}

void qlcg_atlas_draw_polities(AtlasRenderer *ar,const MacroWorld *w,UiContext *ui,AtlasViewport view,float opacity) {
    if (!ar->polity_marks) ar->polity_marks=calloc(1,sizeof(*ar->polity_marks));
    struct AtlasPolityMarks *m=ar->polity_marks;
    if (!m || view.w<1 || view.h<1) return;
    size_t count=0,planes=w->planes?w->planes->count:1;
    double period=w->circumference+(double)w->circumference/w->columns;
    for (size_t t=0;t<planes;t++) {
        const MacroWorld *source=w->planes?w->planes->items[t]:w;
        double ox=((double)source->opt.plane_x-w->opt.plane_x)*period;
        double oz=((double)source->opt.plane_z-w->opt.plane_z)*period;
        for (int i=0;i<source->faction_count;i++) {
            const TerritoryFaction *f=source->factions+i;
            if (!f->active || (!f->is_player && f->depth>ar->polity_depth) ||
                !qlcg_world_chunk_explored(source,f->cx,f->cz)) continue;
            float x,y;
            if (!qlcg_atlas_world_to_screen_vis(ar,w,ox+f->wx,oz+f->wz,view.x,view.y,view.w,view.h,&x,&y) ||
                x<view.x || y<view.y || x>view.x+view.w || y>view.y+view.h) continue;
            if (count==m->capacity) {
                size_t cap=m->capacity?m->capacity*2:64;
                FlagMark *more=realloc(m->items,cap*sizeof(*more));
                if (!more) return;
                m->items=more;m->capacity=cap;
            }
            m->items[count++]=(FlagMark){f,x-view.x,y-view.y};
        }
    }
    if (!count) return;
    qsort(m->items,count,sizeof(*m->items),importance);
    float z=ui->met.size,step=fmaxf(3.f,4.f*z);
    int cols=(int)ceilf(view.w/step),rows=(int)ceilf(view.h/step);
    size_t cells=(size_t)cols*rows;
    if (cells>m->cells) {
        uint8_t *grid=realloc(m->occupied,cells);
        if (!grid) return;
        m->occupied=grid;m->cells=cells;
    }
    memset(m->occupied,0,cells);
    const SpriteDef *pin=ui_sprite_by_name("flag-pin");
    float px=11.5f*ui->met.scale,line=ui_line_height(UI_FACE_BODY,px);
    float saved=ui->global_alpha;
    ui->global_alpha*=opacity;
    for (size_t i=0;i<count;i++) {
        FlagMark mark=m->items[i];
        const TerritoryFaction *f=mark.flag;
        float size=(f->is_player?27.f:16.f+fminf(8.f,ar->polity_depth))*z;
        AtlasViewport icon={mark.x-.42f*size,mark.y-.87f*size,size,size};
        GridBox box=bounds(icon,step,cols,rows);
        if (!space_free(m->occupied,cols,box)) continue;
        const char *name=qlcg_faction_display_name(f);
        float width=(float)ui_text_width_px(ui,UI_FACE_BODY,px,false,name);
        AtlasViewport label={mark.x-width*.5f-z,icon.y-line-3*z,width+2*z,line+2*z};
        GridBox text_box=bounds(label,step,cols,rows);
        bool show=label.x>=0 && label.y>=0 && label.x+label.w<=view.w &&
                  space_free(m->occupied,cols,text_box);
        occupy(m->occupied,cols,box);
        uint32_t ink=ui_rgb_hex(f->main_color,255),trim=ui_rgb_hex(f->trim_color,255);
        ui_sprite_icon4(ui,pin,view.x+icon.x,view.y+icon.y,size,trim,ink,trim);
        if (ar->zoom-ar->overview_zoom>=8.f) {
            float hut=size*.14f,hx=view.x+icon.x+size*.79f,hy=view.y+icon.y+size*.8f;
            ui_draw_rect(ui,hx-hut*.6f,hy,hut*1.2f,hut,trim);
            ui_draw_line(ui,hx-hut,hy,hx,hy-hut,z,ink);
            ui_draw_line(ui,hx,hy-hut,hx+hut,hy,z,ink);
        }
        if (show) {
            occupy(m->occupied,cols,text_box);
            float x=view.x+mark.x,y=view.y+label.y;
            ui_draw_text_px_center(ui,UI_FACE_BODY,px,false,x+z,y+z,name,ui_rgba(40,39,34,230));
            ui_draw_text_px_center(ui,UI_FACE_BODY,px,false,x,y,name,ui_rgba(255,248,230,255));
        }
    }
    ui->global_alpha=saved;
}

