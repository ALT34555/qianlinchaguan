static void item_blade(QlcgItemModelMesh *mesh, InventoryItem item) {
    float tip = item == INV_ITEM_LONGSWORD ? .96f : item == INV_ITEM_SHORTSWORD ? .62f : .35f;
    float half = item == INV_ITEM_KNIFE ? .043f : .052f;
    float guard = item == INV_ITEM_KNIFE ? .13f : .24f;
    const QlcgItemModelPoint blade[] = {{-half,.11f},{half,.11f},{half*.78f,tip-.10f},{0,tip},{-half*.78f,tip-.10f}};
    const QlcgItemModelPoint bevel[] = {{-half,.11f},{0,.11f},{0,tip},{-half*.78f,tip-.10f}};
    item_prism(mesh, blade, 5, 0, .023f, iron);
    item_prism(mesh, bevel, 4, .0125f, .002f, edge);
    item_box(mesh, 0, .105f, 0, guard, .045f, .060f, brass);
    item_box(mesh, 0,-.027f, 0, .070f, .228f, .062f, leather);
    item_box(mesh, 0,-.149f, 0, .086f, .045f, .079f, brass);
    for (int i = 0; i < 4; ++i)
        item_box(mesh, 0, -.105f + i*.045f, .032f, .066f, .012f, .004f, oak);
}
