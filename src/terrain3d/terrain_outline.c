#include "terrain_outline.h"
#include "terrain_prop_shaders.h"
#include "core/math_util.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct TerrainOutline {
    GLuint framebuffer, mask, depth, quad;
    GLuint prop_program, plant_program, composite_program;
    GLuint route_program, route_vao, route_vbo;
    GLsizei route_size;
    CaveRoute route_geometry;
    const MacroWorld *route_world;
    double route_x, route_z;
    int width, height;
    bool packed_depth;
    const MacroWorld *world;
    AimHitKind kind;
    int prop_kind;
    double origin_x, origin_z, acquired_ms;
    float origin_y, opacity;
};

static const char *MASK_FS =
    "flat in float vAim;\n"
    "out vec4 frag;\n"
    "void main(){if(vAim<0.5)discard;frag=vec4(1.0);}\n";

static const char *ROUTE_VS =
    "layout(location=0) in vec3 aPosition;\n"
    "uniform mat4 uMVP;\n"
    "void main(){gl_Position=uMVP*vec4(aPosition,1.0);}\n";
static const char *ROUTE_FS = "out vec4 frag;void main(){frag=vec4(1.0);}";

static const char *COMPOSITE_VS =
    "out vec2 vUv;\n"
    "void main(){\n"
    "    vUv=vec2((gl_VertexID<<1)&2,gl_VertexID&2);\n"
    "    gl_Position=vec4(vUv*2.0-1.0,0.0,1.0);\n"
    "}\n";

static const char *COMPOSITE_FS =
    "in vec2 vUv;\n"
    "uniform sampler2D uMask;\n"
    "uniform vec2 uTexel;\n"
    "uniform float uOpacity;\n"
    "out vec4 frag;\n"
    "void main(){\n"
    "    vec2 d=uTexel*1.5;\n"
    "    float center=texture(uMask,vUv).r;\n"
    "    float outer=max(texture(uMask,vUv+vec2(d.x,0)).r,texture(uMask,vUv-vec2(d.x,0)).r);\n"
    "    outer=max(outer,max(texture(uMask,vUv+vec2(0,d.y)).r,texture(uMask,vUv-vec2(0,d.y)).r));\n"
    "    d*=0.7071;\n"
    "    outer=max(outer,max(texture(uMask,vUv+d).r,texture(uMask,vUv-d).r));\n"
    "    d.x=-d.x;\n"
    "    outer=max(outer,max(texture(uMask,vUv+d).r,texture(uMask,vUv-d).r));\n"
    "    frag=vec4(vec3(1.0),max(outer-center,center*uOpacity));\n"
    "}\n";

float qlcg_preview_breath(double elapsed_ms) {
    float wave=sinf((float)(fmod(elapsed_ms,2000.0)*(.0005*QLCG_PI)));
    return .05f*wave*wave;
}

static void free_target(struct TerrainOutline *outline) {
    qlcg_gl_delete_framebuffers(1,&outline->framebuffer);
    qlcg_gl_delete_textures(1,&outline->mask);
    qlcg_gl_delete_renderbuffers(1,&outline->depth);
    outline->framebuffer=outline->mask=outline->depth=0;
}

static bool ensure_target(struct TerrainOutline *outline,int width,int height,bool packed_depth) {
    if (outline->framebuffer && outline->width==width && outline->height==height &&
        outline->packed_depth==packed_depth) return true;
    free_target(outline);
    glGenFramebuffers(1,&outline->framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER,outline->framebuffer);
    glGenTextures(1,&outline->mask);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,outline->mask);
    glTexImage2D(GL_TEXTURE_2D,0,GL_R8,width,height,0,GL_RED,GL_UNSIGNED_BYTE,NULL);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,outline->mask,0);
    glGenRenderbuffers(1,&outline->depth);
    glBindRenderbuffer(GL_RENDERBUFFER,outline->depth);
    glRenderbufferStorage(GL_RENDERBUFFER,packed_depth?GL_DEPTH24_STENCIL8:GL_DEPTH_COMPONENT24,width,height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,packed_depth?GL_DEPTH_STENCIL_ATTACHMENT:GL_DEPTH_ATTACHMENT,
                              GL_RENDERBUFFER,outline->depth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) {
        free_target(outline);
        return false;
    }
    outline->width=width;
    outline->height=height;
    outline->packed_depth=packed_depth;
    return true;
}

