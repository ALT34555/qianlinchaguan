static void item_sapling(QlcgItemModelMesh *mesh) {
    static const float leaf[3] = {.35f, .53f, .20f};
    const QlcgItemModelPoint left[] = {{0,.23f},{-.12f,.25f},{-.18f,.39f},{-.064f,.38f}};
    const QlcgItemModelPoint right[] = {{0,.34f},{.065f,.46f},{.16f,.49f},{.111f,.365f}};
    const QlcgItemModelPoint tip[] = {{-.038f,.43f},{-.055f,.536f},{.017f,.61f},{.055f,.517f}};
    item_box(mesh, 0, .22f, 0, .038f, .56f, .035f, oak);
    item_box(mesh, 0,-.078f, 0, .12f, .12f, .11f, leather);
    item_prism(mesh, left, 4, 0, .019f, leaf);
    item_prism(mesh, right, 4, .022f, .021f, leaf);
    item_prism(mesh, tip, 4, -.009f, .018f, leaf);
}
