/* 画卷与增强光影 */
#include "terrain_visual.h"
#include "systems/world/world_lot.h"
#include "terrain_shaders.h"
#include "paint_shaders.h"
#include "paint_clouds.h"
#include "terrain_surface_draw.h"
#include "terrain_settlement.h"
#include "terrain_prop_batches.h"
#include "terrain_visibility.h"
#include "terrain_metrics.h"
#include "core/math_util.h"
#include "systems/world/model/plant_material.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PAINT_STROKES 16000
#define SHADOW_SIZE 2048
#define TERRAIN_SHADOW_SIZE 1024
#define TERRAIN_SHADOW_UNIT 14
#define SHADOW_NEAR_HALF 14.0f
#define PLANT_SHADOW_SIZE 1024

enum {
    PU_PAINTPALETTE, PU_PAINTPAPER, PU_PAINTSKY, PU_PAINTSNOW, PU_PAINTSNOWFAR, PU_PAINTFOG,
    PU_VP, PU_EYE, PU_VIEWPORT, PU_FOGRANGE, PU_PALETTE, PU_PIGMENT, PU_INK, PU_BASEY,
    PU_SNOWAMT, PU_WET, PU_HAZE, PU_DUST, PU_SKYTINT, PU_DAYLIGHT, PU_DETAIL,
    PU_TIME, PU_UNDERWATER, PU_WATERFOG,
    PU_BOUNDARY, PU_BOUNDARYORIGIN, PU_BOUNDARYSIZE, PU_BOUNDARYGUARD, PU_COUNT
};
typedef struct { GLuint program;GLint location[PU_COUNT]; } PaintBindings;
static const char *paint_uniform_names[PU_COUNT]={
    "uPaintPalette","uPaintPaper","uPaintSky","uPaintSnow","uPaintSnowFar","uPaintFog",
    "uVP","uEye","uViewport","uFogRange","uPalette","uPigment","uInk","uBaseY",
    "uSnowAmt","uWet","uHaze","uDust","uSkyTint","uDaylight","uDetail",
    "uTime","uUnderwater","uWaterFog",
    "uBoundary","uBoundaryOrigin","uBoundarySize","uBoundaryGuard"
};
enum {
    PE_TEX, PE_DEPTH, PE_TERRAIN, PE_PROJECTION, PE_PALETTE, PE_TEXEL, PE_CLIPRANGE,
    PE_EDGERANGE, PE_STRENGTH, PE_WASH, PE_LINEWIDTH, PE_INK, PE_INKDEEP, PE_COUNT
};
static const char *paint_edge_names[PE_COUNT]={
    "uTex","uDepth","uTerrain","uProjection","uPalette","uTexel","uClipRange",
    "uEdgeRange","uStrength","uWash","uLineWidth","uInk","uInkDeep"
};
static void paint_bindings_init(PaintBindings *b,GLuint program) {
    b->program=program;
    for(int i=0;i<PU_COUNT;i++)b->location[i]=qlcg_gl_uniform(program,paint_uniform_names[i]);
}
static void paint_float(const PaintBindings *b,int name,float value) {
    GLint location=b->location[name];if(location>=0)glUniform1f(location,value);
}
static void paint_int(const PaintBindings *b,int name,int value) {
    GLint location=b->location[name];if(location>=0)glUniform1i(location,value);
}
static void paint_vec2(const PaintBindings *b,int name,float x,float y) {
    GLint location=b->location[name];if(location>=0)glUniform2f(location,x,y);
}
static void paint_vec3(const PaintBindings *b,int name,const float *value) {
    GLint location=b->location[name];if(location>=0)glUniform3fv(location,1,value);
}
static void paint_matrix(const PaintBindings *b,int name,const float *value) {
    GLint location=b->location[name];if(location>=0)glUniformMatrix4fv(location,1,GL_FALSE,value);
}

typedef struct { float a[3], b[3], style[3]; } PaintStroke;
typedef struct {
    GLuint programs[QL_VIS_COUNT], sky, edge, stroke, vao, stroke_vao, stroke_vbo;
    GLuint fbo, color, depth, terrain, ms_fbo, ms_color, ms_depth, ms_terrain;
    GLint output, viewport[4], depth_func;
    int width, height, samples, requested_samples, stroke_count;
    PaintStroke *strokes;
    PaintBindings bindings[QL_VIS_COUNT+2];
    GLint edge_loc[PE_COUNT];
    GLuint boundary;
    unsigned char boundary_data[QLCG_STREAM_CAP];
    float boundary_origin[2];
    uint64_t revision,mesh;
    double anchor_x, anchor_z;
    int center_x, center_z;
    bool ready, failed, drawing;
} PaintVisual;

typedef struct {
    GLuint fbo, texture;
    float vp[16], sun[3], right[3];
    double target[3], center[3];
    bool valid;
} ShadowCascade;

typedef struct {
    GLuint fbo, texture, program, vao, instances;
    float area[3];
    uint64_t revision;
    bool failed;
} PlantShadowMask;

typedef struct {
    ShadowCascade distant, nearby, terrain_macro;
    PlantShadowMask contacts;
    GLuint terrain, plant, building, sprites;
    uint64_t revision, props, mesh, macro_revision, macro_mesh;
    uint32_t settlements;
    double anchor_x, anchor_z, macro_anchor_x, macro_anchor_z;
    float center[2];
    float time, macro_half;
    int distance, vegetation, detail, form;
    bool wind, failed;
} LightVisual;

typedef struct {
    GLuint texture;
    const MacroWorld *world,*owner;
    const TerritoryFaction *faction;
    uint32_t revision,claims,owner_revision,owner_claims;
    int cx,cz,side;
    uint8_t *pixels;
} BuildZoneTexture;

struct TerrainVisual {
    BuildZoneTexture build_zones;
    PaintVisual paint;
    LightVisual light;
    TerrainVisualFrame frame;
    PaintClouds *clouds;
};

static char *compatible_source(const char *source) {
    size_t n=strlen(source)+1;
    char *copy=malloc(n);
    if(!copy) return NULL;
    memcpy(copy,source,n);
    if(qlcg_gl_caps.es) {
        char *p;
        while((p=strstr(copy,"noperspective "))!=NULL) memmove(p,p+14,strlen(p+14)+1);
    }
    return copy;
}

static GLuint paint_program(const char *vs,const char *body,bool clouds) {
    const char *cloud="";
    (void)clouds;
    const char *source=body;
    if(!strncmp(source,"#version",8)) { source=strchr(source,'\n');if(!source)return 0;source++; }
    const char *prefix="layout(location=1) out vec4 qlTerrain;\n#define main paint_material_main\n";
    const char *suffix=body==GB_SURFACE_FS_BODY?
        "\n#undef main\nvoid main(){paint_material_main();"
        "qlTerrain=vec4(paintBoundaryTag,0.0,uCliffMaterial==2?0.0:qlcgEditAlpha(vPos.xz),1.0);}\n":
        body==GB_WATER_FS_BODY?
        "\n#undef main\nvoid main(){paint_material_main();"
        "qlTerrain=vec4(0.0,0.0,uCaveWater!=0?0.0:qlcgEditAlpha(vPos.xz),1.0);}\n":
        body==GB_ICE_FS_BODY?
        "\n#undef main\nvoid main(){paint_material_main();"
        "qlTerrain=vec4(0.0,0.0,uBottom==0?qlcgEditAlpha(vPos.xz):0.0,1.0);}\n":
        body==GB_PLANT_FS_BODY?
        "\n#undef main\nvoid main(){paint_material_main();qlTerrain=vec4(0.0,uIsRock==0?1.0:0.0,0.0,1.0);}\n":
        body==PAINT_PROP_FS_BODY?
        "\n#undef main\nvoid main(){paint_material_main();qlTerrain=vec4(0.0,0.0,0.0,uSurfaceBlend?0.0:1.0);}\n":
        "\n#undef main\nvoid main(){paint_material_main();qlTerrain=vec4(0.0,0.0,0.0,1.0);}\n";
    size_t n=strlen(GB_LIB_A)+strlen(GB_LIB_B)+strlen(cloud)+strlen(prefix)+strlen(source)+strlen(suffix)+1;
    char *fs=malloc(n),*vertex=compatible_source(vs);
    if(!fs||!vertex) { free(fs);free(vertex);return 0; }
    snprintf(fs,n,"%s%s%s%s%s%s",GB_LIB_A,GB_LIB_B,cloud,prefix,source,suffix);
    char *fragment=compatible_source(fs);
    GLuint program=fragment?qlcg_gl_compile_program(vertex,fragment):0;
    free(fs);free(vertex);free(fragment);
    qlcg_visual_program_init(program);
    return program;
}

static void paint_targets_free(PaintVisual *p) {
    GLuint textures[]={p->color,p->depth,p->terrain};
    GLuint fbos[]={p->fbo,p->ms_fbo};
    GLuint buffers[]={p->ms_color,p->ms_depth,p->ms_terrain};
    qlcg_gl_delete_textures(3,textures);
    qlcg_gl_delete_framebuffers(2,fbos);
    qlcg_gl_delete_renderbuffers(3,buffers);
    p->fbo=p->color=p->depth=p->ms_fbo=p->ms_color=p->ms_depth=0;
    p->terrain=p->ms_terrain=0;
    p->width=p->height=p->samples=0;
}

