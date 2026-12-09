#ifndef QLCG_TERRAIN_DOLL_SCENE_H
#define QLCG_TERRAIN_DOLL_SCENE_H

#include "terrain_dolls.h"
#include "systems/dolls/doll_life.h"
#include "systems/dolls/doll_sim.h"
#include "systems/dolls/doll_watch.h"

enum { DOLL_VISIBLE_CAP=128, DOLL_CAMPS=64, DOLL_LAYOUT_CAP=DOLL_CAMPS*2,
       DOLL_SPEECH_CAP=DOLL_CAMPS*QLCG_LIFE_RESIDENTS, DOLL_IMPACT_CAP=16 };
enum { DOLL_NECK_BONE=4, DOLL_LEFT_ARM_BONE=8, DOLL_RIGHT_ARM_BONE=12 };
typedef struct {
    const TerritoryFaction *faction;
    TerrainDollRef ref;
    QlcgDollSample sample;
    QlcgDollWorkPose render_work;
    float work_blend;
    float x,y,z,distance;
    float main[3],trim[3],rotation[2];
    bool seated,broken,unconscious,cave_feet;
    uint8_t hit_capacity,hit_spent,grade,held_flags,tier;
    double posed_at;
    char name[QLCG_DOLL_FULL_NAME_BYTES];
} DollActor;
typedef struct { float distance;int index; } DollOrder;
typedef struct {
    QlcgDollWatch watch;
    QlcgDollGait gait;
    QlcgDollConversation conversation;
    uint32_t id;
    float x,z,yaw,target_x,target_z,follow_speed;
    bool valid,inside,owned,crossed_border,field_contact,tea_with_host;
} DollMotion;
typedef struct {
    DollMotion residents[QLCG_LIFE_RESIDENTS];
    uint64_t frame,serial;
    int slot;
} CampMotion;
typedef struct {
    TerrainDollRef ref;
    const QlcgDollType *type;
    QlcgDollConversation talk;
    uint64_t frame;
} CaravanSpeech;
typedef struct {
    QlcgDollCamp camp;
    const MacroWorld *owner;
    uint64_t serial, used;
    uint32_t life,surface,territory,construction,farms;
    int slot;
} DollCampLayout;
typedef struct {
    float bones[QLCG_DOLL_BONE_COUNT*16],wrists[2][3],origin[3];
    float scale,vertical,yaw[2];
    bool hand_visible;
} AvatarPose;

struct TerrainDolls {
    GLuint program,vao,vbo,ebo;
    struct { GLint mvp,sun,camera,fog_color,tint,fog,light,underwater,main_color,trim_color,actor,yaw,scale,bones,vertical; } uniforms;
    const MacroWorld *world;
    const RegionData *region;
    uint64_t revision;
    double real_seconds;
    double player_x,player_z,clock_ms;
    float roam_seconds;
    uint64_t frame;
    QlcgDollSpeech speech[DOLL_SPEECH_CAP];
    char speech_names[DOLL_SPEECH_CAP][QLCG_DOLL_FULL_NAME_BYTES];
    int speech_head,speech_count;
    uint8_t motion_index[QLCG_STREAM_CAP];
    CampMotion motion[2][DOLL_CAMPS];
    CaravanSpeech caravan_speech[DOLL_CAMPS];
    DollCampLayout layouts[DOLL_LAYOUT_CAP];
    float nearest_distance;
    int count;
    DollActor actors[DOLL_VISIBLE_CAP];
    DollActor candidates[DOLL_CAMPS*QLCG_LIFE_RESIDENTS];
    DollOrder order[DOLL_CAMPS*QLCG_LIFE_RESIDENTS];
    float poses[DOLL_VISIBLE_CAP][QLCG_DOLL_BONE_COUNT*16];
    float vp[16];
    struct DollImpact {
        double x,z,start_ms;
        float y;
        int damage,lane;
        bool broken;
    } impacts[DOLL_IMPACT_CAP];
    unsigned next_impact;
    TerrainDollRef host_ref;
    float host_main[3],host_trim[3];
    QlcgDollGait avatar_gait;
    double avatar_x,avatar_z,avatar_time;
    const MacroWorld *avatar_world;
    AvatarPose held_avatar;
};

void qlcg_terrain_dolls_prepare(TerrainRenderer *tr,const RegionData *reg,const MacroWorld *w,
                                const TerrainVisualFrame *visual);
void qlcg_terrain_doll_color(uint32_t packed,float rgb[3]);
void qlcg_terrain_doll_gaze(float bones[],float yaw);
void qlcg_terrain_doll_bone_point(const float bones[],int bone,float p[3]);
void qlcg_terrain_doll_health(DollActor *actor,const QlcgDollLifeResident *resident);

#endif
