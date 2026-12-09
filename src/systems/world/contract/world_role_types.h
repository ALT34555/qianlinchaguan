#ifndef QLCG_WORLD_ROLE_TYPES_H
#define QLCG_WORLD_ROLE_TYPES_H
#include <stdbool.h>
#include <stdint.h>

/* 人偶角色、声望阈值与轻家谱引用值类型 */
enum { QLCG_DOLL_NAME_BYTES=161, QLCG_DOLL_FULL_NAME_BYTES=QLCG_DOLL_NAME_BYTES,
       QLCG_DOLL_YEAR_DAYS=365, QLCG_DOLL_ADULT_YEARS=18,
       DOLL_REPUTATION_PUBLIC=7 };

typedef struct {
    uint64_t serial;
    int32_t plane_x,plane_z;
    char name[QLCG_DOLL_NAME_BYTES];
} QlcgDollClan;

typedef struct {
    uint32_t id;
    int32_t plane_x,plane_z;
} QlcgDollFamilyRef;

typedef struct {
    uint8_t influence, fame, infamy;
} QlcgDollLevels;

static inline bool qlcg_doll_family_same(QlcgDollFamilyRef a,QlcgDollFamilyRef b) {
    return a.id && a.id==b.id && a.plane_x==b.plane_x && a.plane_z==b.plane_z;
}

enum {
    DOLL_ROLE_GATHER, DOLL_ROLE_PROCESS, DOLL_ROLE_PATROL,
    DOLL_ROLE_CARAVAN_LEAD, DOLL_ROLE_CARAVAN_SCOUT, DOLL_ROLE_CARAVAN_GUARD, DOLL_ROLE_CARAVAN_CRAFT,
    DOLL_ROLE_FORAGER, DOLL_ROLE_CARPENTER, DOLL_ROLE_PRIEST, DOLL_ROLE_MASON, DOLL_ROLE_COUNT
};
enum { DOLL_JOB_FORAGER=3, DOLL_JOB_CARPENTER, DOLL_JOB_PRIEST, DOLL_JOB_MASON, DOLL_SETTLEMENT_JOBS };

static inline int qlcg_doll_job(int role) {
    if (role==DOLL_ROLE_MASON) return DOLL_JOB_MASON;
    if (role==DOLL_ROLE_PRIEST) return DOLL_JOB_PRIEST;
    if (role==DOLL_ROLE_CARPENTER) return DOLL_JOB_CARPENTER;
    return role==DOLL_ROLE_FORAGER?DOLL_JOB_FORAGER:(unsigned)role<3?role:-1;
}
static inline int qlcg_doll_job_role(int job) {
    if (job==DOLL_JOB_MASON) return DOLL_ROLE_MASON;
    if (job==DOLL_JOB_PRIEST) return DOLL_ROLE_PRIEST;
    if (job==DOLL_JOB_CARPENTER) return DOLL_ROLE_CARPENTER;
    return job==DOLL_JOB_FORAGER?DOLL_ROLE_FORAGER:job;
}
static inline const char *qlcg_doll_job_key(int role) {
    if (role==DOLL_ROLE_MASON) return "doll.role.mason";
    if (role==DOLL_ROLE_PRIEST) return "doll.role.priest";
    if (role==DOLL_ROLE_CARPENTER) return "doll.role.carpenter";
    return role==DOLL_ROLE_FORAGER?"doll.role.forager":0;
}
static inline int qlcg_doll_next_job(const uint8_t remaining[DOLL_SETTLEMENT_JOBS],int slot) {
    int preferred=slot%3;
    if (remaining[preferred]) return preferred;
    if (remaining[DOLL_JOB_FORAGER]) return DOLL_JOB_FORAGER;
    for (int i=0;i<DOLL_SETTLEMENT_JOBS;i++) if (remaining[i]) return i;
    return -1;
}
#endif