static bool paint_init(PaintVisual *p) {
    if(p->ready||p->failed) return p->ready;
    p->failed=true;
    p->programs[QL_VIS_TERRAIN]=paint_program(PAINT_TERR_VS,GB_SURFACE_FS_BODY,false);
    p->programs[QL_VIS_PLANT]=paint_program(PAINT_PLANT_VS,GB_PLANT_FS_BODY,false);
    p->programs[QL_VIS_WATER]=paint_program(WATER_VS_SRC,GB_WATER_FS_BODY,false);
    p->programs[QL_VIS_ICE]=paint_program(ICE_VS_SRC,GB_ICE_FS_BODY,false);
    p->programs[QL_VIS_PROP]=paint_program(PROP_VS_SRC,PAINT_PROP_FS_BODY,false);
    p->programs[QL_VIS_FLAG]=paint_program(FLAG_VS_SRC,PAINT_PROP_FS_BODY,false);
    p->programs[QL_VIS_FAR]=paint_program(PAINT_FAR_VS,PAINT_FAR_FS_BODY,false);
    p->programs[QL_VIS_ICE_FLOW]=paint_program(ICEP_VS_SRC,PAINT_ICE_FLOW_FS_BODY,false);
    p->programs[QL_VIS_CRACK]=paint_program(CRACK_VS_SRC,PAINT_CRACK_FS_BODY,false);
    p->programs[QL_VIS_SPRING]=paint_program(SPRING_VS_SRC,SPRING_FS_SRC,false);
    p->programs[QL_VIS_WEATHER]=paint_program(WEATHER_VS_SRC,WEATHER_FS_SRC,false);
    p->sky=paint_program(GB_PAPER_VS,GB_PAPER_FS_BODY,true);
    p->stroke=paint_program(GB_STROKE_VS,GB_STROKE_FS_BODY,false);
    p->edge=qlcg_gl_compile_program(PAINT_FULL_VS,PAINT_EDGE_FS);
    for(int i=0;i<QL_VIS_COUNT;i++) if(!p->programs[i]) return false;
    if(!p->sky||!p->stroke||!p->edge) return false;
    p->strokes=calloc(PAINT_STROKES,sizeof(PaintStroke));
    if(!p->strokes) return false;
    glGenVertexArrays(1,&p->vao);
    glGenVertexArrays(1,&p->stroke_vao);
    glGenBuffers(1,&p->stroke_vbo);
    glBindVertexArray(p->stroke_vao);
    glBindBuffer(GL_ARRAY_BUFFER,p->stroke_vbo);
    glBufferData(GL_ARRAY_BUFFER,PAINT_STROKES*sizeof(PaintStroke),NULL,GL_DYNAMIC_DRAW);
    for(int i=0;i<3;i++) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,3,GL_FLOAT,GL_FALSE,sizeof(PaintStroke),(void *)(size_t)(i*12));
        glVertexAttribDivisor(i,1);
    }
    glBindVertexArray(0);
    for(int i=0;i<QL_VIS_COUNT;i++)paint_bindings_init(p->bindings+i,p->programs[i]);
    paint_bindings_init(p->bindings+QL_VIS_COUNT,p->sky);
    paint_bindings_init(p->bindings+QL_VIS_COUNT+1,p->stroke);
    for(int i=0;i<PE_COUNT;i++)p->edge_loc[i]=qlcg_gl_uniform(p->edge,paint_edge_names[i]);
    p->revision=UINT64_MAX;
    p->ready=true;p->failed=false;
    return true;
}

static GLuint paint_texture(int w,int h,GLint format,GLenum layout,GLenum type) {
    GLuint texture=0;glGenTextures(1,&texture);glBindTexture(GL_TEXTURE_2D,texture);
    glTexImage2D(GL_TEXTURE_2D,0,format,w,h,0,layout,type,NULL);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    return texture;
}

static bool paint_target(PaintVisual *p,int w,int h,int samples) {
    if(p->fbo&&p->width==w&&p->height==h&&p->samples==samples) return true;
    paint_targets_free(p);
    if(w<1||h<1||w>qlcg_gl_caps.max_texture||h>qlcg_gl_caps.max_texture) return false;
    glActiveTexture(GL_TEXTURE0);
    p->color=paint_texture(w,h,GL_RGBA8,GL_RGBA,GL_UNSIGNED_BYTE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    p->depth=paint_texture(w,h,GL_DEPTH_COMPONENT24,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT);
    p->terrain=paint_texture(w,h,GL_RGBA8,GL_RGBA,GL_UNSIGNED_BYTE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glGenFramebuffers(1,&p->fbo);glBindFramebuffer(GL_FRAMEBUFFER,p->fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,p->color,0);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,p->depth,0);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_TEXTURE_2D,p->terrain,0);
    const GLenum attachments[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};
    glDrawBuffers(2,attachments);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) { paint_targets_free(p);return false; }
    if(samples>0) {
        glGenFramebuffers(1,&p->ms_fbo);glBindFramebuffer(GL_FRAMEBUFFER,p->ms_fbo);
        glGenRenderbuffers(1,&p->ms_color);glBindRenderbuffer(GL_RENDERBUFFER,p->ms_color);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER,samples,GL_RGBA8,w,h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,p->ms_color);
        glGenRenderbuffers(1,&p->ms_depth);glBindRenderbuffer(GL_RENDERBUFFER,p->ms_depth);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER,samples,GL_DEPTH_COMPONENT24,w,h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,p->ms_depth);
        glGenRenderbuffers(1,&p->ms_terrain);glBindRenderbuffer(GL_RENDERBUFFER,p->ms_terrain);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER,samples,GL_RGBA8,w,h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_RENDERBUFFER,p->ms_terrain);
        glDrawBuffers(2,attachments);
        if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) { paint_targets_free(p);return false; }
    }
    p->width=w;p->height=h;p->samples=samples;
    return true;
}

static bool paint_prepare(PaintVisual *p,int width,int height,int samples) {
    if(p->fbo&&p->width==width&&p->height==height&&p->requested_samples==samples)return true;
    bool ready=paint_target(p,width,height,samples);
    if(!ready&&samples)ready=paint_target(p,width,height,0);
    if(ready)p->requested_samples=samples;return ready;
}
static double shadow_dot(const float axis[3],const double point[3]) {
    return axis[0]*point[0]+axis[1]*point[1]+axis[2]*point[2];
}

static float shadow_depth_span(float half_extent) {
    return fmaxf(800.0f,4.0f*half_extent);
}

static bool update_shadow_projection(ShadowCascade *c,const double target[3],const double anchor[3],
    const float sun[3],bool rebased,float half_extent,float move_xz,float move_y,float sun_step,int size) {
    float sun_delta=fabsf(sun[0]-c->sun[0])+fabsf(sun[1]-c->sun[1])+fabsf(sun[2]-c->sun[2]);
    bool rotate=!c->valid||sun_delta>=sun_step;
    double dx=target[0]-c->target[0],dz=target[2]-c->target[2];
    bool move=!c->valid||dx*dx+dz*dz>=move_xz*move_xz||fabs(target[1]-c->target[1])>=move_y;
    if(!rotate&&!move&&!rebased) return false;

    if(rotate) memcpy(c->sun,sun,sizeof(c->sun));
    float f[3]={-c->sun[0],-c->sun[1],-c->sun[2]};
    qlcg_unit3(f);
    float *r=c->right,u[3];
    if(rotate) {
        /* 延续光源右轴，避免正午翻转 */
        float along=qlcg_dot3(r,f);
        for(int i=0;i<3;i++) r[i]-=along*f[i];
        if(!c->valid||qlcg_dot3(r,r)<.25f) {
            float up[3]={0,1,0};
            if(fabsf(f[1])>.97f) { up[1]=0;up[2]=1; }
            qlcg_cross3(f,up,r);
        }
        qlcg_unit3(r);
    }
    qlcg_cross3(r,f,u);

    if(!c->valid) memcpy(c->center,target,sizeof(c->center));
    else if(move) {
        /* 在上一张贴图的网格上平移 */
        double texel=2.0*half_extent/(double)size;
        double rel[3]={target[0]-c->center[0],target[1]-c->center[1],target[2]-c->center[2]};
        double x=floor(shadow_dot(r,rel)/texel+.5)*texel;
        double y=floor(shadow_dot(u,rel)/texel+.5)*texel;
        double z=floor(shadow_dot(f,rel)+.5);
        for(int i=0;i<3;i++) c->center[i]+=r[i]*x+u[i]*y+f[i]*z;
    }
    if(move) memcpy(c->target,target,sizeof(c->target));

    double local[3]={c->center[0]-anchor[0],c->center[1]-anchor[1],c->center[2]-anchor[2]};
    float view[16]={0},proj[16]={0};
    for(int i=0;i<3;i++) { view[i*4]=r[i];view[i*4+1]=u[i];view[i*4+2]=-f[i]; }
    view[12]=(float)-shadow_dot(r,local);
    view[13]=(float)-shadow_dot(u,local);
    float depth=shadow_depth_span(half_extent);
    view[14]=(float)(shadow_dot(f,local)-.4f*depth);view[15]=1;
    proj[0]=proj[5]=1.0f/half_extent;
    proj[10]=-2.0f/(depth-1.0f);proj[14]=-(depth+1.0f)/(depth-1.0f);proj[15]=1;
    qlcg_mat4_mul(proj,view,c->vp);
    c->valid=true;
    return true;
}