static void track_target(struct TerrainOutline *outline,const TerrainRenderer *tr,
                         const MacroWorld *world,const TerrainToolHit *aim,double now) {
    const float *origin=aim->model_origin;
    double x=tr->anchor_x+origin[0],z=tr->anchor_z+origin[2];
    if (outline->world!=world || outline->kind!=aim->kind || outline->prop_kind!=aim->prop_kind ||
        fabs(outline->origin_x-x)>.005 || fabs(outline->origin_z-z)>.005 || fabsf(outline->origin_y-origin[1])>.005f) {
        outline->world=world;
        outline->kind=aim->kind;
        outline->prop_kind=aim->prop_kind;
        outline->origin_x=x;
        outline->origin_y=origin[1];
        outline->origin_z=z;
        outline->acquired_ms=now;
    }
    double elapsed=now-outline->acquired_ms;
    outline->opacity=elapsed<2000.0?qlcg_preview_breath(elapsed):0.0f;
}

static void draw_mask(GLuint program,const TerrainRenderer *tr,const TerrainVisualFrame *frame,
                      const TerrainToolHit *aim,const TerrainOutlineMesh *mesh,const float relative_mvp[16]) {
    bool batch=mesh->indices==GL_UNSIGNED_INT;
    bool plant=aim->kind==AIM_HIT_PLANT;
    const float *origin=aim->model_origin;
    glUseProgram(program);
    glUniformMatrix4fv(qlcg_gl_uniform(program,"uMVP"),1,GL_FALSE,batch?relative_mvp:frame->vp);
    glUniform4f(qlcg_gl_uniform(program,"uAimTarget"),origin[0],origin[1],origin[2],mesh->indices?1.0f:2.0f);
    glUniform1f(qlcg_gl_uniform(program,"uTime"),frame->time);
    if (batch) {
        glUniform3fv(qlcg_gl_uniform(program,"uCamPos"),1,frame->camera);
        glUniform1f(qlcg_gl_uniform(program,"uHeight"),mesh->height);
        glUniform1f(qlcg_gl_uniform(program,"uShrub"),plant && mesh->category==PLANT_CAT_GUAN);
        glUniform1f(qlcg_gl_uniform(program,"uGrass"),plant && mesh->category==PLANT_CAT_CAO);
        glUniform1f(qlcg_gl_uniform(program,"uEnable"),plant && frame->settings->natural_physics);
    } else {
        float wind=mesh->indices?fmaxf(tr->wind_strength,frame->weather.wind):0.0f;
        glUniform1i(qlcg_gl_uniform(program,"uBuildingSurfaces"),mesh->indices?0:1);
        glUniform1f(qlcg_gl_uniform(program,"uWind"),wind);
    }
    glBindVertexArray(mesh->vao);
    if (mesh->indices)
        glDrawElementsInstanced(GL_TRIANGLES,mesh->count,mesh->indices,0,mesh->instances);
    else glDrawArrays(GL_TRIANGLES,0,mesh->count);
}

enum { ROUTE_SIDES=12, ROUTE_CAP_RINGS=3, ROUTE_RINGS=2+2*ROUTE_CAP_RINGS };

static void route_ring(float ring[ROUTE_SIDES][3],const float point[3],float dx,float dz,
                       float radius,float height,int cap) {
    float arc=(float)cap*QLCG_PI/(2*ROUTE_CAP_RINGS);
    float advance=radius*sinf(arc),side=radius*cosf(arc);
    for (int i=0;i<ROUTE_SIDES;i++) {
        float angle=2*QLCG_PI*i/ROUTE_SIDES;
        float vertical=sinf(angle);
        float across=cosf(angle);
        float offset=side*across,forward=advance*fabsf(across);
        ring[i][0]=point[0]+forward*dx+offset*dz;
        ring[i][1]=point[1]+height*(.42f+vertical*(vertical>0?.58f:.42f));
        ring[i][2]=point[2]+forward*dz-offset*dx;
    }
}

