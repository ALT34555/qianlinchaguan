int qlcg_building_item_card_handle(int handle) {
    int base;
    return qlcg_building_item_fit_info(handle,&base,NULL,NULL,NULL)?base:handle;
}

bool qlcg_building_item_frame_beam(int handle,int slot,BuildingCollider *beam) {
    if ((unsigned)slot>=4 || !beam) return false;
    int base=qlcg_building_item_card_handle(handle);
    if (base!=QLCG_BUILDING_ITEM_GENERATED_BASE+ROOF_FRAME_ITEM_INDEX) return false;
    const QlcgBuildingItem *frame=qlcg_building_item_from_handle(handle);
    return frame && qlcg_building_stored_collider(&frame->model,4+slot,beam);
}
