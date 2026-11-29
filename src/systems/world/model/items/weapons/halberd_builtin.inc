static void item_halberd(QlcgItemModelMesh *mesh) {
    item_spear(mesh);
    const QlcgItemModelPoint blade[]={{0,.83f},{.136f,.88f},{.212f,1.02f},{.175f,1.17f},{.094f,1.02f},{0,.99f}};
    const QlcgItemModelPoint hook[]={{0,1.04f},{-.145f,1.14f},{-.088f,1.01f},{0,.96f}};
    item_prism(mesh,blade,6,0,.03f,edge);
    item_prism(mesh,hook,4,0,.027f,iron);
}
