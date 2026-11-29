static void item_equipment_parcel(QlcgItemModelMesh *mesh, InventoryCategory category) {
    const float *material = category == INV_CATEGORY_ACCESSORIES ? iron : leather;
    item_parcel(mesh, category == INV_CATEGORY_PACKS, material);
}
