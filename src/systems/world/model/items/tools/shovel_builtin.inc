static void item_shovel(QlcgItemModelMesh *mesh) {
    item_handle(mesh, .79f);
    const QlcgItemModelPoint spade[] = {{-.135f,.765f},{.135f,.765f},{.13f,.925f},
                                {.074f,1.024f},{0,1.071f},{-.074f,1.024f},{-.13f,.925f}};
    item_prism(mesh, spade, 7, 0, .041f, iron);
    const QlcgItemModelPoint rib[] = {{-.027f,.767f},{.027f,.767f},{0,1.026f}};
    item_prism(mesh, rib, 3, .026f, .011f, edge);
}
