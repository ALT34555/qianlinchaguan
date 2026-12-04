#include "build_internal.h"
#include "core/math_util.h"
#include "terrain3d/terrain_shader_common.h"
#include "systems/world/model/buildings/flag_model.h"
#include "systems/world/model/plant_material.h"
#include "systems/world/model/rocks/rock_material.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { THUMB_TILE=128,THUMB_COLUMNS=8,THUMB_SLOTS=64,THUMB_ATLAS=THUMB_TILE*THUMB_COLUMNS };
enum { THUMB_MATERIAL=CAT_TEMPLATE+1 };

#include "build_material_thumbnail.inc"

typedef struct { float p[3];unsigned char rgb[4]; } ThumbVertex;
typedef struct { ThumbVertex *vertices;int count,capacity;float lo[3],hi[3]; } ThumbMesh;
typedef struct { int kind,value,land,season,form,pack,turn;uint32_t variation;uint8_t texture_depth;bool texture_relief; } ThumbKey;
typedef struct { ThumbKey key;uint64_t used;bool drawn; } ThumbEntry;
static struct {
    GLuint fbo,tex,depth,program,material_program,vao,vbo;
    bool unavailable,material_tried;
    uint64_t clock;
    ThumbEntry tiles[THUMB_SLOTS];
} thumbs;

static void vertex(ThumbMesh *mesh,const float p[3],const float n[3],const unsigned char col[3]) {
    const float depth=.5f*p[0]-.8660254f*p[2];
    ThumbVertex *v=mesh->vertices+mesh->count++;
    v->p[0]=.8660254f*p[0]+.5f*p[2];
    v->p[1]=.9396926f*p[1]+.3420201f*depth;
    v->p[2]=.9396926f*depth-.3420201f*p[1];
    float shade=.68f+.32f*fmaxf(0,-.42f*n[0]+.83f*n[1]+.36f*n[2]);
    for (int i=0;i<3;i++) {
        mesh->lo[i]=fminf(mesh->lo[i],v->p[i]);
        mesh->hi[i]=fmaxf(mesh->hi[i],v->p[i]);
        v->rgb[i]=(unsigned char)fminf(255,col[i]*shade+.5f);
    }
    v->rgb[3]=255;
}

static bool reserve(ThumbMesh *mesh,int n) {
    if (n<=mesh->capacity-mesh->count) return true;
    int capacity=mesh->capacity?mesh->capacity*2:256;
    if (capacity<mesh->count+n) capacity=mesh->count+n;
    ThumbVertex *vertices=realloc(mesh->vertices,(size_t)capacity*sizeof(*vertices));
    if (!vertices) return false;
    mesh->vertices=vertices;mesh->capacity=capacity;
    return true;
}

static void thumbnail_triangle(ThumbMesh *mesh,const float points[3][3],const unsigned char *const colors[3]) {
    float first[3],second[3],normal[3];
    for(int axis=0;axis<3;axis++) {
        first[axis]=points[1][axis]-points[0][axis];
        second[axis]=points[2][axis]-points[0][axis];
    }
    qlcg_cross3(first,second,normal);
    const float length=qlcg_dot3(normal,normal);
    if(!(length>1e-20f)) return;
    const float inv=1.f/sqrtf(length);
    for(int axis=0;axis<3;axis++) normal[axis]*=inv;
    for(int j=0;j<3;j++) vertex(mesh,points[j],normal,colors[j]);
}

static void add_geometry(ThumbMesh *mesh,const LpGeometry *g,QlcgSettlementPart part) {
    if (!g || !g->index_count || !reserve(mesh,g->index_count)) return;
    float c=cosf(part.yaw),s=sinf(part.yaw);
    for (int i=0;i<g->index_count;i+=3) {
        float points[3][3];
        const unsigned char *colors[3];
        for(int j=0;j<3;j++) {
            const unsigned index=3*g->indices[i+j];
            const float *p=g->positions+index;
            points[j][0]=part.x+part.scale*(c*p[0]-s*p[2]);
            points[j][1]=part.y+part.scale*p[1];
            points[j][2]=part.z+part.scale*(s*p[0]+c*p[2]);
            colors[j]=g->colors+index;
        }
        thumbnail_triangle(mesh,points,colors);
    }
}