static bool init_shadow_target(GLuint *fbo,GLuint *texture,int size) {
    *texture=paint_texture(size,size,GL_DEPTH_COMPONENT24,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
    glGenFramebuffers(1,fbo);glBindFramebuffer(GL_FRAMEBUFFER,*fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,*texture,0);
    GLenum none=GL_NONE;glDrawBuffers(1,&none);glReadBuffer(GL_NONE);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) {
        qlcg_gl_delete_framebuffers(1,fbo);*fbo=0;
        qlcg_gl_delete_textures(1,texture);*texture=0;
        return false;
    }
    return true;
}

static bool light_init(LightVisual *l) {
    if(l->distant.fbo||l->failed) return l->distant.fbo!=0;
    l->failed=true;
    const char *fs="void main(){}\n";
    l->terrain=qlcg_gl_compile_program(TERR_VS_SRC,fs);
    l->plant=qlcg_gl_compile_program(PLANT_VS_SRC,fs);
    l->building=qlcg_gl_compile_program(PROP_VS_SRC,fs);
    l->sprites=qlcg_gl_compile_program(FAR_VS_SRC,
        "in vec2 vUV;uniform sampler2D uAtlas;\n"
        "void main(){if(texture(uAtlas,vUV).a<0.45)discard;}\n");
    if(!l->terrain||!l->plant||!l->building) return false;
    if(!init_shadow_target(&l->distant.fbo,&l->distant.texture,SHADOW_SIZE)) return false;
    if(!init_shadow_target(&l->nearby.fbo,&l->nearby.texture,SHADOW_SIZE) ||
       !init_shadow_target(&l->terrain_macro.fbo,&l->terrain_macro.texture,TERRAIN_SHADOW_SIZE)) {
        qlcg_gl_delete_framebuffers(1,&l->distant.fbo);l->distant.fbo=0;
        qlcg_gl_delete_textures(1,&l->distant.texture);l->distant.texture=0;
        qlcg_gl_delete_framebuffers(1,&l->nearby.fbo);l->nearby.fbo=0;
        qlcg_gl_delete_textures(1,&l->nearby.texture);l->nearby.texture=0;
        qlcg_gl_delete_framebuffers(1,&l->terrain_macro.fbo);l->terrain_macro.fbo=0;
        qlcg_gl_delete_textures(1,&l->terrain_macro.texture);l->terrain_macro.texture=0;
        return false;
    }
    l->failed=false;
    return true;
}

static bool plant_shadow_mask_init(PlantShadowMask *mask) {
    if(mask->failed||mask->fbo) return mask->fbo!=0;
    mask->failed=true;
    mask->program=qlcg_gl_compile_program(
        "layout(location=0) in vec3 aDisk;uniform vec3 uArea;uniform float uTexel;\n"
        "out vec2 vUV;out float vStrength;\n"
        "void main(){\n"
        "    vUV=vec2((gl_VertexID&1)==0?-1.0:1.0,gl_VertexID<2?-1.0:1.0);\n"
        "    float r=max(aDisk.z,uTexel);vStrength=aDisk.z/r;\n"
        "    gl_Position=vec4((aDisk.xy+vUV*r-uArea.xy)*(2.0*uArea.z),0.0,1.0);\n"
        "}\n",
        "in vec2 vUV;in float vStrength;out vec4 FragColor;\n"
        "void main(){float a=(1.0-smoothstep(0.04,1.0,dot(vUV,vUV)))*vStrength;\n"
        "    FragColor=vec4(a,0.0,0.0,a);}\n");
    if(!mask->program)return false;
    glActiveTexture(GL_TEXTURE0);
    mask->texture=paint_texture(PLANT_SHADOW_SIZE,PLANT_SHADOW_SIZE,GL_R8,GL_RED,GL_UNSIGNED_BYTE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glGenFramebuffers(1,&mask->fbo);
    glBindFramebuffer(GL_FRAMEBUFFER,mask->fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,mask->texture,0);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) {
        qlcg_gl_delete_framebuffers(1,&mask->fbo);mask->fbo=0;
        qlcg_gl_delete_textures(1,&mask->texture);mask->texture=0;
        return false;
    }
    glGenVertexArrays(1,&mask->vao);
    glGenBuffers(1,&mask->instances);
    glBindVertexArray(mask->vao);
    glBindBuffer(GL_ARRAY_BUFFER,mask->instances);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(PlantContact),0);
    glVertexAttribDivisor(0,1);
    mask->failed=false;
    return true;
}

static void plant_shadow_mask_render(TerrainRenderer *tr,const RegionStream *stream,const TerrainVisualFrame *f) {
    PlantShadowMask *mask=&tr->visual->light.contacts;
    const struct TerrainPropCache *cache=tr->prop_cache;
    if(!cache||cache->contact_count==0||tr->props_contact_cutoff<0||f->sky.sun_dir[1]<=.01f) return;
    int pixels=PLANT_SHADOW_SIZE/(2*(tr->props_distance+2));
    float texel=(float)CHUNK_SIZE/(float)pixels;
    float area[3]={
        (float)((stream->center_cx+.5)*CHUNK_SIZE-tr->anchor_x),
        (float)((stream->center_cz+.5)*CHUNK_SIZE-tr->anchor_z),
        1.0f/(texel*PLANT_SHADOW_SIZE)
    };
    bool upload=mask->revision!=tr->props_contact_revision;
    if(mask->fbo&&!upload&&!memcmp(area,mask->area,sizeof(area)))return;
    if(!plant_shadow_mask_init(mask)) { glBindFramebuffer(GL_FRAMEBUFFER,f->output);return; }
    GLboolean depth=glIsEnabled(GL_DEPTH_TEST),cull=glIsEnabled(GL_CULL_FACE),blend=glIsEnabled(GL_BLEND);
    GLint blend_func[4];
    glGetIntegerv(GL_BLEND_SRC_RGB,blend_func);glGetIntegerv(GL_BLEND_DST_RGB,blend_func+1);
    glGetIntegerv(GL_BLEND_SRC_ALPHA,blend_func+2);glGetIntegerv(GL_BLEND_DST_ALPHA,blend_func+3);
    GLfloat clear[4];glGetFloatv(GL_COLOR_CLEAR_VALUE,clear);
    glBindFramebuffer(GL_FRAMEBUFFER,mask->fbo);
    glViewport(0,0,PLANT_SHADOW_SIZE,PLANT_SHADOW_SIZE);
    glDisable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);
    glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(mask->program);
    glUniform3fv(qlcg_gl_uniform(mask->program,"uArea"),1,area);
    glUniform1f(qlcg_gl_uniform(mask->program,"uTexel"),texel);
    glBindVertexArray(mask->vao);
    if(upload) {
        glBindBuffer(GL_ARRAY_BUFFER,mask->instances);
        glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)((size_t)cache->contact_count*sizeof(*cache->contacts)),
                     cache->contacts,GL_DYNAMIC_DRAW);
    }
    glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,cache->contact_count);
    memcpy(mask->area,area,sizeof(area));mask->revision=tr->props_contact_revision;
    glBindVertexArray(0);glBindFramebuffer(GL_FRAMEBUFFER,f->output);
    glViewport(f->viewport[0],f->viewport[1],f->viewport[2],f->viewport[3]);
    glClearColor(clear[0],clear[1],clear[2],clear[3]);
    glBlendFuncSeparate(blend_func[0],blend_func[1],blend_func[2],blend_func[3]);
    if(!blend)glDisable(GL_BLEND);
    if(depth)glEnable(GL_DEPTH_TEST);
    if(cull)glEnable(GL_CULL_FACE);
}

static void shadow_macro_sun(const float sun[3],float out[3],float min_y) {
    out[0]=sun[0];out[1]=fmaxf(sun[1],min_y);out[2]=sun[2];
    if(out[0]*out[0]+out[2]*out[2]<1e-8f) { out[0]=0;out[1]=1;out[2]=0;return; }
    qlcg_unit3(out);
}

static void render_terrain_macro_shadow(TerrainRenderer *tr,const RegionData *reg,const ShadowCascade *cascade) {
    LightVisual *l=&tr->visual->light;
    const float *vp=cascade->vp;
    const RegionStream *st=reg->stream;
    TerrainFrustum frustum;qlcg_frustum_set(&frustum,vp);
    frustum.range_xz[2]=0.0f;
    glBindFramebuffer(GL_FRAMEBUFFER,cascade->fbo);glViewport(0,0,TERRAIN_SHADOW_SIZE,TERRAIN_SHADOW_SIZE);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
    glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(2.5f,4.0f);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(l->terrain);
    glUniformMatrix4fv(qlcg_gl_uniform(l->terrain,"uMVP"),1,GL_FALSE,vp);
    glUniform3f(qlcg_gl_uniform(l->terrain,"uCamPos"),0,0,0);
    TerrainDrawBatch batch = {0};
    for(int i=0;i<st->count;i++) {
        int slot=st->active[i];
        const RegionData *c=st->slots[slot].data;
        TerrainChunkGPU *g=tr->chunks+slot;
        if(!c||!g->terrain_ready||!qlcg_frustum_bounds(&frustum,&g->bounds)) continue;
        if(g->cliff_vao&&g->cliff_vertex_count) {
            glBindVertexArray(g->cliff_vao);glDrawArrays(GL_TRIANGLES,0,g->cliff_vertex_count);
        }
        if(g->cave_vao&&g->cave_vertex_count) {
            glBindVertexArray(g->cave_vao);glDrawArrays(GL_TRIANGLES,0,g->cave_vertex_count);
        }
        int dx=c->center_cx-st->center_cx,dz=c->center_cz-st->center_cz;
        qlcg_terrain_queue_surface(tr,&batch,slot,dx*dx+dz*dz>16);
    }
    qlcg_terrain_draw_surfaces(tr,&batch,true);
    glPolygonOffset(0.0f,0.0f);glDisable(GL_POLYGON_OFFSET_FILL);
}

