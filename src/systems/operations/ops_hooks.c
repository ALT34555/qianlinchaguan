#include "ops_hooks.h"
#include "ops_army.h"
#include "ops_caravan.h"
#include "ops_population.h"
#include "systems/dolls/doll_ops_hooks.h"
#include "systems/world/contract/world_doll_hooks.h"

static const char *hook_expedition_site_key(const MacroWorld *home,uint64_t expedition_id) {
    for (const QlcgArmy *a=home?home->armies:NULL;a;a=a->next)
        if (a->id==expedition_id) return a->exile?"flag.provisionalSite":"army.camp";
    return NULL;
}

void qlcg_ops_register_hooks(void) {
    qlcg_doll_register_world_hooks();
    static const QlcgDollOpsHooks doll_ops={
        .armies_remove_members=qlcg_armies_remove_members,
        .buckets_expand=qlcg_doll_buckets_expand,
        .buckets_jobs=qlcg_doll_buckets_jobs,
        .buckets_day=qlcg_doll_buckets_day,
        .bucket_add=qlcg_doll_bucket_add,
        .bucket_starve=qlcg_doll_bucket_starve,
        .caravan_remove=qlcg_caravan_remove,
        .armies_free=qlcg_armies_free,
        .caravan_free_sites=qlcg_caravan_free_sites,
        .army_member_type=qlcg_army_member_type,
        .caravan_role=qlcg_caravan_role,
        .caravan_recall=qlcg_caravan_recall,
        .army_end_exile=qlcg_army_end_exile,
        .armies_clock=qlcg_armies_clock,
        .caravan_restore_site=qlcg_caravan_restore_site,
        .army_travelling_independent=qlcg_army_travelling_independent,
    };
    qlcg_doll_set_ops_hooks(&doll_ops);

    static const QlcgWorldDollHooks world_ops={
        .caravan_site=qlcg_caravan_site,
        .temporary_site_at=qlcg_temporary_site_at,
        .caravan_flag_at=qlcg_caravan_flag_at,
        .caravan_centers_advance=qlcg_caravan_centers_advance,
        .expedition_site_key=hook_expedition_site_key,
        .armies_revalidate=qlcg_armies_revalidate,
        .caravans_day=qlcg_caravans_day,
        .armies_day=qlcg_armies_day,
        .armies_move_clock=qlcg_armies_move_clock,
        .caravan_follow=qlcg_caravan_follow,
        .armies_write=qlcg_armies_write,
        .armies_read=qlcg_armies_read,
        .armies_restore=qlcg_armies_restore,
    };
    qlcg_world_set_doll_hooks(&world_ops);
}
