static void item_flag(QlcgItemModelMesh *mesh) {
    static const float cloth[3]={.67f,.16f,.105f}, border[3]={.77f,.57f,.27f};
    const QlcgItemModelPoint fly[]={{.018f,.83f},{.53f,.81f},{.46f,.67f},{.54f,.50f},{.018f,.53f}};
    item_box(mesh,0,.32f,0,.036f,1.18f,.035f,oak);
    item_box(mesh,0,-.063f,0,.047f,.158f,.046f,leather);
    item_prism(mesh,fly,5,.004f,.012f,cloth);
    item_box(mesh,.033f,.68f,.009f,.035f,.34f,.014f,border);
}
