#include "terrain_tools.h"
#include "terrain_dolls.h"
#include "systems/dolls/doll_life.h"
#include "terrain_settlement.h"
#include "core/math_util.h"
#include "systems/inventory/inventory.h"
#include "systems/world/model/lp_builder.h"
#include "systems/world/model/rock_material.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

typedef struct { float x, y; } ToolPoint;
typedef struct { float position[3], color[3]; } ToolVertex;
typedef struct { float x,y,z,scale,c,s,tilt; } ToolTransform;
typedef struct {
    ToolVertex vertices[4096];
    int count;
    ToolTransform transform;
    float grip[3];
} ToolMesh;

static const float oak[3] = {.44f, .24f, .13f};
static const float leather[3] = {.26f, .13f, .082f};
static const float brass[3] = {.76f, .55f, .26f};
static const float iron[3] = {.48f, .53f, .54f};
static const float edge[3] = {.74f, .79f, .81f};
static LpGeometry held_torch;


static void tool_pose(ToolMesh *mesh, float x, float y, float z, float scale, float roll, float tilt) {
    memset(mesh->grip,0,sizeof(mesh->grip));
    mesh->transform=(ToolTransform){x,y,z,scale,cosf(roll),sinf(roll),tilt};
}

static void tool_transform_point(const ToolTransform *pose,ToolPoint p,float depth,float out[3]) {
    float x=pose->c*p.x-pose->s*p.y;
    float y=pose->s*p.x+pose->c*p.y;
    out[0]=pose->x+pose->scale*x;
    out[1]=pose->y+pose->scale*(y-depth*.25f);
    out[2]=pose->z+pose->scale*(depth+pose->tilt*y+x*.19f);
}

static void tool_vertex(ToolMesh *mesh, ToolPoint p, float depth, const float color[3], float shade) {
    if (mesh->count == (int)(sizeof(mesh->vertices)/sizeof(mesh->vertices[0]))) return;
    ToolVertex *v = mesh->vertices + mesh->count++;
    p.x-=mesh->grip[0]; p.y-=mesh->grip[1];
    tool_transform_point(&mesh->transform,p,depth-mesh->grip[2],v->position);
    for (int i = 0; i < 3; ++i) v->color[i] = color[i]*shade;
}

static void tool_prism(ToolMesh *mesh, const ToolPoint *points, int count, float z, float width,
                       const float color[3]) {
    float front = z + width*.5f, back = z - width*.5f;
    for (int i = 1; i+1 < count; ++i) {
        tool_vertex(mesh, points[0], front, color, 1.0f);
        tool_vertex(mesh, points[i], front, color, 1.0f);
        tool_vertex(mesh, points[i+1], front, color, 1.0f);
        tool_vertex(mesh, points[0], back, color, .67f);
        tool_vertex(mesh, points[i+1], back, color, .67f);
        tool_vertex(mesh, points[i], back, color, .67f);
    }
    for (int i = 0; i < count; ++i) {
        ToolPoint a = points[i], b = points[(i+1)%count];
        float shade = b.y > a.y ? .77f : .63f;
        tool_vertex(mesh, a, front, color, shade); tool_vertex(mesh, b, front, color, shade);
        tool_vertex(mesh, a, back, color, shade); tool_vertex(mesh, a, back, color, shade);
        tool_vertex(mesh, b, front, color, shade); tool_vertex(mesh, b, back, color, shade);
    }
}

static void tool_box(ToolMesh *mesh, float x, float y, float z, float width, float height, float depth,
                     const float color[3]) {
    float a = width*.5f, b = height*.5f;
    const ToolPoint points[] = {{x-a,y-b},{x+a,y-b},{x+a,y+b},{x-a,y+b}};
    tool_prism(mesh, points, 4, z, depth, color);
}

