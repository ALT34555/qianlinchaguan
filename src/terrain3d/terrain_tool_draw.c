#include "terrain_tools.h"
#include "terrain_dolls.h"
#include "systems/dolls/doll_life.h"
#include "core/math_util.h"
#include "systems/inventory/inventory.h"
#include "systems/world/model/items/item_model.h"
#include <math.h>
#include <stddef.h>

static bool setup_tool_render(TerrainRenderer *tr) {
    if (tr->tool_program) return true;
    static const char *vertex =
        "#version 330 core\n"
        "layout(location=0) in vec3 inPosition;layout(location=1) in vec3 inColor;\n"
        "uniform mat4 proj;uniform bool foreground;out vec3 color;\n"
        "void main(){gl_Position=proj*vec4(inPosition,1.0);\n"
        "if(foreground)gl_Position.z=(gl_Position.z+gl_Position.w)*.025-gl_Position.w;color=inColor;}\n";
    static const char *fragment =
        "#version 330 core\n"
        "in vec3 color;uniform float light;layout(location=0) out vec4 frag;\n"
        "layout(location=1) out vec4 ground;\n"
        "void main(){frag=vec4(color*light,1.0);ground=vec4(0.0);}\n";
    tr->tool_program = qlcg_gl_compile_program(vertex, fragment);
    if (!tr->tool_program) return false;
    glGenVertexArrays(1, &tr->tool_vao);
    glGenBuffers(1, &tr->tool_vbo);
    glBindVertexArray(tr->tool_vao);
    glBindBuffer(GL_ARRAY_BUFFER, tr->tool_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(QlcgItemModelVertex), (const void *)offsetof(QlcgItemModelVertex, position));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(QlcgItemModelVertex), (const void *)offsetof(QlcgItemModelVertex, color));
    return true;
}

typedef struct {
    InventoryItem item;
    float x,y,z,scale,roll,tilt;
} HandPose;

static bool hand_pose(const TerrainRenderer *tr,const Inventory *inv,int hand,double now,
                      float x_limit,float y_limit,HandPose *pose) {
    InventoryItem item=inventory_equipped(inv,hand ? INV_SLOT_OFF_HAND : INV_SLOT_MAIN_HAND);
    float swing=qlcg_terrain_hand_swing(tr,hand,now,&item);
    if (!item && swing<0) return false;
    float side=hand ? -1.0f : 1.0f;
    swing=fmaxf(0,swing);
    *pose=(HandPose){item,side*x_limit*(.61f-.31f*swing),y_limit*(-.62f+.16f*swing),
                     -.92f-.45f*swing,fminf(.74f,y_limit*.78f),
                     side*(.39f+1.48f*swing),-.25f-.29f*swing};
    return true;
}

static void world_tool_point(float p[3],const float wrist[3],float cy,float sy,float vertical,float forward) {
    float x=p[0],y=p[1],z=p[2],along=forward*y-vertical*z;
    p[0]=wrist[0]+cy*x+sy*along;
    p[1]=wrist[1]+vertical*y+forward*z;
    p[2]=wrist[2]+sy*x-cy*along;
}