static void render_shadow_cascade(TerrainRenderer *tr,const RegionData *reg,const TerrainVisualFrame *f,
    const ShadowCascade *cascade,float reach,int plant_view,bool wind) {
    LightVisual *l=&tr->visual->light;
    const float *vp=cascade->vp;
    TerrainFrustum frustum;qlcg_frustum_set(&frustum,vp);
    frustum.range_xz[0]=(float)(cascade->target[0]-tr->anchor_x);
    frustum.range_xz[1]=(float)(cascade->target[2]-tr->anchor_z);
    frustum.range_xz[2]=reach;
    glBindFramebuffer(GL_FRAMEBUFFER,cascade->fbo);glViewport(0,0,SHADOW_SIZE,SHADOW_SIZE);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.5f,2.5f);
    glUseProgram(l->terrain);
    glUniformMatrix4fv(qlcg_gl_uniform(l->terrain,"uMVP"),1,GL_FALSE,vp);
    glUniform3f(qlcg_gl_uniform(l->terrain,"uCamPos"),0,0,0);
    TerrainDrawBatch batch = {0};
    for(int i=0;i<reg->stream->count;i++) {
        int slot=reg->stream->active[i];
        TerrainChunkGPU *g=tr->chunks+slot;
        if(!reg->stream->slots[slot].data||!g->terrain_ready||!qlcg_frustum_bounds(&frustum,&g->bounds)) continue;
        if(g->cliff_vao&&g->cliff_vertex_count) {
            glBindVertexArray(g->cliff_vao);glDrawArrays(GL_TRIANGLES,0,g->cliff_vertex_count);
        }
        if(g->cave_vao&&g->cave_vertex_count) {
            glBindVertexArray(g->cave_vao);glDrawArrays(GL_TRIANGLES,0,g->cave_vertex_count);
        }
        qlcg_terrain_queue_surface(tr,&batch,slot,false);
    }
    qlcg_terrain_draw_surfaces(tr,&batch,true);
    glPolygonOffset(0.0f,0.0f);glDisable(GL_POLYGON_OFFSET_FILL);
    glUseProgram(l->plant);
    glUniformMatrix4fv(qlcg_gl_uniform(l->plant,"uMVP"),1,GL_FALSE,vp);
    glUniform3f(qlcg_gl_uniform(l->plant,"uCamPos"),0,0,0);
    glUniform1f(qlcg_gl_uniform(l->plant,"uTime"),f->time);
    GLint height=qlcg_gl_uniform(l->plant,"uHeight"),shrub=qlcg_gl_uniform(l->plant,"uShrub");
    GLint grass=qlcg_gl_uniform(l->plant,"uGrass");
    for(int kind=0;kind<2;kind++) {
        PlantBatch *batches=kind?tr->rocks:tr->plants;
        int count=kind?tr->rock_batch_count:tr->plant_batch_count;
        glUniform1f(qlcg_gl_uniform(l->plant,"uEnable"),!kind&&wind?1:0);
        for(int i=0;i<count;i++) {
            PlantBatch *b=batches+i;if(!b->vao||b->inst_count<=0) continue;
            int visible=qlcg_batch_visible(b,vp,&frustum,plant_view);
            if(!visible)continue;
            glUniform1f(height,kind?1:b->height);
            glUniform1f(shrub,b->category==PLANT_CAT_GUAN?1:0);
            glUniform1f(grass,b->category==PLANT_CAT_CAO?1:0);
            glDrawElementsInstanced(GL_TRIANGLES,b->idx_count,GL_UNSIGNED_INT,0,visible);
        }
    }
    if(l->sprites&&tr->sprites.tex&&(tr->far_cross_count||tr->far_bill_count)) {
        glUseProgram(l->sprites);
        glUniformMatrix4fv(qlcg_gl_uniform(l->sprites,"uMVP"),1,GL_FALSE,vp);
        glUniform3f(qlcg_gl_uniform(l->sprites,"uCamPos"),0,0,0);
        float x=cascade->right[0],z=cascade->right[2],length=hypotf(x,z);
        glUniform3f(qlcg_gl_uniform(l->sprites,"uCamRight"),length>.001f?x/length:1,0,length>.001f?z/length:0);
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,tr->sprites.tex);
        GLint mode=qlcg_gl_uniform(l->sprites,"uMode");
        for(int i=0;i<2;i++) {
            int visible=qlcg_far_visible(tr,i,vp,&frustum,plant_view);
            if(!visible)continue;
            glUniform1i(mode,i);
            glDrawElementsInstanced(GL_TRIANGLES,i?tr->far_bill_idx:tr->far_cross_idx,GL_UNSIGNED_SHORT,0,visible);
        }
    }
    glUseProgram(l->building);
    glUniformMatrix4fv(qlcg_gl_uniform(l->building,"uMVP"),1,GL_FALSE,vp);
    qlcg_terrain_settlement_draw(tr,reg,reg->stream->world,&frustum,l->building,true);
}

static void light_render(TerrainRenderer *tr,const RegionData *reg,const TerrainVisualFrame *f) {
    LightVisual *l=&tr->visual->light;
    if(f->sky.sun_dir[1]<=-.105f) {
        l->distant.valid=false;l->nearby.valid=false;l->terrain_macro.valid=false;return;
    }
    bool detail_sun=f->sky.sun_dir[1]>.01f;
    if(detail_sun) plant_shadow_mask_render(tr,reg->stream,f);
    l->center[0]=f->camera[0];l->center[1]=f->camera[2];
    int distance=qlcg_clampi(f->settings->shadow_distance,0,f->settings->render_distance);
    bool resized=l->distance!=distance;
    l->distance=distance;
    if(resized) l->distant.valid=false;
    bool want_detail=detail_sun&&distance>0;
    bool want_macro=reg->stream&&reg->stream->count>0;
    if(!want_detail) { l->distant.valid=false;l->nearby.valid=false; }
    if(!want_macro) l->terrain_macro.valid=false;
    if(!want_detail&&!want_macro) return;
    GLint framebuffer=f->output,depth_func;
    const GLint *viewport=f->viewport;
    if(!light_init(l)) { glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);return; }
    const float *sun=f->sky.sun_dir;
    uint32_t settlements=qlcg_terrain_settlement_revision(tr);
    double anchor[3]={tr->anchor_x,0,tr->anchor_z};
    bool wind=false,far_dirty=false,near_dirty=false,macro_dirty=false;
    if(want_detail) {
        float radius=(float)(distance*CHUNK_SIZE);
        bool rebased=l->anchor_x!=tr->anchor_x||l->anchor_z!=tr->anchor_z;
        double near_target[3]={anchor[0]+f->camera[0],f->camera[1],anchor[2]+f->camera[2]};
        double far_target[3]={near_target[0],near_target[1]+8.0,near_target[2]};
        bool far_projection=update_shadow_projection(&l->distant,far_target,anchor,sun,rebased,radius,8,4,.002f,SHADOW_SIZE);
        bool near_projection=update_shadow_projection(&l->nearby,near_target,anchor,sun,rebased,SHADOW_NEAR_HALF,2,2,.0004f,SHADOW_SIZE);
        bool scene_dirty=l->revision!=reg->stream->revision||l->props!=tr->props_revision||l->mesh!=tr->mesh_version||
            l->settlements!=settlements||resized||l->vegetation!=tr->props_distance||
            l->detail!=tr->props_detail_distance||l->form!=tr->props_form;
        wind=f->settings->natural_physics&&tr->plant_batch_count>0&&tr->plant_inst_total>0;
        far_dirty=far_projection||scene_dirty;
        near_dirty=near_projection||scene_dirty||l->wind!=wind||(wind&&l->time!=f->time);
    }
    if(want_macro) {
        float macro_half=fmaxf(192.0f,(float)(reg->stream->radius+1)*(float)CHUNK_SIZE);
        bool macro_resized=fabsf(l->macro_half-macro_half)>1.0f;
        if(macro_resized) { l->macro_half=macro_half;l->terrain_macro.valid=false; }
        float macro_sun[3];shadow_macro_sun(sun,macro_sun,0.09f);
        bool macro_rebased=l->macro_anchor_x!=tr->anchor_x||l->macro_anchor_z!=tr->anchor_z;
        double macro_target[3]={anchor[0]+f->camera[0],f->camera[1],anchor[2]+f->camera[2]};
        bool macro_proj=update_shadow_projection(&l->terrain_macro,macro_target,anchor,macro_sun,
            macro_rebased,macro_half,32.0f,16.0f,.004f,TERRAIN_SHADOW_SIZE);
        macro_dirty=macro_proj||macro_resized||l->macro_revision!=reg->stream->revision||l->macro_mesh!=tr->mesh_version;
    }
    if(!far_dirty&&!near_dirty&&!macro_dirty) { glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);return; }
    glGetIntegerv(GL_DEPTH_FUNC,&depth_func);
    if(far_dirty) render_shadow_cascade(tr,reg,f,&l->distant,(float)(distance*CHUNK_SIZE)+8.0f,QL_VIEW_SHADOW,false);
    if(near_dirty) render_shadow_cascade(tr,reg,f,&l->nearby,(float)(distance*CHUNK_SIZE)+2.0f,QL_VIEW_SHADOW_NEAR,wind);
    if(macro_dirty) render_terrain_macro_shadow(tr,reg,&l->terrain_macro);
    if(far_dirty||near_dirty) {
        l->mesh=tr->mesh_version;l->revision=reg->stream->revision;l->props=tr->props_revision;
        l->anchor_x=tr->anchor_x;l->anchor_z=tr->anchor_z;l->settlements=settlements;
        l->wind=wind;l->time=f->time;
        l->vegetation=tr->props_distance;l->detail=tr->props_detail_distance;l->form=tr->props_form;
    }
    if(macro_dirty) {
        l->macro_revision=reg->stream->revision;l->macro_mesh=tr->mesh_version;
        l->macro_anchor_x=tr->anchor_x;l->macro_anchor_z=tr->anchor_z;
    }
    glBindVertexArray(0);glBindFramebuffer(GL_FRAMEBUFFER,framebuffer);
    glDepthFunc(depth_func);
    glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
}

