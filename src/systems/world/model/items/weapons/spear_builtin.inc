static void item_spear(QlcgItemModelMesh *mesh) {
    const QlcgItemModelPoint tip[]={{-.020f,.99f},{-.062f,1.13f},{0,1.41f},{.062f,1.13f},{.020f,.99f}};
    const QlcgItemModelPoint bevel[]={{0,1.03f},{0,1.41f},{.062f,1.13f},{.020f,.99f}};
    item_box(mesh,0,.17f,0,.042f,1.76f,.042f,oak);
    item_box(mesh,0,1.01f,0,.058f,.14f,.058f,brass);
    item_prism(mesh,tip,5,0,.036f,iron);
    item_prism(mesh,bevel,4,.019f,.003f,edge);
}
