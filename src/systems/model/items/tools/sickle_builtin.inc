static void item_sickle_head(QlcgItemModelMesh *mesh) {
    const QlcgItemModelPoint arc[][2] = {
        {{-.047f,.365f},{.044f,.355f}}, {{-.022f,.49f},{.064f,.456f}},
        {{.078f,.585f},{.125f,.518f}}, {{.209f,.60f},{.205f,.532f}},
        {{.326f,.544f},{.295f,.496f}}, {{.38f,.438f},{.346f,.426f}},
        {{.366f,.34f},{.366f,.34f}}
    };
    for (int i = 0; i < 6; ++i) {
        QlcgItemModelPoint in0 = arc[i][1], in1 = arc[i+1][1];
        QlcgItemModelPoint out0 = arc[i][0], out1 = arc[i+1][0];
        const QlcgItemModelPoint strip[] = {out0, out1, in1, in0};
        const QlcgItemModelPoint bevel[] = {{out0.x*.27f+in0.x*.73f, out0.y*.27f+in0.y*.73f},
                                    {out1.x*.27f+in1.x*.73f, out1.y*.27f+in1.y*.73f}, in1, in0};
        item_prism(mesh, strip, 4, 0, .027f, iron);
        item_prism(mesh, bevel, 4, .014f, .003f, edge);
    }
}


static void item_sickle(QlcgItemModelMesh *mesh) {
    item_handle(mesh, .39f);
    item_sickle_head(mesh);
}