static void tool_blade(ToolMesh *mesh, InventoryItem item) {
    float tip = item == INV_ITEM_LONGSWORD ? .96f : item == INV_ITEM_SHORTSWORD ? .62f : .35f;
    float half = item == INV_ITEM_KNIFE ? .043f : .052f;
    float guard = item == INV_ITEM_KNIFE ? .13f : .24f;
    const ToolPoint blade[] = {{-half,.11f},{half,.11f},{half*.78f,tip-.10f},{0,tip},{-half*.78f,tip-.10f}};
    const ToolPoint bevel[] = {{-half,.11f},{0,.11f},{0,tip},{-half*.78f,tip-.10f}};
    tool_prism(mesh, blade, 5, 0, .023f, iron);
    tool_prism(mesh, bevel, 4, .0125f, .002f, edge);
    tool_box(mesh, 0, .105f, 0, guard, .045f, .060f, brass);
    tool_box(mesh, 0,-.027f, 0, .070f, .228f, .062f, leather);
    tool_box(mesh, 0,-.149f, 0, .086f, .045f, .079f, brass);
    for (int i = 0; i < 4; ++i)
        tool_box(mesh, 0, -.105f + i*.045f, .032f, .066f, .012f, .004f, oak);
}

static void tool_sickle(ToolMesh *mesh) {
    const ToolPoint arc[][2] = {
        {{-.047f,.365f},{.044f,.355f}}, {{-.022f,.49f},{.064f,.456f}},
        {{.078f,.585f},{.125f,.518f}}, {{.209f,.60f},{.205f,.532f}},
        {{.326f,.544f},{.295f,.496f}}, {{.38f,.438f},{.346f,.426f}},
        {{.366f,.34f},{.366f,.34f}}
    };
    for (int i = 0; i < 6; ++i) {
        ToolPoint in0 = arc[i][1], in1 = arc[i+1][1];
        ToolPoint out0 = arc[i][0], out1 = arc[i+1][0];
        const ToolPoint strip[] = {out0, out1, in1, in0};
        const ToolPoint bevel[] = {{out0.x*.27f+in0.x*.73f, out0.y*.27f+in0.y*.73f},
                                    {out1.x*.27f+in1.x*.73f, out1.y*.27f+in1.y*.73f}, in1, in0};
        tool_prism(mesh, strip, 4, 0, .027f, iron);
        tool_prism(mesh, bevel, 4, .014f, .003f, edge);
    }
}

static void tool_ore(ToolMesh *mesh,InventoryItem item) {
    const RockGeometry *rock=qlcg_rock_geometry(ROCK_ORE_ARCH_BASE+item-INV_ITEM_COAL,ROCK_FORM_OUTCROP,0,1);
    if (!rock) return;
    for (int i=0;i<rock->index_count;i++) {
        size_t index=3u*rock->indices[i];
        const float *p=rock->positions+index,*n=rock->normals+index;
        const unsigned char *rgb=rock->colors+index;
        float color[]={rgb[0]/255.0f,rgb[1]/255.0f,rgb[2]/255.0f};
        ToolPoint points={.17f*(.866f*p[0]+.5f*p[2]),.012f+.22f*p[1]};
        float depth=.17f*(.866f*p[2]-.5f*p[0]);
        float shade=.74f+.29f*fmaxf(0, -.29f*n[0]+.87f*n[1]+.39f*n[2]);
        tool_vertex(mesh,points,depth,color,shade);
    }
}

static void tool_torch(ToolMesh *mesh) {
    if (!held_torch.positions) qlcg_terrain_torch_build_geometry(&held_torch);
    for (int i=0;i<held_torch.index_count;i++) {
        size_t index=3u*held_torch.indices[i];
        const float *p=held_torch.positions+index,*n=held_torch.normals+index;
        const unsigned char *rgb=held_torch.colors+index;
        float color[]={rgb[0]/255.f,rgb[1]/255.f,rgb[2]/255.f};
        float shade=.72f+.28f*fmaxf(0,.35f*n[0]+.65f*n[1]+.68f*n[2]);
        tool_vertex(mesh,(ToolPoint){p[0],p[1]},p[2],color,shade);
    }
}