static void upload_route(struct TerrainOutline *outline,const TerrainRenderer *tr,const MacroWorld *world,
                         const CaveRoute *route) {
    if (outline->route_world==world && outline->route_x==tr->anchor_x && outline->route_z==tr->anchor_z &&
        outline->route_geometry.count==route->count && outline->route_geometry.width_q==route->width_q &&
        outline->route_geometry.height_q==route->height_q &&
        !memcmp(outline->route_geometry.points,route->points,route->count*sizeof(CavePoint))) return;
    if (!outline->route_vao) {
        glGenVertexArrays(1,&outline->route_vao);
        glGenBuffers(1,&outline->route_vbo);
        glBindVertexArray(outline->route_vao);
        glBindBuffer(GL_ARRAY_BUFFER,outline->route_vbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,0,NULL);
    }
    float vertices[(CAVE_ROUTE_POINTS-1)*(ROUTE_RINGS-1)*ROUTE_SIDES*6][3];
    int count=0;
    for (int i=1;i<route->count;i++) {
        CavePoint a=route->points[i-1],b=route->points[i];
        float dx=b.x-a.x,dz=b.z-a.z,length=hypotf(dx,dz);
        if (!isfinite(length) || length<.1f) continue;
        double x=(double)a.x-tr->anchor_x;
        if (!qlcg_world_flat(world) && world->circumference>0.0f) x=remainder(x,world->circumference);
        float pa[]={(float)x,a.y,(float)((double)a.z-tr->anchor_z)};
        float pb[]={(float)(x+dx),b.y,(float)((double)b.z-tr->anchor_z)};
        float ring[ROUTE_RINGS][ROUTE_SIDES][3];
        float radius=route->width_q*.125f,height=route->height_q*.25f;
        for (int k=0;k<ROUTE_RINGS;k++) {
            bool start=k<=ROUTE_CAP_RINGS;
            int offset=start?k-ROUTE_CAP_RINGS:k-ROUTE_CAP_RINGS-1;
            route_ring(ring[k],start?pa:pb,dx/length,dz/length,radius,height,offset);
        }
        for (int k=1;k<ROUTE_RINGS;k++) for (int j=0;j<ROUTE_SIDES;j++) {
            int next=(j+1)%ROUTE_SIDES;
            const float *corners[]={ring[k-1][j],ring[k-1][next],ring[k][j],
                                    ring[k][j],ring[k-1][next],ring[k][next]};
            for (int v=0;v<6;v++) memcpy(vertices[count++],corners[v],sizeof(vertices[0]));
        }
    }
    glBindBuffer(GL_ARRAY_BUFFER,outline->route_vbo);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)((size_t)count*sizeof(vertices[0])),vertices,GL_DYNAMIC_DRAW);
    outline->route_size=count;
    outline->route_geometry=*route;
    outline->route_world=world;
    outline->route_x=tr->anchor_x;
    outline->route_z=tr->anchor_z;
}