void qlcg_terrain_held_torch_prepare(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
    const GameSettings *s,const float proj[16],const float eye[3],const float right[3],
    const float up[3],const float forward[3]) {
    TerrainHeldTorch *torch=&tr->held_torch;
    torch->active=false;
    if(!tr->controlled_doll.id || tr->build_camera || tr->seat.pose ||
       inventory_equipped(&w->inventory,INV_SLOT_MAIN_HAND)!=INV_ITEM_TORCH) return;
    const QlcgDollLifeResident *host=qlcg_doll_resolve(w,tr->controlled_doll,NULL,NULL);
    if(host && host->combat.unconscious) return;
    torch->now=qlcg_time_ms();
    torch->foreground=!tr->external_camera;
    const float *grip=inventory_item_info(INV_ITEM_TORCH)->model.grip;
    const QlcgItemModelPoint tip={-grip[0],.99f-grip[1]};
    if(torch->foreground) {
        HandPose hand;
        if(!hand_pose(tr,&w->inventory,0,torch->now,1.10f/proj[0],1.10f/proj[5],&hand)) return;
        QlcgItemModelTransform pose={hand.x,hand.y,hand.z,hand.scale,cosf(hand.roll),sinf(hand.roll),hand.tilt};
        qlcg_item_model_point(&pose,tip,-grip[2],torch->view_origin);
        torch->view_origin[1]-=.018f;
        torch->height=.76f*hand.scale;
        for(int i=0;i<3;i++)
            torch->origin[i]=eye[i]+right[i]*torch->view_origin[0]+up[i]*torch->view_origin[1]
                -forward[i]*torch->view_origin[2];
    } else {
        float wrist[3],scale;
        if(!qlcg_terrain_avatar_hand_pose(tr,reg,w,s,torch->now,wrist,&scale)) return;
        QlcgItemModelTransform pose={.scale=.70f*scale,.c=cosf(.20f),.s=sinf(.20f)};
        qlcg_item_model_point(&pose,tip,-grip[2],torch->origin);
        float pitch=.76f-1.3f*fmaxf(0,qlcg_terrain_hand_swing(tr,0,torch->now,NULL));
        world_tool_point(torch->origin,wrist,cosf(tr->yaw),sinf(tr->yaw),sinf(pitch),cosf(pitch));
        torch->origin[1]-=.018f;
        torch->height=.40f*scale;
    }
    torch->active=true;
}

unsigned qlcg_terrain_hand_sprites(const TerrainRenderer *tr,const MacroWorld *w,
                                   float fov,float width,float height,TerrainHandSprite out[2]) {
    if (!w || width<=0 || height<=0) return 0;
    float half_tan=tanf(fov*QLCG_PI/360.0f);
    float y_limit=1.10f*half_tan,x_limit=y_limit*width/height;
    double now=qlcg_time_ms();
    unsigned mask=0;
    for (int i=0;i<2;++i) {
        HandPose pose;
        if (!hand_pose(tr,&w->inventory,i,now,x_limit,y_limit,&pose)) continue;
        const InventoryItemInfo *info=inventory_item_info(pose.item);
        if (!info || pose.item>=INV_BUILTIN_END || info->category>INV_CATEGORY_ACCESSORIES) continue;
        float up=.18f*pose.scale;
        float x=pose.x-sinf(pose.roll)*up,y=pose.y+cosf(pose.roll)*up;
        float focal=.5f*height/(half_tan*-pose.z);
        out[i]=(TerrainHandSprite){pose.item,width*.5f+x*focal,height*.5f-y*focal,
                                   .50f*pose.scale*focal,-pose.roll};
        mask|=1u<<i;
    }
    return mask;
}

static void draw_tool_mesh(TerrainRenderer *tr,const QlcgItemModelMesh *mesh,const float proj[16],float daylight,bool foreground) {
    if (!mesh->count || !setup_tool_render(tr)) return;
    glUseProgram(tr->tool_program);
    glUniformMatrix4fv(qlcg_gl_uniform(tr->tool_program, "proj"), 1, GL_FALSE, proj);
    glUniform1i(qlcg_gl_uniform(tr->tool_program, "foreground"), foreground);
    glUniform1f(qlcg_gl_uniform(tr->tool_program, "light"), qlcg_clampf(daylight, .45f, 1.15f));
    glBindVertexArray(tr->tool_vao);
    glBindBuffer(GL_ARRAY_BUFFER, tr->tool_vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(mesh->count*sizeof(QlcgItemModelVertex)), mesh->vertices, GL_STREAM_DRAW);
    GLboolean culled = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);
    glDrawArrays(GL_TRIANGLES, 0, mesh->count);
    if (culled) glEnable(GL_CULL_FACE);
}

