static void item_pickaxe(QlcgItemModelMesh *mesh) {
    item_handle(mesh, .79f);
    const QlcgItemModelPoint pick[] = {{-.311f,.671f},{-.137f,.798f},{0,.837f},
                               {.159f,.79f},{.324f,.636f},{.142f,.711f},{0,.765f},{-.136f,.728f}};
    item_prism(mesh, pick, 8, 0, .054f, iron);
}
