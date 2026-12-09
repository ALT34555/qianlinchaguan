static void item_block(QlcgItemModelMesh *mesh, InventoryItem item) {
    item_box(mesh,0,.10f,0,.26f,.21f,.23f,item==INV_ITEM_SOIL?leather:oak);
}