static void add_building(ThumbMesh *mesh,QlcgSettlementPart part) {
    const QlcgBuildingModel *model=qlcg_lot_model(part.model);
    if (model && qlcg_extra_load(part.model)) add_geometry(mesh,model->geometry,part);
}

static void add_flag(ThumbMesh *mesh) {
    FlagMesh flag={0};
    qlcg_flag_mesh_build(&flag);
    if (reserve(mesh,flag.icount)) for (int i=0;i<flag.icount;i+=3) {
        float points[3][3];
        unsigned char rgb[3][3];
        for(int j=0;j<3;j++) {
            const FlagMeshVert *v=flag.verts+flag.indices[i+j];
            points[j][0]=v->px;points[j][1]=v->py;points[j][2]=v->pz;
            const uint32_t tint=v->mat==1?build.faction->main_color:build.faction->trim_color;
            rgb[j][0]=v->mat?(unsigned char)(tint>>16):(unsigned char)(255*v->cr);
            rgb[j][1]=v->mat?(unsigned char)(tint>>8):(unsigned char)(255*v->cg);
            rgb[j][2]=v->mat?(unsigned char)tint:(unsigned char)(255*v->cb);
        }
        thumbnail_triangle(mesh,points,(const unsigned char *[]){rgb[0],rgb[1],rgb[2]});
    }
    qlcg_flag_mesh_free(&flag);
}

static void add_ground(ThumbMesh *mesh,ThumbKey key) {
    static const uint32_t paint[]={0x858a8d,0xa6805f,0xe5dbc3,0xdab77a,0xb6a79a,0x826249};
    int brush=key.kind==CAT_BRUSH?key.value:-1;
    LpBuilder builder;
    qlcg_lp_init(&builder);
    qlcg_lp_box(&builder,(double[]){0,-.18,0},(double[]){4,.32,4},qlcg_lp_rgb(118,89,67),NULL);
    double h[9][9];
    for (int z=0;z<9;z++) for (int x=0;x<9;x++) {
        double d=hypot(x-4,z-4),peak=fmax(0,1-d/4.5);
        double y=brush==LOT_RAISE?1.45*peak:brush==LOT_LOWER?-.30*peak:brush==LOT_SMOOTH?.68*peak:
            brush==LOT_FLAT?.24*fmin(1,3*peak):brush==LOT_RECT?.30*(x>=2 && x<=6 && z>=2 && z<=6):0;
        h[z][x]=y;
    }
    for (int z=0;z<8;z++) for (int x=0;x<8;x++) {
        double l=x*.5-2,t=z*.5-2;
        bool center=x>=2 && x<=5 && z>=2 && z<=5;
        uint32_t rgb=0x9ca56b;
        if (key.kind==CAT_FARM) rgb=(z%2)?0x8c7252:0x9f8260;
        if (center && brush>=LOT_PAINT && brush<LOT_PAINT+(int)(sizeof(paint)/sizeof(*paint))) rgb=paint[brush-LOT_PAINT];
        else if (center && brush==LOT_POND) rgb=0x82aab1;
        else if (!center && brush==LOT_FILL) rgb=0x9cbcc4;
        else if (center && brush==LOT_PATH) rgb=0xb8a082;
        else if (center && brush==LOT_GRASS) rgb=0x76955e;
        LpRgb color=qlcg_lp_rgb((rgb>>16)&255,(rgb>>8)&255,rgb&255);
        qlcg_lp_quad(&builder,(double[]){l,h[z][x],t},(double[]){l,h[z+1][x],t+.5},
            (double[]){l+.5,h[z+1][x+1],t+.5},(double[]){l+.5,h[z][x+1],t},color,0);
    }
    LpGeometry ground={0};
    qlcg_lp_build(&builder,&ground);
    qlcg_lp_free(&builder);
    add_geometry(mesh,&ground,(QlcgSettlementPart){.scale=1});
    qlcg_lp_geometry_free(&ground);
}

