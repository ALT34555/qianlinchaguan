static int pane_far_first(const void *a,const void *b) {
    float da=((const SortedPane *)a)->depth,db=((const SortedPane *)b)->depth;
    return (da<db)-(da>db);
}

static bool copy_glass_scene(struct TerrainSettlementCache *cache,const TerrainVisualFrame *frame,
                             int min_x,int min_y,int max_x,int max_y) {
    int w=frame->width,h=frame->height;
    if(w<=0 || h<=0 || w>qlcg_gl_caps.max_texture || h>qlcg_gl_caps.max_texture) return false;
    GLint draw,read;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
    if(!cache->glass_scene_fbo) {
        glGenFramebuffers(1,&cache->glass_scene_fbo);
        glGenTextures(1,&cache->glass_scene_tex);
    }
    glActiveTexture(GL_TEXTURE0+3);glBindTexture(GL_TEXTURE_2D,cache->glass_scene_tex);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,cache->glass_scene_fbo);
    if(cache->glass_scene_width!=w || cache->glass_scene_height!=h) {
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,cache->glass_scene_tex,0);
        if(glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE) {
            cache->glass_scene_width=w;cache->glass_scene_height=h;
        } else {
            cache->glass_scene_width=cache->glass_scene_height=0;
        }
    }
    bool ready=cache->glass_scene_width==w && cache->glass_scene_height==h;
    if(ready) {
        int x=frame->viewport[0],y=frame->viewport[1];
        GLboolean scissor=glIsEnabled(GL_SCISSOR_TEST);
        if(scissor) glDisable(GL_SCISSOR_TEST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)draw);
        glBlitFramebuffer(x+min_x,y+min_y,x+max_x,y+max_y,min_x,min_y,max_x,max_y,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        if(scissor) glEnable(GL_SCISSOR_TEST);
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)read);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,(GLuint)draw);
    glActiveTexture(GL_TEXTURE0);
    return ready;
}

