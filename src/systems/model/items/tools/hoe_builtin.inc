static void item_hoe(QlcgItemModelMesh *mesh) {
    item_handle(mesh, .79f);
    const QlcgItemModelPoint hoe[] = {{-.027f,.83f},{.088f,.82f},{.286f,.665f},{.236f,.618f},{.052f,.721f}};
    item_prism(mesh, hoe, 5, 0, .055f, iron);
    const QlcgItemModelPoint lip[] = {{.236f,.618f},{.286f,.665f},{.252f,.68f},{.208f,.64f}};
    item_prism(mesh, lip, 4, .024f, .009f, edge);
}