static void assemble(ThumbMesh *mesh,ThumbKey key) {
    QlcgSettlementPart part={.model=key.value,.scale=1,.parent=-1};
    switch (key.kind) {
    case CAT_MODEL: add_building(mesh,part);break;
    case CAT_PLANT: add_geometry(mesh,qlcg_plant_geometry(key.value,key.form,key.season),part);break;
    case CAT_ROCK: {
        const RockGeometry *r=qlcg_rock_geometry(key.value,ROCK_FORM_OUTCROP,key.season,1);
        if (r) {
            LpGeometry g={.positions=r->positions,.normals=r->normals,.colors=r->colors,.indices=r->indices,.index_count=r->index_count};
            add_geometry(mesh,&g,part);
        }
        break;
    }
    case CAT_FARM: {
        const QlcgCropType *crop=key.value>=0?qlcg_crop_type_at(key.value):NULL;
        int species=crop?qlcg_plant_species_index(crop->plant_id):-1-key.value;
        const LpGeometry *plant=species>=0?qlcg_plant_geometry(species,key.form,key.season):NULL;
        add_ground(mesh,key);
        if (plant) for (int z=-1;z<=1;z++) for (int x=-1;x<=1;x++) {
            part.x=x*1.15f;part.z=z*1.15f;
            part.scale=(float)fmin(.8,fmin(1.35/fmax(.01,plant->height),.48/fmax(.01,plant->radius)));
            add_geometry(mesh,plant,part);
        }
        break;
    }
    case CAT_FLAG:
        if (build.faction) add_flag(mesh);
        break;
    case CAT_LOT:
        if (key.value>=0) {add_ground(mesh,key);break;}
        /* 预设与合院复用真实部件 */
    case CAT_TEMPLATE: {
        QlcgLot lot={0};
        bool ok=key.kind==CAT_TEMPLATE?build_make_template(&lot,key.pack,key.variation,0,key.value):
            qlcg_lot_preset(&lot,key.pack,key.variation,key.turn);
        if(ok) for (int i=0;i<lot.count;i++) add_building(mesh,lot.parts[i]);
        free(lot.parts);
        break;
    }
    case CAT_BRUSH: add_ground(mesh,key);break;
    }
}

void build_thumbnail_release(UiContext *ui) {
    if (thumbs.tex && ui->cur_sprite_tex==thumbs.tex) {
        ui_flush(ui);
        ui->cur_sprite_tex=0;
    }
    qlcg_gl_delete_program(thumbs.program);
    qlcg_gl_delete_program(thumbs.material_program);
    qlcg_gl_delete_vertex_arrays(1,&thumbs.vao);
    qlcg_gl_delete_buffers(1,&thumbs.vbo);
    qlcg_gl_delete_framebuffers(1,&thumbs.fbo);
    qlcg_gl_delete_renderbuffers(1,&thumbs.depth);
    qlcg_gl_delete_textures(1,&thumbs.tex);
    memset(&thumbs,0,sizeof(thumbs));
}

static bool make_atlas(void) {
    static const char *vs="layout(location=0) in vec3 p;layout(location=1) in vec4 c;"
        "out vec4 color;void main(){ gl_Position=vec4(p,1.); color=c; }";
    static const char *fs="in vec4 color;out vec4 pixel;void main(){ pixel=color; }";
    thumbs.program=qlcg_gl_compile_program(vs,fs);
    if (!thumbs.program) return false;
    glGenFramebuffers(1,&thumbs.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER,thumbs.fbo);
    glGenTextures(1,&thumbs.tex);
    glBindTexture(GL_TEXTURE_2D,thumbs.tex);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,THUMB_ATLAS,THUMB_ATLAS,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,thumbs.tex,0);
    glGenRenderbuffers(1,&thumbs.depth);
    glBindRenderbuffer(GL_RENDERBUFFER,thumbs.depth);
    glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT16,THUMB_ATLAS,THUMB_ATLAS);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,thumbs.depth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) return false;
    glGenVertexArrays(1,&thumbs.vao);glBindVertexArray(thumbs.vao);
    glGenBuffers(1,&thumbs.vbo);glBindBuffer(GL_ARRAY_BUFFER,thumbs.vbo);
    glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(ThumbVertex),0);
    glEnableVertexAttribArray(1);glVertexAttribPointer(1,4,GL_UNSIGNED_BYTE,GL_TRUE,sizeof(ThumbVertex),(void *)offsetof(ThumbVertex,rgb));
    return true;
}