bool qlcg_visual_paint_ready(TerrainRenderer *tr) {
    if(!tr->visual)tr->visual=calloc(1,sizeof(*tr->visual));
    return tr->visual&&paint_init(&tr->visual->paint);
}
bool qlcg_visual_paint_target_ready(TerrainRenderer *tr,int width,int height,int samples) {
    if(tr->visual){PaintVisual *p=&tr->visual->paint;if(p->fbo&&p->width==width&&p->height==height&&p->requested_samples==samples)return true;}
    GLint output,active,texture;glGetIntegerv(GL_FRAMEBUFFER_BINDING,&output);glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
    glActiveTexture(GL_TEXTURE0);glGetIntegerv(GL_TEXTURE_BINDING_2D,&texture);
    bool ready=qlcg_visual_paint_ready(tr)&&paint_prepare(&tr->visual->paint,width,height,samples);
    glBindFramebuffer(GL_FRAMEBUFFER,output);glBindTexture(GL_TEXTURE_2D,texture);glActiveTexture(active);
    return ready;
}
static void paint_boundary_prepare(TerrainRenderer *tr,const RegionData *reg) {
    PaintVisual *p=&tr->visual->paint;const RegionStream *st=reg->stream;
    if(!st||!tr->chunks)return;
    unsigned char cells[QLCG_STREAM_CAP]={0},flags[QLCG_STREAM_CAP]={0};
    const int side=QLCG_STREAM_SIDE,half=side/2;
    for(int i=0;i<st->count;i++) {
        int slot=st->active[i];const RegionData *c=st->slots[slot].data;
        if(!c||!tr->chunks[slot].terrain_ready)continue;
        int x=c->center_cx-st->center_cx,z=c->center_cz-st->center_cz;
        if(abs(x)>half||abs(z)>half||x*x+z*z>(st->radius+.5f)*(st->radius+.5f))continue;
        cells[(z+half)*side+x+half]=1;
    }
    for(int z=0;z<side;z++)for(int x=0;x<side;x++) {
        int i=z*side+x;if(!cells[i]){flags[i]=255;continue;}
        flags[i]=((x==0||!cells[i-1])?1:0)|((x==side-1||!cells[i+1])?2:0)|
            ((z==0||!cells[i-side])?4:0)|((z==side-1||!cells[i+side])?8:0)|
            ((x==0||z==0||!cells[i-side-1])?16:0)|
            ((x==side-1||z==0||!cells[i-side+1])?32:0)|
            ((x==0||z==side-1||!cells[i+side-1])?64:0)|
            ((x==side-1||z==side-1||!cells[i+side+1])?128:0);
    }
    bool fresh=!p->boundary;
    if(fresh)glGenTextures(1,&p->boundary);
    glActiveTexture(GL_TEXTURE0+7);glBindTexture(GL_TEXTURE_2D,p->boundary);
    if(fresh||memcmp(flags,p->boundary_data,sizeof(flags))) {
        GLint alignment;glGetIntegerv(GL_UNPACK_ALIGNMENT,&alignment);glPixelStorei(GL_UNPACK_ALIGNMENT,1);
        glTexImage2D(GL_TEXTURE_2D,0,GL_R8,side,side,0,GL_RED,GL_UNSIGNED_BYTE,flags);
        glPixelStorei(GL_UNPACK_ALIGNMENT,alignment);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        memcpy(p->boundary_data,flags,sizeof(flags));
    }
    p->boundary_origin[0]=(float)((st->center_cx-half)*(double)CHUNK_SIZE-tr->anchor_x);
    p->boundary_origin[1]=(float)((st->center_cz-half)*(double)CHUNK_SIZE-tr->anchor_z);
    glActiveTexture(GL_TEXTURE0);
}

void qlcg_visual_begin(TerrainRenderer *tr,const RegionData *reg,const GameSettings *s,
    const SkyClimate *sky,const WeatherProfile *weather,const float *camera,const float *vp,
    float fog_near,float fog_far,float clip_far,float time,bool underwater,TerrainVisualFrame *f) {
    memset(f,0,sizeof(*f));
    f->settings=s;f->sky=*sky;f->weather=*weather;
    f->grass_wind = tr->weather_visual.grass_wind;
    memcpy(f->camera,camera,sizeof(f->camera));memcpy(f->vp,vp,sizeof(f->vp));
    f->fog[0]=fog_near;f->fog[1]=fog_far;f->clip_far=clip_far;f->time=time;f->underwater=underwater;
    GLint viewport[4],output;
    if (tr->reflection_pass) {
        const WaterReflection *target=&tr->reflection_targets[tr->reflection_pass-1];
        viewport[0]=viewport[1]=0;viewport[2]=target->width;viewport[3]=target->height;
        output=(GLint)target->framebuffer;
    } else {
        glGetIntegerv(GL_VIEWPORT,viewport);glGetIntegerv(GL_FRAMEBUFFER_BINDING,&output);
    }
    f->width=viewport[2];f->height=viewport[3];
    f->output=output;memcpy(f->viewport,viewport,sizeof(viewport));
    if(!tr->visual&&(tr->build_faction||s->scroll_style||s->enhanced_lighting||s->decorative_clouds)) tr->visual=calloc(1,sizeof(*tr->visual));
    if(!tr->visual) return;
    PaintVisual *p=&tr->visual->paint;
    if(s->scroll_style) f->paint=paint_init(p);
    if(f->paint&&(!tr->reflection_pass||!p->boundary))paint_boundary_prepare(tr,reg);
    if(f->paint)qlcg_paint_uniforms(&f->colors,s->scroll_palette,f->sky.tint,f->sky.daylight,
        fmaxf(f->weather.rain,tr->rain_override),
        s->weather_atmosphere?qlcg_clampf((1-f->weather.fog)*1.15f,0,1):0,
        fmaxf(tr->plant_season==3?.86f:0,f->weather.snow),
        s->weather_atmosphere?f->weather.dust:0,f->fog);
    f->enhanced=s->enhanced_lighting&&!f->paint;
    if(f->enhanced&&!tr->reflection_pass){qlcg_profile_begin(QL_GPU_SHADOW);light_render(tr,reg,f);qlcg_profile_end(QL_GPU_SHADOW);}
    glBindFramebuffer(GL_FRAMEBUFFER,output);glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    if(f->paint&&!tr->reflection_pass) {
        int samples=s->antialias?qlcg_clampi(qlcg_gl_caps.max_samples,0,4):0;
        if(samples<2) samples=0;
        bool ready=paint_prepare(p,f->width,f->height,samples);
        if(ready) {
            tr->msaa_active=p->ms_fbo!=0;qlcg_metrics.samples=p->samples;
            p->output=output;memcpy(p->viewport,viewport,sizeof(viewport));p->drawing=true;
            glGetIntegerv(GL_DEPTH_FUNC,&p->depth_func);glDepthFunc(GL_LEQUAL);
            glBindFramebuffer(GL_FRAMEBUFFER,p->ms_fbo?p->ms_fbo:p->fbo);
            glViewport(0,0,f->width,f->height);glDepthMask(GL_TRUE);
            glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        } else {
            f->paint=false;glBindFramebuffer(GL_FRAMEBUFFER,output);
            glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        }
    }
    tr->visual->frame=*f;
}

