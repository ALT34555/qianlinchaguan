#ifndef QLCG_DOLL_STANDING_MOTION_H
#define QLCG_DOLL_STANDING_MOTION_H

#include "systems/world/model/doll_model.h"
#include <stdbool.h>

typedef enum {
    DOLL_LAB_DAILY, DOLL_LAB_IDLE, DOLL_LAB_WALK, DOLL_LAB_RUN, DOLL_LAB_UNARMED, DOLL_LAB_KICK,
    DOLL_LAB_PROFESSION
} DollLabMotion;

typedef enum { DOLL_LAB_STANDARD, DOLL_LAB_ELEGANT, DOLL_LAB_CUTE } DollLabSeries;

typedef struct {
    const char *id, *name;
    DollLabMotion motion;
    int style;
    bool once;
    DollLabSeries series;
} DollLabClip;

typedef struct {
    float bind[QLCG_DOLL_BONE_COUNT][3];
    float heel, forefoot;
} DollLabRig;

extern const DollLabClip doll_lab_clips[];
extern const int doll_lab_clip_count;

const char *doll_lab_motion_group(DollLabMotion motion);
float doll_lab_clip_duration(const DollLabClip *clip);
unsigned qlcg_doll_motion_find(const char *id);
bool qlcg_doll_motion_pose(unsigned motion,QlcgDollBody body,double seconds,float *palette);
void doll_lab_standing_pose(const DollLabClip *clip, float phase, const DollLabRig *rig, float *palette);

#endif