static bool draw_material_tile(ThumbKey key) {
    if(!thumbs.material_tried) {
        thumbs.material_tried=true;
        thumbs.material_program=qlcg_gl_compile_program(material_thumb_vs,material_thumb_fs);
    }
    GLuint program=thumbs.material_program;
    if(!program) return false;
    QlcgMaterialControls controls=qlcg_surface_controls(qlcg_surface_custom(0,key.variation),key.value,key.texture_depth);
    const uint8_t *v=controls.value;
    float unit=1.f/QLCG_MATERIAL_CONTROL_MAX;
    unsigned rgb=(unsigned)key.land;
    glUseProgram(program);
    glUniform1i(qlcg_gl_uniform(program,"uMaterial"),key.value);
    glUniform1i(qlcg_gl_uniform(program,"uTexture"),qlcg_material_texture(controls,key.value));
    glUniform3f(qlcg_gl_uniform(program,"uBase"),(rgb>>16)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f);
    glUniform1f(qlcg_gl_uniform(program,"uOpacity"),1-v[QLCG_MCTL_TRANSPARENCY]*unit);
    glUniform1f(qlcg_gl_uniform(program,"uTextureDepth"),controls.texture_depth*unit);
    glUniform1i(qlcg_gl_uniform(program,"uTextureRelief"),key.texture_relief);
    glUniform4f(qlcg_gl_uniform(program,"uResponse"),v[QLCG_MCTL_TEXTURE_STRENGTH]*unit,v[QLCG_MCTL_REFLECTIVITY]*unit,
        v[QLCG_MCTL_SMOOTHNESS]*unit,v[QLCG_MCTL_EMISSION]*unit);
    glDrawArrays(GL_TRIANGLES,0,3);
    return true;
}

static bool render_tile(UiContext *ui,int index,ThumbKey key,ThumbMesh *mesh) {
    if(mesh) {
        float span=fmaxf(mesh->hi[0]-mesh->lo[0],mesh->hi[1]-mesh->lo[1]);
        if(span<=0 || !mesh->count) return false;
        float scale[]={1.86f/span,1.86f/span,1.80f/fmaxf(.001f,mesh->hi[2]-mesh->lo[2])};
        for(int i=0;i<mesh->count;i++) for(int axis=0;axis<3;axis++)
            mesh->vertices[i].p[axis]=(mesh->vertices[i].p[axis]-.5f*(mesh->lo[axis]+mesh->hi[axis]))*scale[axis];
    }

    ui_flush(ui);
    GLint draw_fbo,read_fbo,box[4],viewport[4],depth_func;
    GLfloat color[4];GLboolean depth_write;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw_fbo);glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read_fbo);
    glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(GL_SCISSOR_BOX,box);
    glGetIntegerv(GL_DEPTH_FUNC,&depth_func);glGetBooleanv(GL_DEPTH_WRITEMASK,&depth_write);
    glGetFloatv(GL_COLOR_CLEAR_VALUE,color);
    bool scissor=glIsEnabled(GL_SCISSOR_TEST),depth=glIsEnabled(GL_DEPTH_TEST);
    bool blend=glIsEnabled(GL_BLEND),cull=glIsEnabled(GL_CULL_FACE);
    bool ready=thumbs.fbo || make_atlas();
    bool drawn=false;
    if (ready) {
        int x=(index%THUMB_COLUMNS)*THUMB_TILE,y=(index/THUMB_COLUMNS)*THUMB_TILE;
        glBindFramebuffer(GL_FRAMEBUFFER,thumbs.fbo);
        glViewport(x,y,THUMB_TILE,THUMB_TILE);glScissor(x,y,THUMB_TILE,THUMB_TILE);
        glEnable(GL_SCISSOR_TEST);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDepthFunc(GL_LESS);
        glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
        glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glBindVertexArray(thumbs.vao);
        if(mesh) {
            glUseProgram(thumbs.program);glBindBuffer(GL_ARRAY_BUFFER,thumbs.vbo);
            glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)((size_t)mesh->count*sizeof(ThumbVertex)),mesh->vertices,GL_STREAM_DRAW);
            glDrawArrays(GL_TRIANGLES,0,mesh->count);
            drawn=true;
        } else drawn=draw_material_tile(key);
        if (!scissor) glDisable(GL_SCISSOR_TEST);
        if (!depth) glDisable(GL_DEPTH_TEST);
        if (blend) glEnable(GL_BLEND);
        if (cull) glEnable(GL_CULL_FACE);
        glDepthMask(depth_write);glDepthFunc(depth_func);
        glClearColor(color[0],color[1],color[2],color[3]);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);glScissor(box[0],box[1],box[2],box[3]);
    } else {
        build_thumbnail_release(ui);
        thumbs.unavailable=true;
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,draw_fbo);glBindFramebuffer(GL_READ_FRAMEBUFFER,read_fbo);
    return drawn;
}