GLuint qlcg_visual_target(const TerrainRenderer *tr,const TerrainVisualFrame *frame,GLint viewport[4]) {
    memcpy(viewport,frame->viewport,sizeof(frame->viewport));
    if (frame->paint && tr->visual && tr->visual->paint.drawing) {
        const PaintVisual *p=&tr->visual->paint;
        viewport[0]=viewport[1]=0;
        return p->ms_fbo?p->ms_fbo:p->fbo;
    }
    return (GLuint)frame->output;
}

void qlcg_visual_resume(TerrainRenderer *tr,const TerrainVisualFrame *f) {
    if(tr->visual) tr->visual->frame=*f;
}

GLuint qlcg_visual_program(const TerrainRenderer *tr,GLuint native,TerrainVisualPass pass) {
    return tr->visual&&tr->visual->frame.paint?tr->visual->paint.programs[pass]:native;
}

void qlcg_visual_program_init(GLuint program) {
    if(!program)return;
    const char *names[]={"uShadowTex","uShadowNearTex","uTerrainShadowTex","uGroundTex0","uGroundTex1","uAtlas","uAstralMap",
        "uWaterReflection0","uWaterReflection1","uCaveSoil","uSurfaceSceneColor","uPlantShadowMask","uBuildZones","uWaterDetailTex"};
    const int slots[]={6,7,TERRAIN_SHADOW_UNIT,0,1,0,0,4,5,2,3,5,10,13};
    glUseProgram(program);
    for(size_t i=0;i<sizeof(slots)/sizeof(slots[0]);i++)glUniform1i(qlcg_gl_uniform(program,names[i]),slots[i]);
}