static void builtin_model(ToolMesh *mesh, InventoryItem item) {
    if (item==INV_ITEM_TORCH) {
        tool_torch(mesh);
        return;
    }
    if (item>=INV_ITEM_COAL && item<=INV_ITEM_IRON_ORE) {
        tool_ore(mesh,item);
        return;
    }
    if (item==INV_ITEM_MACHETE) {
        const ToolPoint blade[]={{-.045f,.10f},{.045f,.10f},{.116f,.57f},{.100f,.73f},{-.045f,.65f}};
        const ToolPoint bevel[]={{.022f,.11f},{.045f,.10f},{.116f,.57f},{.100f,.73f},{.079f,.58f}};
        tool_prism(mesh,blade,5,0,.029f,iron);
        tool_prism(mesh,bevel,5,.016f,.003f,edge);
        tool_box(mesh,0,-.025f,0,.069f,.25f,.060f,leather);
        tool_box(mesh,0,.103f,0,.12f,.029f,.070f,brass);
        return;
    }
    if (item==INV_ITEM_SPEAR || item==INV_ITEM_HALBERD) {
        const ToolPoint tip[]={{-.020f,.99f},{-.062f,1.13f},{0,1.41f},{.062f,1.13f},{.020f,.99f}};
        const ToolPoint bevel[]={{0,1.03f},{0,1.41f},{.062f,1.13f},{.020f,.99f}};
        tool_box(mesh,0,.17f,0,.042f,1.76f,.042f,oak);
        tool_box(mesh,0,1.01f,0,.058f,.14f,.058f,brass);
        tool_prism(mesh,tip,5,0,.036f,iron);
        tool_prism(mesh,bevel,4,.019f,.003f,edge);
        if (item==INV_ITEM_HALBERD) {
            const ToolPoint blade[]={{0,.83f},{.136f,.88f},{.212f,1.02f},{.175f,1.17f},{.094f,1.02f},{0,.99f}};
            const ToolPoint hook[]={{0,1.04f},{-.145f,1.14f},{-.088f,1.01f},{0,.96f}};
            tool_prism(mesh,blade,6,0,.03f,edge);tool_prism(mesh,hook,4,0,.027f,iron);
        }
        return;
    }
    if (item == INV_ITEM_NONE) {
        static const float skin[3]={.65f,.43f,.30f};
        const ToolPoint fist[]={{-.098f,-.12f},{.092f,-.12f},{.115f,.078f},
                                {.069f,.15f},{-.059f,.155f},{-.102f,.10f}};
        tool_box(mesh,0,-.18f,0,.145f,.21f,.135f,skin);
        tool_prism(mesh,fist,6,.025f,.16f,skin);
        return;
    }
    if (item == INV_ITEM_FLAG) {
        static const float cloth[3]={.67f,.16f,.105f}, border[3]={.77f,.57f,.27f};
        const ToolPoint fly[]={{.018f,.83f},{.53f,.81f},{.46f,.67f},{.54f,.50f},{.018f,.53f}};
        tool_box(mesh,0,.32f,0,.036f,1.18f,.035f,oak);
        tool_box(mesh,0,-.063f,0,.047f,.158f,.046f,leather);
        tool_prism(mesh,fly,5,.004f,.012f,cloth);
        tool_box(mesh,.033f,.68f,.009f,.035f,.34f,.014f,border);
        return;
    }
    if (item==INV_ITEM_SOIL || item==INV_ITEM_WOOD) {
        tool_box(mesh,0,.10f,0,.26f,.21f,.23f,item==INV_ITEM_SOIL?leather:oak);
        return;
    }
    if (item == INV_ITEM_STONE) {
        const ToolPoint stone[]={{-.132f,.013f},{.093f,.006f},{.164f,.121f},
                                 {.105f,.237f},{-.045f,.263f},{-.159f,.158f}};
        tool_prism(mesh,stone,6,0,.15f,iron);
        return;
    }
    if (item == INV_ITEM_FIBER) {
        static const float fiber[3]={.71f,.59f,.34f};
        for (int i=0;i<5;i++) {
            float x=(i-2)*.045f, y=.40f+(i%3)*.034f;
            const ToolPoint strand[]={{x*.46f-.014f,-.061f},{x*.46f+.012f,-.061f},
                                      {x+.018f,y},{x-.008f,y}};
            tool_prism(mesh,strand,4,.005f*(i%2),.021f,fiber);
        }
        tool_box(mesh,0,.124f,.025f,.137f,.047f,.054f,leather);
        return;
    }
    if (item == INV_ITEM_SAPLING) {
        static const float leaf[3] = {.35f, .53f, .20f};
        const ToolPoint left[] = {{0,.23f},{-.12f,.25f},{-.18f,.39f},{-.064f,.38f}};
        const ToolPoint right[] = {{0,.34f},{.065f,.46f},{.16f,.49f},{.111f,.365f}};
        const ToolPoint tip[] = {{-.038f,.43f},{-.055f,.536f},{.017f,.61f},{.055f,.517f}};
        tool_box(mesh, 0, .22f, 0, .038f, .56f, .035f, oak);
        tool_box(mesh, 0,-.078f, 0, .12f, .12f, .11f, leather);
        tool_prism(mesh, left, 4, 0, .019f, leaf);
        tool_prism(mesh, right, 4, .022f, .021f, leaf);
        tool_prism(mesh, tip, 4, -.009f, .018f, leaf);
        return;
    }
    if (item >= INV_ITEM_LONGSWORD && item <= INV_ITEM_KNIFE) {
        tool_blade(mesh, item);
        return;
    }
    if (item < INV_ITEM_HOE || item > INV_ITEM_SICKLE) {
        const InventoryItemInfo *info=inventory_item_info(item);
        if (!info) return;
        float width=info->category==INV_CATEGORY_PACKS ? .34f : .245f;
        float height=info->category==INV_CATEGORY_PACKS ? .44f : .29f;
        float depth=info->category==INV_CATEGORY_PACKS ? .19f : .13f;
        const float *material=info->category==INV_CATEGORY_ACCESSORIES ? iron : leather;
        const ToolPoint parcel[]={{-width*.5f,0},{width*.5f,0},{width*.54f,height*.65f},
                                  {width*.34f,height},{-width*.34f,height},{-width*.54f,height*.65f}};
        tool_prism(mesh,parcel,6,0,depth,material);
        tool_box(mesh,0,height*.54f,depth*.51f,width,.043f,.014f,oak);
        tool_box(mesh,0,height*.54f,depth*.56f,.062f,.055f,.021f,brass);
        return;
    }
    float shaft = item == INV_ITEM_SICKLE ? .39f : item == INV_ITEM_AXE ? .60f : .79f;
    tool_box(mesh, 0, (shaft-.21f)*.5f, 0, .043f, shaft+.21f, .043f, oak);
    tool_box(mesh, 0,-.12f, 0, .051f, .16f, .051f, leather);
    tool_box(mesh, 0, shaft-.015f, 0, .058f, .081f, .054f, iron);
    switch (item) {
    case INV_ITEM_HOE: {
        const ToolPoint hoe[] = {{-.027f,.83f},{.088f,.82f},{.286f,.665f},{.236f,.618f},{.052f,.721f}};
        tool_prism(mesh, hoe, 5, 0, .055f, iron);
        const ToolPoint lip[] = {{.236f,.618f},{.286f,.665f},{.252f,.68f},{.208f,.64f}};
        tool_prism(mesh, lip, 4, .024f, .009f, edge);
        break;
    }
    case INV_ITEM_SHOVEL: {
        const ToolPoint spade[] = {{-.135f,.765f},{.135f,.765f},{.13f,.925f},
                                    {.074f,1.024f},{0,1.071f},{-.074f,1.024f},{-.13f,.925f}};
        tool_prism(mesh, spade, 7, 0, .041f, iron);
        const ToolPoint rib[] = {{-.027f,.767f},{.027f,.767f},{0,1.026f}};
        tool_prism(mesh, rib, 3, .026f, .011f, edge);
        break;
    }
    case INV_ITEM_AXE: {
        const ToolPoint axe[] = {{-.043f,.536f},{.105f,.512f},{.235f,.469f},
                                  {.294f,.577f},{.268f,.714f},{.095f,.665f},{-.043f,.637f}};
        tool_prism(mesh, axe, 7, 0, .066f, iron);
        const ToolPoint bevel[] = {{.235f,.469f},{.294f,.577f},{.268f,.714f},
                                   {.232f,.703f},{.253f,.579f},{.201f,.48f}};
        tool_prism(mesh, bevel, 6, .033f, .006f, edge);
        break;
    }
    case INV_ITEM_PICKAXE: {
        const ToolPoint pick[] = {{-.311f,.671f},{-.137f,.798f},{0,.837f},
                                   {.159f,.79f},{.324f,.636f},{.142f,.711f},{0,.765f},{-.136f,.728f}};
        tool_prism(mesh, pick, 8, 0, .054f, iron);
        break;
    }
    case INV_ITEM_SICKLE: tool_sickle(mesh); break;
    default: break;
    }
}

