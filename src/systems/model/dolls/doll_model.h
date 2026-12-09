#ifndef QLCG_DOLL_MODEL_H
#define QLCG_DOLL_MODEL_H

#include <stdint.h>

enum { QLCG_DOLL_BONE_COUNT = 23, QLCG_DOLL_FRAME_COUNT = 24 };
#ifndef QLCG_DOLL_CHAIR_HEIGHT
#define QLCG_DOLL_CHAIR_HEIGHT .43f
#endif
typedef enum {
    QLCG_DOLL_IDLE, QLCG_DOLL_WALK, QLCG_DOLL_WORK, QLCG_DOLL_REST, QLCG_DOLL_SLEEP, QLCG_DOLL_RUN,
    QLCG_DOLL_SIGNAL, QLCG_DOLL_SURVEY, QLCG_DOLL_GUARD, QLCG_DOLL_CRAFT,
    QLCG_DOLL_ACTION_COUNT
} QlcgDollAction;
enum { QLCG_DOLL_BAKED_ACTION_COUNT=QLCG_DOLL_SIGNAL };

typedef enum {
    QLCG_SEAT_NONE, QLCG_SEAT_CHAIR, QLCG_SEAT_GROUND
} QlcgSeatKind;

typedef enum {
    QLCG_SIT_NONE, QLCG_SIT_CHAIR_1, QLCG_SIT_CHAIR_2, QLCG_SIT_CHAIR_3,
    QLCG_SIT_CHAIR_4, QLCG_SIT_CHAIR_5, QLCG_SIT_CHAIR_6,
    QLCG_SIT_CROSS_1, QLCG_SIT_CROSS_2, QLCG_SIT_CROSS_3,
    QLCG_SIT_KNEEL_1, QLCG_SIT_KNEEL_2, QLCG_SIT_KNEEL_3,
    QLCG_SIT_CASUAL_1, QLCG_SIT_CASUAL_2, QLCG_SIT_CASUAL_3, QLCG_SIT_COUNT
} QlcgDollSeat;

typedef struct {
    const char *id, *name;
    QlcgSeatKind kind;
} QlcgDollSeatInfo;

typedef struct {
    float position[3];
    float normal[3];
    float color[3];
    float skin_weights[4];
    float cloth_shade;
    uint8_t skin_indices[4];
    uint8_t color_kind;
} QlcgDollVertex;

typedef struct {
    const char *name;
    int parent;
    float position[3];
    float inverse_bind[16];
} QlcgDollBone;

typedef struct {
    const QlcgDollVertex *vertices;
    const uint32_t *indices;
    int vertex_count;
    int index_count;
    const QlcgDollBone *bones;
    int bone_count;
    float height;
    float bounds_min[3];
    float bounds_max[3];
} QlcgDollModel;

typedef enum { QLCG_DOLL_STRIDE_NORMAL,QLCG_DOLL_STRIDE_CRAWL,QLCG_DOLL_STRIDE_TODDLE } QlcgDollStride;
typedef struct { float scale,head,legs; QlcgDollStride stride; } QlcgDollBody;

const QlcgDollModel *qlcg_doll_model(void);
float qlcg_doll_body_height(QlcgDollBody body);
void qlcg_doll_pose(QlcgDollAction action, float phase, float out[QLCG_DOLL_BONE_COUNT * 16]);
void qlcg_doll_shaped_pose(QlcgDollAction action,float phase,QlcgDollBody body,float out[QLCG_DOLL_BONE_COUNT * 16]);
void qlcg_doll_work_pose(QlcgDollAction action,float phase,QlcgDollBody body,
                         const float target[3],float blend,float out[QLCG_DOLL_BONE_COUNT * 16]);
void qlcg_doll_chair_pose(float phase,float seat_height,QlcgDollBody body,float out[QLCG_DOLL_BONE_COUNT * 16]);
const float (*qlcg_doll_chair_bounds(void))[3];
const QlcgDollSeatInfo *qlcg_doll_seat_info(QlcgDollSeat seat);
void qlcg_doll_seat_pose(QlcgDollSeat seat,float seat_height,QlcgDollBody body,float out[QLCG_DOLL_BONE_COUNT * 16]);
float qlcg_doll_seat_eye(QlcgDollSeat seat,float seat_height,QlcgDollBody body);
void qlcg_doll_gait_pose(float phase,float idle_phase,float gait,QlcgDollBody body,float out[QLCG_DOLL_BONE_COUNT * 16]);
float qlcg_doll_gait_cycle(float gait);
float qlcg_doll_action_duration(QlcgDollAction action);
const float (*qlcg_doll_action_bounds(QlcgDollAction action))[3];
const float (*qlcg_doll_stride_bounds(QlcgDollStride stride))[3];

#endif