static bool thumbnail(UiContext *ui,UiRect box,ThumbKey key) {
    if(thumbs.unavailable || box.w<2 || box.h<2) return false;
    int index=0;
    bool cached=false;
    for (int i=0;i<THUMB_SLOTS;i++) {
        ThumbEntry *entry=thumbs.tiles+i;
        ThumbKey candidate=entry->key;
        if (entry->used && candidate.kind==key.kind && candidate.value==key.value && candidate.land==key.land &&
            candidate.season==key.season && candidate.form==key.form && candidate.pack==key.pack &&
            candidate.variation==key.variation && candidate.turn==key.turn && candidate.texture_depth==key.texture_depth &&
            candidate.texture_relief==key.texture_relief) {
            index=i;cached=true;break;
        }
        if (entry->used<thumbs.tiles[index].used) index=i;
    }
    ThumbEntry *entry=thumbs.tiles+index;
    if (!cached) {
        ThumbMesh mesh={.lo={FLT_MAX,FLT_MAX,FLT_MAX},.hi={-FLT_MAX,-FLT_MAX,-FLT_MAX}};
        if(key.kind!=THUMB_MATERIAL) assemble(&mesh,key);
        bool drawn=render_tile(ui,index,key,key.kind==THUMB_MATERIAL?NULL:&mesh);
        free(mesh.vertices);
        *entry=(ThumbEntry){.key=key,.drawn=drawn};
    }
    entry->used=++thumbs.clock;
    if (!entry->drawn) return false;
    float u=((index%THUMB_COLUMNS)*THUMB_TILE+.5f)/THUMB_ATLAS;
    float v=((index/THUMB_COLUMNS)*THUMB_TILE+.5f)/THUMB_ATLAS;
    float sample=(THUMB_TILE-1.f)/THUMB_ATLAS;
    ui_use_sprite_tex(ui,thumbs.tex);
    ui_draw_sprite_rect(ui,box.x,box.y,box.w,box.h,u,v+sample,u+sample,v,UINT32_MAX);
    return true;
}

void build_thumbnail(UiContext *ui,UiRect box,int kind,int value,int land,const QlcgParcel *parcel) {
    ThumbKey key={.kind=kind,.value=value,.land=land};
    if (kind==CAT_TEMPLATE || (kind==CAT_LOT && value<0)) {
        key.pack=kind==CAT_TEMPLATE?build.pack:-1-value;
        key.variation=parcel?parcel->seed:build.seed;
        key.turn=parcel?parcel->turn:0;
    } else if (kind==CAT_PLANT || kind==CAT_FARM || kind==CAT_ROCK) {
        key.season=build.season>=0?build.season:g_app.terrain.plant_season;
        key.form=qlcg_plant_model_form(g_app.settings.vegetation_form,0);
    }
    thumbnail(ui,box,key);
}

bool build_material_thumbnail(UiContext *ui,UiRect box,QlcgSavedMaterial preset,uint32_t rgb) {
    return thumbnail(ui,box,(ThumbKey){.kind=THUMB_MATERIAL,.value=preset.material,.land=(int)rgb,.variation=preset.controls,
        .texture_depth=preset.texture_depth,.texture_relief=g_app.settings.enhanced_lighting && !g_app.settings.scroll_style});
}
