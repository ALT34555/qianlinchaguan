static void item_stone(QlcgItemModelMesh *mesh) {
    const QlcgItemModelPoint stone[]={{-.132f,.013f},{.093f,.006f},{.164f,.121f},
                             {.105f,.237f},{-.045f,.263f},{-.159f,.158f}};
    item_prism(mesh,stone,6,0,.15f,iron);
}