/* 2x2m四格压入单纹素以覆盖远距 */
static size_t build_zone_offset(int side,int x,int z) {
    return ((size_t)(z/2)*side+x/2)*4+(z%2)*2+x%2;
}
static void build_zone_fill(BuildZoneTexture *mask,int cx,int cz,QlcgParcel local,uint8_t material) {
    int x0=local.x>-16?local.x+16:0,z0=local.z>-16?local.z+16:0;
    int x1=qlcg_clampi(local.x+local.width+16,0,CHUNK_SIZE),z1=qlcg_clampi(local.z+local.depth+16,0,CHUNK_SIZE);
    int x=(cx-mask->cx)*CHUNK_SIZE,z=(cz-mask->cz)*CHUNK_SIZE;
    if(x0==0 && z0==0 && x1==CHUNK_SIZE && z1==CHUNK_SIZE) {
        for(int row=0;row<CHUNK_SIZE;row+=2)
            memset(mask->pixels+build_zone_offset(mask->side,x,z+row),material,2*CHUNK_SIZE);
    } else {
        for(int row=z0;row<z1;row++) for(int col=x0;col<x1;col++)
            mask->pixels[build_zone_offset(mask->side,x+col,z+row)]=material;
    }
}
void qlcg_visual_build_zones(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world) {
    if(!tr->build_faction || !tr->visual) return;
    BuildZoneTexture *mask=&tr->visual->build_zones;
    const RegionStream *stream=reg->stream;
    int radius=stream->radius+1,cx=stream->center_cx-radius,cz=stream->center_cz-radius;
    int side=(2*radius+1)*CHUNK_SIZE/2;
    const TerritoryFaction *faction=tr->build_faction;
    const MacroWorld *owner=tr->build_owner;
    if(!owner) owner=world;
    if(mask->world==world && mask->faction==faction && mask->owner==owner &&
       mask->revision==world->territory_revision && mask->claims==world->claim_revision &&
       mask->owner_revision==owner->territory_revision && mask->owner_claims==owner->claim_revision &&
       mask->cx==cx && mask->cz==cz && mask->side==side) return;
    size_t bytes=(size_t)side*side*4;
    uint8_t *pixels=realloc(mask->pixels,bytes);
    if(!pixels) {mask->world=NULL;return;}
    GLuint texture=mask->texture;
    if(!texture) glGenTextures(1,&texture);
    if(!texture) {mask->pixels=pixels;mask->world=NULL;return;}
    *mask=(BuildZoneTexture){.texture=texture,.world=world,.owner=owner,.faction=faction,
        .revision=world->territory_revision,.claims=world->claim_revision,.owner_revision=owner->territory_revision,
        .owner_claims=owner->claim_revision,.cx=cx,.cz=cz,.side=side,.pixels=pixels};
    memset(pixels,0,bytes);
    const QlcgParcel cell={-16,-16,32,32,0};
    for(int z=cz;z<=cz+2*radius;z++) for(int x=cx;x<=cx+2*radius;x++) {
        QlcgCivTerritory t;
        if(!qlcg_civ_territory_at(world,x,z,&t) || t.faction!=faction) continue;
        int purpose=qlcg_land_purpose(t.owner,t.cx,t.cz,faction->id);
        build_zone_fill(mask,x,z,cell,(uint8_t)(purpose+1));
        /* 已摆地块保留原材质不受用途影响 */
        const QlcgLot *lot=qlcg_lot_local(t.owner,t.cx,t.cz);
        if(lot && lot->parcel_count) {
            for(unsigned i=0;i<lot->parcel_count;i++) build_zone_fill(mask,x,z,lot->parcels[i],LAND_PURPOSE_COUNT+1);
        } else if(lot && lot->type!=LOT_LAND && (lot->type!=LOT_FLAG || lot->count)) {
            build_zone_fill(mask,x,z,qlcg_lot_footprint(lot),LAND_PURPOSE_COUNT+1);
        } else if(!lot) {
            QlcgFarmPlot farm;
            if(qlcg_civ_territory_farm(&t,&farm)) {
                int width=(int)ceilf(farm.width),depth=(int)ceilf(farm.depth);
                if((int)lroundf(farm.yaw/1.57079632679f)&1) {int swap=width;width=depth;depth=swap;}
                QlcgParcel field={(int)floorf(farm.x-width*.5f),(int)floorf(farm.z-depth*.5f),width,depth};
                build_zone_fill(mask,x,z,field,LAND_PURPOSE_COUNT+1);
            }
        }
    }
    glActiveTexture(GL_TEXTURE0+10);
    glBindTexture(GL_TEXTURE_2D,texture);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,side,side,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    glActiveTexture(GL_TEXTURE0);
}
static const BuildZoneTexture *build_zone_current(const TerrainRenderer *tr) {
    if(!tr->build_faction || !tr->visual) return NULL;
    const BuildZoneTexture *mask=&tr->visual->build_zones;
    return mask->world && mask->faction==tr->build_faction?mask:NULL;
}
bool qlcg_visual_build_full_color(const TerrainRenderer *tr,float x,float z) {
    const BuildZoneTexture *mask=build_zone_current(tr);
    if(!mask) return true;
    int mx=(int)floor(x+tr->anchor_x-mask->cx*(double)CHUNK_SIZE),mz=(int)floor(z+tr->anchor_z-mask->cz*(double)CHUNK_SIZE);
    return mx>=0 && mz>=0 && mx<2*mask->side && mz<2*mask->side &&
        mask->pixels[build_zone_offset(mask->side,mx,mz)]>LAND_PURPOSE_COUNT;
}
void qlcg_visual_bind_build_zones(TerrainRenderer *tr,GLuint program) {
    GLint mode=qlcg_gl_uniform(program,"uBuildZoneMode");
    if(mode<0) return;
    /* 常规帧亦绑采样器以过校验 */
    glUniform1i(qlcg_gl_uniform(program,"uBuildZones"),10);
    const BuildZoneTexture *mask=build_zone_current(tr);
    glUniform1i(mode,mask?1+tr->build_zone_grid:0);
    if(!mask) return;
    glUniform2f(qlcg_gl_uniform(program,"uBuildZoneOrigin"),
        (float)(mask->cx*(double)CHUNK_SIZE-tr->anchor_x),(float)(mask->cz*(double)CHUNK_SIZE-tr->anchor_z));
    float palette[(LAND_PURPOSE_COUNT+1)*3]={0};
    for(int i=0;i<LAND_PURPOSE_COUNT;i++) {
        uint32_t rgb=qlcg_land_purpose_rgb(i);
        for(int j=0;j<3;j++) palette[(i+1)*3+j]=((rgb>>(16-j*8))&255)/255.f;
    }
    glUniform3fv(qlcg_gl_uniform(program,"uBuildZonePalette[0]"),LAND_PURPOSE_COUNT+1,palette);
    glActiveTexture(GL_TEXTURE0+10);glBindTexture(GL_TEXTURE_2D,mask->texture);glActiveTexture(GL_TEXTURE0);
}
void qlcg_visual_bind(TerrainRenderer *tr,GLuint program) {
    glUseProgram(program);
    qlcg_visual_bind_build_zones(tr,program);
    const float *beam = tr->equipment_beam;
    float visible = tr->reflection_pass ? 0.0f : 1.0f;
    static const char *light_uniforms[]={"uLotLights[0]","uLotLights[1]","uLotLights[2]","uLotLights[3]"};
    int lights=tr->reflection_pass?0:tr->lot_light_count;
    glUniform1i(qlcg_gl_uniform(program,"uLotLightCount"),lights);
    for(int i=0;i<lights;i++) {
        const float *p=tr->lot_lights[i];
        glUniform4f(qlcg_gl_uniform(program,light_uniforms[i]),p[0],p[1],p[2],p[3]);
    }
    glUniform4f(qlcg_gl_uniform(program,"uEquipmentBeam"),beam[0],beam[1],beam[2],beam[3]*visible);
    glUniform1f(qlcg_gl_uniform(program,"uEquipmentBeamRange"),tr->equipment_beam_range>0.5f?tr->equipment_beam_range:3.0f);
    glUniform3fv(qlcg_gl_uniform(program,"uEquipmentOriginDelta"),1,tr->equipment_origin_delta);
    glUniform1f(qlcg_gl_uniform(program,"uEquipmentNightVision"),tr->equipment_night_vision*visible);
    glUniform1f(qlcg_gl_uniform(program,"uEquipmentAquaticVision"),tr->equipment_aquatic_vision*visible);
    if(!tr->visual)return;
    const TerrainVisualFrame *f=&tr->visual->frame;
    const GameSettings *s=f->settings;
    if(f->paint) {
        PaintVisual *p=&tr->visual->paint;PaintBindings temporary,*bindings=NULL;
        for(int i=0;i<QL_VIS_COUNT+2;i++)if(p->bindings[i].program==program){bindings=p->bindings+i;break;}
        if(!bindings){paint_bindings_init(&temporary,program);bindings=&temporary;}
        if(bindings->location[PU_BOUNDARY]>=0) {
            glActiveTexture(GL_TEXTURE0+7);glBindTexture(GL_TEXTURE_2D,p->boundary);glActiveTexture(GL_TEXTURE0);
            paint_int(bindings,PU_BOUNDARY,7);
            paint_vec2(bindings,PU_BOUNDARYORIGIN,p->boundary_origin[0],p->boundary_origin[1]);
            paint_float(bindings,PU_BOUNDARYSIZE,p->boundary?(float)CHUNK_SIZE:0);
            paint_float(bindings,PU_BOUNDARYGUARD,
                fmaxf(1.5f,s->scroll_line_width*qlcg_clampf(f->height/900.0f,.75f,2)*2.75f)*2.5f+2);
        }
        paint_int(bindings,PU_PAINTPALETTE,s->scroll_palette+1);
        paint_vec3(bindings,PU_PAINTPAPER,f->colors.paper);
        paint_vec3(bindings,PU_PAINTSKY,f->colors.sky);
        paint_vec3(bindings,PU_PAINTSNOW,f->colors.snow);
        paint_vec3(bindings,PU_PAINTSNOWFAR,f->colors.snow_far);
        paint_vec2(bindings,PU_PAINTFOG,f->colors.fog[0],f->colors.fog[1]);
        paint_matrix(bindings,PU_VP,f->vp);
        paint_vec3(bindings,PU_EYE,f->camera);
        paint_vec2(bindings,PU_VIEWPORT,(float)f->width,(float)f->height);
        paint_vec2(bindings,PU_FOGRANGE,f->fog[0],f->fog[1]);
        paint_int(bindings,PU_PALETTE,s->scroll_palette);
        paint_float(bindings,PU_PIGMENT,s->scroll_pigment);
        paint_float(bindings,PU_INK,s->scroll_ink);
        paint_float(bindings,PU_BASEY,f->camera[1]-1.7f);
        float snow=fmaxf(tr->plant_season==3?0.86f:0,f->weather.snow);
        paint_float(bindings,PU_SNOWAMT,snow);
        paint_float(bindings,PU_WET,fmaxf(f->weather.rain,tr->rain_override));
        paint_float(bindings,PU_HAZE,s->weather_atmosphere?qlcg_clampf((1-f->weather.fog)*1.15f,0,1):0);
        paint_float(bindings,PU_DUST,s->weather_atmosphere?f->weather.dust:0);
        paint_vec3(bindings,PU_SKYTINT,f->sky.tint);
        paint_float(bindings,PU_DAYLIGHT,f->sky.daylight);
        paint_float(bindings,PU_DETAIL,1);
        paint_float(bindings,PU_TIME,f->time);
        paint_int(bindings,PU_UNDERWATER,f->underwater);
        paint_vec3(bindings,PU_WATERFOG,f->sky.horizon);
        return;
    }
    glUniform1i(qlcg_gl_uniform(program,"uEnhanced"),f->enhanced);
    if(!f->enhanced) return;
    const SkyClimate *sky=&f->sky;
    float sun_y=sky->sun_dir[1];
    float elevation=qlcg_clampf(sun_y,0,1),warm=powf(1-elevation,1.45f);
    float daylight=qlcg_clampf(sky->daylight,0,1);
    float cloud_dim=1.0f-0.42f*qlcg_clampf(sky->cloud_cov,0,1)*(0.4f+0.6f*qlcg_clampf(f->weather.rain,0,1));
    float intensity=(0.94f+0.36f*elevation)*qlcg_smoothf(-0.025f,0.075f,sun_y)*cloud_dim;
    glUniform3f(qlcg_gl_uniform(program,"uSunColor"),(1.12f+0.46f*warm)*intensity,
        (0.99f-0.12f*warm)*intensity,(0.85f-0.46f*warm)*intensity);
    glUniform3f(qlcg_gl_uniform(program,"uSkyAmb"),0.21f+0.06f*(1-daylight),0.25f+0.05f*(1-daylight),0.34f+0.04f*(1-daylight));
    glUniform3f(qlcg_gl_uniform(program,"uGroundAmb"),0.12f+0.02f*(1-daylight),0.11f+0.02f*(1-daylight),0.095f+0.015f*(1-daylight));
    float twilight=qlcg_smoothf(-0.105f,-0.01f,sun_y)*(1.0f-qlcg_smoothf(0.03f,0.16f,sun_y))*
        qlcg_clampf(sky->glow_amt,0,1.35f)*cloud_dim;
    float tw_dir[3];shadow_macro_sun(sky->sun_dir,tw_dir,0.14f);
    glUniform3f(qlcg_gl_uniform(program,"uTwilightLight"),sky->glow[0]*0.72f*twilight,
        sky->glow[1]*0.72f*twilight,sky->glow[2]*0.72f*twilight);
    glUniform3fv(qlcg_gl_uniform(program,"uTwilightDir"),1,tw_dir);
    glUniform1f(qlcg_gl_uniform(program,"uWet"),qlcg_clampf(fmaxf(f->weather.rain,tr->rain_override),0,1));
    glUniform1f(qlcg_gl_uniform(program,"uSnowAmt"),fmaxf(tr->plant_season==3?0.85f:0,f->weather.snow));
    glUniform1f(qlcg_gl_uniform(program,"uHaze"),s->weather_atmosphere?qlcg_clampf(sky->cloud_cov*0.5f,0,1):0);
    LightVisual *l=&tr->visual->light;
    bool shadows=l->distant.valid&&l->nearby.valid&&sun_y>.01f;
    float radius=shadows?(float)(l->distance*CHUNK_SIZE):0.0f;
    glUniform1i(qlcg_gl_uniform(program,"uShadowOn"),shadows);
    glUniform4f(qlcg_gl_uniform(program,"uShadowRange"),l->center[0],l->center[1],radius,
                799.0f/(shadow_depth_span(radius)-1.0f));
    float macro_strength=qlcg_smoothf(-0.105f,0.015f,sun_y);
    bool terrain_shadow=l->terrain_macro.valid&&macro_strength>.001f;
    float macro_half=l->macro_half>1.0f?l->macro_half:192.0f;
    float macro_bias=799.0f/(shadow_depth_span(macro_half)-1.0f);
    float macro_noff=fmaxf(0.45f,macro_half*2.0f/(float)TERRAIN_SHADOW_SIZE*0.70f);
    glUniform1i(qlcg_gl_uniform(program,"uTerrainShadowOn"),terrain_shadow?1:0);
    glUniformMatrix4fv(qlcg_gl_uniform(program,"uTerrainShadowVP"),1,GL_FALSE,l->terrain_macro.vp);
    glUniform4f(qlcg_gl_uniform(program,"uTerrainShadowParams"),1.0f/TERRAIN_SHADOW_SIZE,macro_bias,macro_strength,macro_noff);
    GLint area_location=qlcg_gl_uniform(program,"uPlantShadowArea");
    if(area_location>=0) {
        const PlantShadowMask *mask=&l->contacts;
        bool ready=mask->fbo&&mask->revision==tr->props_contact_revision&&tr->prop_cache&&
            tr->prop_cache->contact_count>0&&sun_y>.01f;
        glUniform3f(area_location,mask->area[0],mask->area[1],ready?mask->area[2]:0);
        if(ready) { glActiveTexture(GL_TEXTURE0+5);glBindTexture(GL_TEXTURE_2D,mask->texture); }
    }
    glUniform1i(qlcg_gl_uniform(program,"uDebugShadow"),0);
    glUniformMatrix4fv(qlcg_gl_uniform(program,"uShadowVP"),1,GL_FALSE,l->distant.vp);
    glUniformMatrix4fv(qlcg_gl_uniform(program,"uShadowNearVP"),1,GL_FALSE,l->nearby.vp);
    glUniform2f(qlcg_gl_uniform(program,"uShadowTexel"),1.0f/SHADOW_SIZE,1.0f/SHADOW_SIZE);
    glActiveTexture(GL_TEXTURE0+6);glBindTexture(GL_TEXTURE_2D,l->distant.texture);
    glActiveTexture(GL_TEXTURE0+7);glBindTexture(GL_TEXTURE_2D,l->nearby.texture);
    if(l->terrain_macro.texture) {
        glActiveTexture(GL_TEXTURE0+TERRAIN_SHADOW_UNIT);glBindTexture(GL_TEXTURE_2D,l->terrain_macro.texture);
    }
    glActiveTexture(GL_TEXTURE0);
}