void qlcg_terrain_tools_draw(TerrainRenderer *tr, const MacroWorld *w, const float proj[16], float daylight) {
    const Inventory *inv = &w->inventory;
    bool belt = inventory_equipped(inv, INV_SLOT_LEGS) == INV_ITEM_TOOL_BELT;
    QlcgItemModelMesh mesh;
    mesh.count = 0;
    float x_limit = 1.10f / proj[0], y_limit = 1.10f / proj[5];
    if (belt) qlcg_item_model_belt(&mesh, inventory_equipped(inv, INV_SLOT_TOOL_1), x_limit, y_limit);
    double now = qlcg_time_ms();
    for (int i = 0; i < 2; ++i) {
        if (tr->tool_sprite_mask & (1u<<i)) continue;
        HandPose pose;
        double time=i==0 && tr->held_torch.active ? tr->held_torch.now:now;
        if (!hand_pose(tr,inv,i,time,x_limit,y_limit,&pose)) continue;
        qlcg_item_model_pose(&mesh,pose.x,pose.y,pose.z,pose.scale,pose.roll,pose.tilt);
        qlcg_item_model_build(&mesh,pose.item);
    }
    draw_tool_mesh(tr,&mesh,proj,daylight,true);
}

void qlcg_terrain_tools_world_draw(TerrainRenderer *tr,const MacroWorld *w,const float vp[16],
                                   const float wrists[2][3],float body_scale,float daylight) {
    QlcgItemModelMesh mesh;
    mesh.count=0;
    float sy=sinf(tr->yaw),cy=cosf(tr->yaw);
    double now=qlcg_time_ms();
    for (int hand=0; hand<2; ++hand) {
        InventoryItem item=inventory_equipped(&w->inventory,hand ? INV_SLOT_OFF_HAND : INV_SLOT_MAIN_HAND);
        double time=hand==0 && tr->held_torch.active ? tr->held_torch.now:now;
        float swing=fmaxf(0,qlcg_terrain_hand_swing(tr,hand,time,&item));
        if (!item) continue;
        int start=mesh.count;
        qlcg_item_model_pose(&mesh,0,0,0,body_scale*.70f,hand ? -.20f : .20f,0);
        qlcg_item_model_build(&mesh,item);
        float pitch=.76f-swing*1.3f, vertical=sinf(pitch),forward=cosf(pitch);
        for (int i=start;i<mesh.count;++i)
            world_tool_point(mesh.vertices[i].position,wrists[hand],cy,sy,vertical,forward);
    }
    draw_tool_mesh(tr,&mesh,vp,daylight,false);
}

void qlcg_terrain_flags_draw(TerrainRenderer *tr,const float vp[16],const TerrainFlagPose *flags,
                             unsigned count,float daylight) {
    if (!count) return;
    QlcgItemModelMesh base,batch;
    base.count=0;
    qlcg_item_model_pose(&base,0,0,0,1,0,0);
    qlcg_item_model_build(&base,INV_ITEM_FLAG);
    batch.count=0;
    const int capacity=(int)(sizeof(batch.vertices)/sizeof(*batch.vertices));
    for (unsigned i=0;i<count;i++) {
        if (batch.count+base.count>capacity) {
            draw_tool_mesh(tr,&batch,vp,daylight,false);
            batch.count=0;
        }
        float scale=flags[i].scale*.70f;
        for (int vertex=0;vertex<base.count;vertex++) {
            QlcgItemModelVertex *v=batch.vertices+batch.count++;
            *v=base.vertices[vertex];
            for (int axis=0;axis<3;axis++) v->position[axis]*=scale;
            world_tool_point(v->position,flags[i].wrist,flags[i].cos_yaw,flags[i].sin_yaw,.98f,.199f);
        }
    }
    draw_tool_mesh(tr,&batch,vp,daylight,false);
}

void qlcg_terrain_tools_free(TerrainRenderer *tr) {
    qlcg_item_model_free();
    qlcg_gl_delete_vertex_arrays(1, &tr->tool_vao);
    qlcg_gl_delete_buffers(1, &tr->tool_vbo);
    qlcg_gl_delete_program(tr->tool_program);
    tr->tool_vao = tr->tool_vbo = tr->tool_program = 0;
}
