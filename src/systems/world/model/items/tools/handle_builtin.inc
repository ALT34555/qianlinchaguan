static void item_handle(QlcgItemModelMesh *mesh, float shaft) {
    item_box(mesh, 0, (shaft-.21f)*.5f, 0, .043f, shaft+.21f, .043f, oak);
    item_box(mesh, 0,-.12f, 0, .051f, .16f, .051f, leather);
    item_box(mesh, 0, shaft-.015f, 0, .058f, .081f, .054f, iron);
}