static void tool_model(ToolMesh *mesh, InventoryItem item) {
    const InventoryItemInfo *d=inventory_item_info(item);
    if (!d) { builtin_model(mesh,INV_ITEM_NONE); return; }
    memcpy(mesh->grip,d->model.grip,sizeof(mesh->grip));
    if (!d->model.box_count) {
        builtin_model(mesh,d->model.base);
        return;
    }
    for (unsigned i=0;i<d->model.box_count;i++) {
        const InventoryModelBox *b=d->model.boxes+i;
        tool_box(mesh,b->center[0],b->center[1],b->center[2],b->size[0],b->size[1],b->size[2],b->color);
    }
}

static void tool_belt(ToolMesh *mesh, const Inventory *inv, float x_limit, float y_limit) {
    float x = fminf(.48f, x_limit*.66f), y = -y_limit*.71f;
    tool_pose(mesh, 0, y, -1.10f, 1, 0, 0);
    tool_box(mesh, 0, 0, 0, x*2, .077f, .037f, leather);
    tool_box(mesh, 0, .032f, .022f, x*2, .008f, .012f, oak);
    tool_box(mesh, 0,-.032f, .022f, x*2, .008f, .012f, oak);
    tool_box(mesh, 0, 0, .037f, .128f, .092f, .035f, brass);
    tool_box(mesh, 0, 0, .059f, .081f, .049f, .014f, leather);
    tool_box(mesh, 0, 0, .069f, .069f, .010f, .010f, brass);
    float hook = -x*.71f;
    tool_pose(mesh, hook, y-.053f, -1.04f, 1, 0, 0);
    tool_box(mesh, -.029f, 0, 0, .015f, .087f, .024f, brass);
    tool_box(mesh, .029f, 0, 0, .015f, .087f, .024f, brass);
    tool_box(mesh, 0, -.038f, 0, .066f, .015f, .024f, brass);
    tool_pose(mesh, hook, y-.083f, -1.02f, .39f, -1.87f, -.18f);
    InventoryItem suspended=inventory_equipped(inv,INV_SLOT_TOOL_1);
    if (suspended) tool_model(mesh,suspended);
}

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
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ToolVertex), (const void *)offsetof(ToolVertex, position));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ToolVertex), (const void *)offsetof(ToolVertex, color));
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
    const ToolPoint tip={-grip[0],.99f-grip[1]};
    if(torch->foreground) {
        HandPose hand;
        if(!hand_pose(tr,&w->inventory,0,torch->now,1.10f/proj[0],1.10f/proj[5],&hand)) return;
        ToolTransform pose={hand.x,hand.y,hand.z,hand.scale,cosf(hand.roll),sinf(hand.roll),hand.tilt};
        tool_transform_point(&pose,tip,-grip[2],torch->view_origin);
        torch->view_origin[1]-=.018f;
        torch->height=.76f*hand.scale;
        for(int i=0;i<3;i++)
            torch->origin[i]=eye[i]+right[i]*torch->view_origin[0]+up[i]*torch->view_origin[1]
                -forward[i]*torch->view_origin[2];
    } else {
        float wrist[3],scale;
        if(!qlcg_terrain_avatar_hand_pose(tr,reg,w,s,torch->now,wrist,&scale)) return;
        ToolTransform pose={.scale=.70f*scale,.c=cosf(.20f),.s=sinf(.20f)};
        tool_transform_point(&pose,tip,-grip[2],torch->origin);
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

static void draw_tool_mesh(TerrainRenderer *tr,const ToolMesh *mesh,const float proj[16],float daylight,bool foreground) {
    if (!mesh->count || !setup_tool_render(tr)) return;
    glUseProgram(tr->tool_program);
    glUniformMatrix4fv(qlcg_gl_uniform(tr->tool_program, "proj"), 1, GL_FALSE, proj);
    glUniform1i(qlcg_gl_uniform(tr->tool_program, "foreground"), foreground);
    glUniform1f(qlcg_gl_uniform(tr->tool_program, "light"), qlcg_clampf(daylight, .45f, 1.15f));
    glBindVertexArray(tr->tool_vao);
    glBindBuffer(GL_ARRAY_BUFFER, tr->tool_vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(mesh->count*sizeof(ToolVertex)), mesh->vertices, GL_STREAM_DRAW);
    GLboolean culled = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE);
    glDrawArrays(GL_TRIANGLES, 0, mesh->count);
    if (culled) glEnable(GL_CULL_FACE);
}

