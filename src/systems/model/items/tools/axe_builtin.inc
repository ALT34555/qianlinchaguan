static void item_axe(QlcgItemModelMesh *mesh) {
    item_handle(mesh, .60f);
    const QlcgItemModelPoint axe[] = {{-.043f,.536f},{.105f,.512f},{.235f,.469f},
                              {.294f,.577f},{.268f,.714f},{.095f,.665f},{-.043f,.637f}};
    item_prism(mesh, axe, 7, 0, .066f, iron);
    const QlcgItemModelPoint bevel[] = {{.235f,.469f},{.294f,.577f},{.268f,.714f},
                               {.232f,.703f},{.253f,.579f},{.201f,.48f}};
    item_prism(mesh, bevel, 6, .033f, .006f, edge);
}
