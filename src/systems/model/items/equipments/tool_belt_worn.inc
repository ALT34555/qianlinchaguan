void qlcg_item_model_belt(QlcgItemModelMesh *mesh, InventoryItem suspended, float x_limit, float y_limit) {
    float x = fminf(.48f, x_limit*.66f), y = -y_limit*.71f;
    qlcg_item_model_pose(mesh, 0, y, -1.10f, 1, 0, 0);
    item_box(mesh, 0, 0, 0, x*2, .077f, .037f, leather);
    item_box(mesh, 0, .032f, .022f, x*2, .008f, .012f, oak);
    item_box(mesh, 0,-.032f, .022f, x*2, .008f, .012f, oak);
    item_box(mesh, 0, 0, .037f, .128f, .092f, .035f, brass);
    item_box(mesh, 0, 0, .059f, .081f, .049f, .014f, leather);
    item_box(mesh, 0, 0, .069f, .069f, .010f, .010f, brass);
    float hook = -x*.71f;
    qlcg_item_model_pose(mesh, hook, y-.053f, -1.04f, 1, 0, 0);
    item_box(mesh, -.029f, 0, 0, .015f, .087f, .024f, brass);
    item_box(mesh, .029f, 0, 0, .015f, .087f, .024f, brass);
    item_box(mesh, 0, -.038f, 0, .066f, .015f, .024f, brass);
    qlcg_item_model_pose(mesh, hook, y-.083f, -1.02f, .39f, -1.87f, -.18f);
    if (suspended) qlcg_item_model_build(mesh,suspended);
}