void qlcg_terrain_tools_draw(TerrainRenderer *tr, const MacroWorld *w, const float proj[16], float daylight) {
    const Inventory *inv = &w->inventory;
    bool belt = inventory_equipped(inv, INV_SLOT_LEGS) == INV_ITEM_TOOL_BELT;
    ToolMesh mesh;
    mesh.count = 0;
    float x_limit = 1.10f / proj[0], y_limit = 1.10f / proj[5];
    if (belt) tool_belt(&mesh, inv, x_limit, y_limit);
    double now = qlcg_time_ms();
    for (int i = 0; i < 2; ++i) {
        if (tr->tool_sprite_mask & (1u<<i)) continue;
        HandPose pose;
        double time=i==0 && tr->held_torch.active ? tr->held_torch.now:now;
        if (!hand_pose(tr,inv,i,time,x_limit,y_limit,&pose)) continue;
        tool_pose(&mesh,pose.x,pose.y,pose.z,pose.scale,pose.roll,pose.tilt);
        tool_model(&mesh,pose.item);
    }
    draw_tool_mesh(tr,&mesh,proj,daylight,true);
}

void qlcg_terrain_tools_world_draw(TerrainRenderer *tr,const MacroWorld *w,const float vp[16],
                                   const float wrists[2][3],float body_scale,float daylight) {
    ToolMesh mesh;
    mesh.count=0;
    float sy=sinf(tr->yaw),cy=cosf(tr->yaw);
    double now=qlcg_time_ms();
    for (int hand=0; hand<2; ++hand) {
        InventoryItem item=inventory_equipped(&w->inventory,hand ? INV_SLOT_OFF_HAND : INV_SLOT_MAIN_HAND);
        double time=hand==0 && tr->held_torch.active ? tr->held_torch.now:now;
        float swing=fmaxf(0,qlcg_terrain_hand_swing(tr,hand,time,&item));
        if (!item) continue;
        int start=mesh.count;
        tool_pose(&mesh,0,0,0,body_scale*.70f,hand ? -.20f : .20f,0);
        tool_model(&mesh,item);
        float pitch=.76f-swing*1.3f, vertical=sinf(pitch),forward=cosf(pitch);
        for (int i=start;i<mesh.count;++i)
            world_tool_point(mesh.vertices[i].position,wrists[hand],cy,sy,vertical,forward);
    }
    draw_tool_mesh(tr,&mesh,vp,daylight,false);
}

void qlcg_terrain_flags_draw(TerrainRenderer *tr,const float vp[16],const TerrainFlagPose *flags,
                             unsigned count,float daylight) {
    for (unsigned i=0;i<count;i++) {
        ToolMesh mesh;
        mesh.count=0;
        tool_pose(&mesh,0,0,0,flags[i].scale*.70f,0,0);
        tool_model(&mesh,INV_ITEM_FLAG);
        for (int vertex=0;vertex<mesh.count;vertex++)
            world_tool_point(mesh.vertices[vertex].position,flags[i].wrist,flags[i].cos_yaw,
                             flags[i].sin_yaw,.98f,.199f);
        draw_tool_mesh(tr,&mesh,vp,daylight,false);
    }
}

void qlcg_terrain_tools_free(TerrainRenderer *tr) {
    qlcg_lp_geometry_free(&held_torch);
    qlcg_gl_delete_vertex_arrays(1, &tr->tool_vao);
    qlcg_gl_delete_buffers(1, &tr->tool_vbo);
    qlcg_gl_delete_program(tr->tool_program);
    tr->tool_vao = tr->tool_vbo = tr->tool_program = 0;
}
