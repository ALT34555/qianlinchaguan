static void item_machete(QlcgItemModelMesh *mesh) {
    const QlcgItemModelPoint blade[]={{-.045f,.10f},{.045f,.10f},{.116f,.57f},{.100f,.73f},{-.045f,.65f}};
    const QlcgItemModelPoint bevel[]={{.022f,.11f},{.045f,.10f},{.116f,.57f},{.100f,.73f},{.079f,.58f}};
    item_prism(mesh,blade,5,0,.029f,iron);
    item_prism(mesh,bevel,5,.016f,.003f,edge);
    item_box(mesh,0,-.025f,0,.069f,.25f,.060f,leather);
    item_box(mesh,0,.103f,0,.12f,.029f,.070f,brass);
}