void qlcg_terrain_settlement_glass(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *world,
                                  const TerrainVisualFrame *frame,const TerrainFrustum *frustum,
                                  const float forward[3],const float fog_color[3]) {
    struct TerrainSettlementCache *cache=tr->settlements;
    if(!cache || !reg->stream) return;
    size_t count=0;
    for(int i=0;i<cache->count;i++) {
        const SettlementChunk *gpu=current_chunk(tr,reg,world,cache->slots[i]);
        if(!gpu || !gpu->pane_count || !qlcg_frustum_bounds(frustum,&gpu->pane_bounds)) continue;
        for(size_t j=0;j<gpu->pane_count;j++) {
            const SettlementPane *pane=gpu->panes+j;
            const float *p=pane->center;
            if(!qlcg_frustum_sphere(frustum,p[0],p[1],p[2],pane->radius)) continue;
            if(!frame->underwater && (gpu->pane_vertices[pane->first].surface_kind&SURFACE_KIND_MASK)==SURFACE_WINDOW_PANE) {
                float dx=p[0]-frame->camera[0],dy=p[1]-frame->camera[1],dz=p[2]-frame->camera[2];
                if(sqrtf(dx*dx+dy*dy+dz*dz)-pane->radius>=frame->fog[1]) continue;
            }
            if(count==cache->pane_capacity) {
                size_t cap=count?count*2:16;
                if(cap>INT_MAX/6 || cap>SIZE_MAX/(6*sizeof(SettlementVertex))) return;
                SortedPane *sorted=realloc(cache->sorted_panes,cap*sizeof(*sorted));
                if(!sorted) return;
                cache->sorted_panes=sorted;
                SettlementVertex *stream=realloc(cache->pane_stream,cap*6*sizeof(*stream));
                if(!stream) return;
                cache->pane_stream=stream;cache->pane_capacity=cap;
            }
            cache->sorted_panes[count++]=(SortedPane){gpu->pane_vertices+pane->first,pane->count,qlcg_dot3(p,forward)};
        }
    }
    if(!count) return;
    if(!cache->glass_vao) setup_settlement_vertex_array(&cache->glass_vao,&cache->glass_vbo);
    if(count>1) qsort(cache->sorted_panes,count,sizeof(*cache->sorted_panes),pane_far_first);
    size_t vertices=0;
    bool refractive=false,full_blit=false;
    float fmin_x=(float)frame->width,fmin_y=(float)frame->height,fmax_x=0.f,fmax_y=0.f;
    const float *vp=frame->vp;
    bool track_refraction=frame->enhanced && !tr->reflection_pass;
    for(size_t i=0;i<count;i++) {
        const SortedPane *pane=cache->sorted_panes+i;
        int material=pane->vertices[0].material-1;
        bool is_refractive=material==QLCG_BMAT_GLASS || material==QLCG_BMAT_WATER;
        if(is_refractive) {
            refractive=true;
            if(track_refraction && !full_blit) {
                for(int k=0;k<pane->count;k++) {
                    const SettlementVertex *v=pane->vertices+k;
                    float px=v->p[0],py=v->p[1],pz=v->p[2];
                    float cw=vp[3]*px+vp[7]*py+vp[11]*pz+vp[15];
                    if(cw<=1e-4f) {full_blit=true;break;}
                    float cx=vp[0]*px+vp[4]*py+vp[8]*pz+vp[12];
                    float cy=vp[1]*px+vp[5]*py+vp[9]*pz+vp[13];
                    float sx=(cx/cw*.5f+.5f)*(float)frame->width;
                    float sy=(cy/cw*.5f+.5f)*(float)frame->height;
                    fmin_x=fminf(fmin_x,sx);fmax_x=fmaxf(fmax_x,sx);
                    fmin_y=fminf(fmin_y,sy);fmax_y=fmaxf(fmax_y,sy);
                }
            }
        }
        memcpy(cache->pane_stream+vertices,pane->vertices,(size_t)pane->count*sizeof(SettlementVertex));
        vertices+=(size_t)pane->count;
    }
    GLuint program=qlcg_terrain_bind_settlement_program(tr,frame,fog_color);
    GLint blend_location=qlcg_gl_uniform(program,"uSurfaceBlend"),surface_location=qlcg_gl_uniform(program,"uBuildingSurfaces");
    glUniform1i(blend_location,1);
    glUniform1i(surface_location,1);
    glUniform1f(qlcg_gl_uniform(program,"uWind"),0);
    GLint refraction=qlcg_gl_uniform(program,"uSurfaceRefraction");
    if(track_refraction && refractive) {
        int bx0=0,by0=0,bx1=frame->width,by1=frame->height;
        if(!full_blit) {
            float row0=sqrtf(vp[0]*vp[0]+vp[4]*vp[4]+vp[8]*vp[8]);
            float row1=sqrtf(vp[1]*vp[1]+vp[5]*vp[5]+vp[9]*vp[9]);
            int pad_x=(int)ceilf(0.026f*row0*(float)frame->width)+3;
            int pad_y=(int)ceilf(0.026f*row1*(float)frame->height)+3;
            bx0=qlcg_clampi((int)floorf(fmin_x)-pad_x,0,frame->width);
            bx1=qlcg_clampi((int)ceilf(fmax_x)+pad_x,0,frame->width);
            by0=qlcg_clampi((int)floorf(fmin_y)-pad_y,0,frame->height);
            by1=qlcg_clampi((int)ceilf(fmax_y)+pad_y,0,frame->height);
        }
        if(bx0<bx1 && by0<by1 && copy_glass_scene(cache,frame,bx0,by0,bx1,by1)) {
            glUniform1i(refraction,1);
            glUniform4f(qlcg_gl_uniform(program,"uSurfaceSceneViewport"),(float)frame->viewport[0],(float)frame->viewport[1],
                (float)frame->width,(float)frame->height);
        }
    }
    glBindVertexArray(cache->glass_vao);glBindBuffer(GL_ARRAY_BUFFER,cache->glass_vbo);
    glBufferData(GL_ARRAY_BUFFER,(GLsizeiptr)(vertices*sizeof(SettlementVertex)),cache->pane_stream,GL_STREAM_DRAW);
    GLboolean cull=glIsEnabled(GL_CULL_FACE),blend=glIsEnabled(GL_BLEND);
    glEnable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glDisable(GL_CULL_FACE);glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ZERO,GL_ONE);
    glDrawArrays(GL_TRIANGLES,0,(GLsizei)vertices);
    glUniform1i(surface_location,0);
    glUniform1i(blend_location,0);
    glUniform1i(refraction,0);
    glDepthMask(GL_TRUE);
    if(cull) glEnable(GL_CULL_FACE);
    if(!blend) glDisable(GL_BLEND);
    if(!frame->paint) glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
}