bool qlcg_terrain_outline_capture(TerrainRenderer *tr,const MacroWorld *world,const TerrainVisualFrame *frame,
    const TerrainToolHit *aim,const TerrainOutlineMesh *mesh,const float relative_mvp[16],double now) {
    bool model=aim && mesh->vao;
    const CaveRoute *route=&tr->tunnel_preview;
    bool tunnel=!tr->build_camera && tr->eng_tool==ENG_TOOL_TUNNEL && tr->tunnel_preview_visible &&
        tr->tunnel_check!=CAVE_WORK_POINTS && tr->tunnel_check!=CAVE_WORK_LENGTH &&
        route->count>=2 && route->count<=CAVE_ROUTE_POINTS;
    if ((!model && !tunnel) || frame->width<=0 || frame->height<=0) {
        if (tr->outline) tr->outline->kind=AIM_HIT_NONE;
        return false;
    }
    if (!tr->outline) tr->outline=calloc(1,sizeof(*tr->outline));
    struct TerrainOutline *outline=tr->outline;
    if (!outline) return false;
    if (!outline->composite_program) outline->composite_program=qlcg_gl_compile_program(COMPOSITE_VS,COMPOSITE_FS);
    bool batch=mesh->indices==GL_UNSIGNED_INT;
    GLuint *program;
    if (model) {
        track_target(outline,tr,world,aim,now);
        program=batch?&outline->plant_program:&outline->prop_program;
        if (!*program) *program=qlcg_gl_compile_program(batch?PLANT_VS_SRC:PROP_VS_SRC,MASK_FS);
    } else {
        outline->kind=AIM_HIT_NONE;
        outline->opacity=qlcg_preview_breath(now);
        program=&outline->route_program;
        if (!*program) *program=qlcg_gl_compile_program(ROUTE_VS,ROUTE_FS);
    }
    if (!outline->composite_program || !*program) return false;
    if (!outline->quad) glGenVertexArrays(1,&outline->quad);

    GLint viewport[4];
    GLuint source=qlcg_visual_target(tr,frame,viewport);
    if (!ensure_target(outline,frame->width,frame->height,source==0)) {
        glBindFramebuffer(GL_FRAMEBUFFER,source);
        return false;
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,outline->framebuffer);
    if (model) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER,source);
        glBlitFramebuffer(viewport[0],viewport[1],viewport[0]+frame->width,viewport[1]+frame->height,
            0,0,frame->width,frame->height,GL_DEPTH_BUFFER_BIT,GL_NEAREST);
    }

    GLint depth_func;
    GLboolean depth_write;
    GLboolean depth=glIsEnabled(GL_DEPTH_TEST),cull=glIsEnabled(GL_CULL_FACE),blend=glIsEnabled(GL_BLEND);
    glGetIntegerv(GL_DEPTH_FUNC,&depth_func);
    glGetBooleanv(GL_DEPTH_WRITEMASK,&depth_write);
    glViewport(0,0,frame->width,frame->height);
    glClearColor(0,0,0,1);
    glClear(GL_COLOR_BUFFER_BIT);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    if (model) {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        if (!mesh->indices) glEnable(GL_CULL_FACE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        /* 补偿多采样深度的像素偏移 */
        glPolygonOffset(tr->msaa_active?-1.0f:0.0f,-2.0f);
        draw_mask(*program,tr,frame,aim,mesh,relative_mvp);
        glDisable(GL_POLYGON_OFFSET_FILL);
    } else {
        glDisable(GL_DEPTH_TEST);
        upload_route(outline,tr,world,route);
        glUseProgram(*program);
        glUniformMatrix4fv(qlcg_gl_uniform(*program,"uMVP"),1,GL_FALSE,frame->vp);
        glBindVertexArray(outline->route_vao);
        glDrawArrays(GL_TRIANGLES,0,outline->route_size);
    }
    if (depth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    glDepthFunc((GLenum)depth_func);
    glDepthMask(depth_write);
    if (cull) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
    if (blend) glEnable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER,source);
    glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    return true;
}

void qlcg_terrain_outline_draw(TerrainRenderer *tr) {
    struct TerrainOutline *outline=tr->outline;
    GLuint p=outline->composite_program;
    GLboolean depth=glIsEnabled(GL_DEPTH_TEST),cull=glIsEnabled(GL_CULL_FACE),blend=glIsEnabled(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
    glUseProgram(p);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,outline->mask);
    glUniform1i(qlcg_gl_uniform(p,"uMask"),0);
    glUniform2f(qlcg_gl_uniform(p,"uTexel"),1.0f/outline->width,1.0f/outline->height);
    glUniform1f(qlcg_gl_uniform(p,"uOpacity"),outline->opacity);
    glBindVertexArray(outline->quad);
    glDrawArrays(GL_TRIANGLES,0,3);
    glBindVertexArray(0);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    if (depth) glEnable(GL_DEPTH_TEST);
    if (cull) glEnable(GL_CULL_FACE);
    if (!blend) glDisable(GL_BLEND);
}

void qlcg_terrain_outline_free(TerrainRenderer *tr) {
    struct TerrainOutline *outline=tr->outline;
    if (!outline) return;
    free_target(outline);
    qlcg_gl_delete_vertex_arrays(1,&outline->quad);
    qlcg_gl_delete_vertex_arrays(1,&outline->route_vao);
    qlcg_gl_delete_buffers(1,&outline->route_vbo);
    qlcg_gl_delete_program(outline->prop_program);
    qlcg_gl_delete_program(outline->plant_program);
    qlcg_gl_delete_program(outline->composite_program);
    qlcg_gl_delete_program(outline->route_program);
    free(outline);
    tr->outline=NULL;
}