void qlcg_visual_clouds_prepare(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world) {
    if(!tr->visual||tr->reflection_pass||!tr->visual->frame.settings->decorative_clouds)return;
    if(!tr->visual->clouds)tr->visual->clouds=qlcg_clouds_create();
    const TerrainVisualFrame *f=&tr->visual->frame;
    qlcg_clouds_update(tr->visual->clouds,world,&tr->weather_sys,tr->weather_unix_ms,
        f->time,(double)reg->center_x+tr->x,(double)reg->center_z+tr->z);
}

void qlcg_visual_clouds_bind(TerrainRenderer *tr,GLuint program) {
    const TerrainVisualFrame *f=tr->visual?&tr->visual->frame:NULL;
    bool enabled=f&&f->settings->decorative_clouds&&!f->underwater;
    glUniform1f(qlcg_gl_uniform(program,"uCloudAmount"),enabled?1:0);
    if(enabled)qlcg_clouds_bind(tr->visual->clouds,program,
        tr->anchor_x+f->camera[0],tr->anchor_z+f->camera[2],f->camera[1]);
}

bool qlcg_visual_sky(TerrainRenderer *tr,const float *forward,const float *right,const float *up,
    float aspect,float tan_half,const AstraFrame *astronomy) {
    if(!tr->visual||!tr->visual->frame.paint) return false;
    const TerrainVisualFrame *f=&tr->visual->frame;
    GLuint program=tr->visual->paint.sky;qlcg_visual_bind(tr,program);
    glDepthMask(GL_FALSE);glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);
    glUniform3fv(qlcg_gl_uniform(program,"uCamFwd"),1,forward);
    glUniform3fv(qlcg_gl_uniform(program,"uCamRight"),1,right);
    glUniform3fv(qlcg_gl_uniform(program,"uCamUp"),1,up);
    glUniform1f(qlcg_gl_uniform(program,"uAspect"),aspect);
    glUniform1f(qlcg_gl_uniform(program,"uTanHalf"),tan_half);
    glUniform3fv(qlcg_gl_uniform(program,"uSunDir"),1,f->sky.sun_dir);
    glUniform3fv(qlcg_gl_uniform(program,"uMoonDir"),1,f->sky.moon_dir);
    glUniform1f(qlcg_gl_uniform(program,"uMoonAmt"),f->sky.moon);
    qlcg_visual_clouds_bind(tr,program);
    glUniform1f(qlcg_gl_uniform(program,"uFlash"),f->sky.flash);
    glUniform1f(qlcg_gl_uniform(program,"uSunMoonAmt"),f->weather.id==900?1:0);
    glUniform1i(qlcg_gl_uniform(program,"uLunarPhase"),astronomy&&f->weather.id<900);
    if(astronomy) qlcg_astra_uniforms(program,astronomy);
    glBindVertexArray(tr->visual->paint.vao);glDrawArrays(GL_TRIANGLES,0,3);
    glDepthMask(GL_TRUE);
    return true;
}

void qlcg_visual_strokes(TerrainRenderer *tr,const RegionData *reg) {
    (void)tr;(void)reg;
}

void qlcg_visual_end(TerrainRenderer *tr) {
    if(!tr->visual||!tr->visual->paint.drawing) return;
    qlcg_profile_begin(QL_GPU_PAINT);
    PaintVisual *p=&tr->visual->paint;
    const TerrainVisualFrame *f=&tr->visual->frame;
    if(p->ms_fbo) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER,p->ms_fbo);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,p->fbo);
        GLenum attachment=GL_COLOR_ATTACHMENT0;glReadBuffer(attachment);glDrawBuffers(1,&attachment);
        glBlitFramebuffer(0,0,p->width,p->height,0,0,p->width,p->height,GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT,GL_NEAREST);
        attachment=GL_COLOR_ATTACHMENT1;glReadBuffer(attachment);glDrawBuffers(1,&attachment);
        glBlitFramebuffer(0,0,p->width,p->height,0,0,p->width,p->height,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        const GLenum attachments[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1};glDrawBuffers(2,attachments);
    }
    glBindFramebuffer(GL_FRAMEBUFFER,p->output);
    glViewport(p->viewport[0],p->viewport[1],p->viewport[2],p->viewport[3]);
    glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
    glUseProgram(p->edge);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,p->color);
    glUniform1i(p->edge_loc[PE_TEX],0);
    glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,p->depth);
    glUniform1i(p->edge_loc[PE_DEPTH],1);
    glActiveTexture(GL_TEXTURE0+2);glBindTexture(GL_TEXTURE_2D,p->terrain);
    glUniform1i(p->edge_loc[PE_TERRAIN],2);
    float tan_half=tanf(f->settings->fov*QLCG_PI/360.0f);
    glUniform2f(p->edge_loc[PE_PROJECTION],tan_half*p->width/p->height,tan_half);
    glUniform1i(p->edge_loc[PE_PALETTE],f->settings->scroll_palette);
    glUniform2f(p->edge_loc[PE_TEXEL],1.0f/p->width,1.0f/p->height);
    glUniform2f(p->edge_loc[PE_CLIPRANGE],0.15f,f->clip_far);
    glUniform2f(p->edge_loc[PE_EDGERANGE],6*CHUNK_SIZE,8*CHUNK_SIZE);
    glUniform1f(p->edge_loc[PE_STRENGTH],f->settings->scroll_ink);
    glUniform1f(p->edge_loc[PE_WASH],0.56f);
    glUniform1f(p->edge_loc[PE_LINEWIDTH],f->settings->scroll_line_width*qlcg_clampf(p->height/900.0f,0.75f,2));
    const float ink[3][3]={{0.14f,0.19f,0.17f},{0.21f,0.16f,0.13f},{31/255.0f,28/255.0f,26/255.0f}};
    const float deep[3][3]={{0.08f,0.11f,0.10f},{0.12f,0.09f,0.08f},{17/255.0f,16/255.0f,14/255.0f}};
    int palette=qlcg_clampi(f->settings->scroll_palette,0,2);
    glUniform3fv(p->edge_loc[PE_INK],1,ink[palette]);
    glUniform3fv(p->edge_loc[PE_INKDEEP],1,deep[palette]);
    glBindVertexArray(p->vao);glDrawArrays(GL_TRIANGLES,0,3);
    glBindVertexArray(0);glActiveTexture(GL_TEXTURE0);glDepthMask(GL_TRUE);
    glDepthFunc(p->depth_func);
    p->drawing=false;qlcg_profile_end(QL_GPU_PAINT);
}

void qlcg_visual_reset(TerrainRenderer *tr) {
    if(!tr->visual) return;
    qlcg_clouds_free(tr->visual->clouds);tr->visual->clouds=NULL;
    tr->visual->light.distant.valid=false;
    tr->visual->light.nearby.valid=false;
    tr->visual->light.terrain_macro.valid=false;
    tr->visual->paint.revision=UINT64_MAX;
    tr->visual->paint.drawing=false;
}

void qlcg_visual_free(TerrainRenderer *tr) {
    if(!tr->visual) return;
    PaintVisual *p=&tr->visual->paint;LightVisual *l=&tr->visual->light;
    qlcg_clouds_free(tr->visual->clouds);
    qlcg_gl_delete_textures(1,&tr->visual->build_zones.texture);
    free(tr->visual->build_zones.pixels);
    paint_targets_free(p);free(p->strokes);
    qlcg_gl_delete_textures(1,&p->boundary);
    for(int i=0;i<QL_VIS_COUNT;i++) qlcg_gl_delete_program(p->programs[i]);
    qlcg_gl_delete_program(p->sky);qlcg_gl_delete_program(p->edge);qlcg_gl_delete_program(p->stroke);
    GLuint vaos[]={p->vao,p->stroke_vao};qlcg_gl_delete_vertex_arrays(2,vaos);
    qlcg_gl_delete_buffers(1,&p->stroke_vbo);
    qlcg_gl_delete_framebuffers(1,&l->distant.fbo);qlcg_gl_delete_textures(1,&l->distant.texture);
    qlcg_gl_delete_framebuffers(1,&l->nearby.fbo);qlcg_gl_delete_textures(1,&l->nearby.texture);
    qlcg_gl_delete_framebuffers(1,&l->terrain_macro.fbo);qlcg_gl_delete_textures(1,&l->terrain_macro.texture);
    qlcg_gl_delete_program(l->terrain);qlcg_gl_delete_program(l->plant);
    qlcg_gl_delete_program(l->building);qlcg_gl_delete_program(l->sprites);
    PlantShadowMask *mask=&l->contacts;
    qlcg_gl_delete_program(mask->program);
    qlcg_gl_delete_framebuffers(1,&mask->fbo);qlcg_gl_delete_textures(1,&mask->texture);
    qlcg_gl_delete_vertex_arrays(1,&mask->vao);qlcg_gl_delete_buffers(1,&mask->instances);
    free(tr->visual);tr->visual=NULL;
}
