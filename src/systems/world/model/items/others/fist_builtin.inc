static void item_fist(QlcgItemModelMesh *mesh) {
    static const float skin[3]={.65f,.43f,.30f};
    const QlcgItemModelPoint fist[]={{-.098f,-.12f},{.092f,-.12f},{.115f,.078f},
                            {.069f,.15f},{-.059f,.155f},{-.102f,.10f}};
    item_box(mesh,0,-.18f,0,.145f,.21f,.135f,skin);
    item_prism(mesh,fist,6,.025f,.16f,skin);
}
