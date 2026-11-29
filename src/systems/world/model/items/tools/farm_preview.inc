/* 农具类未实装预览模型（100面以内）：镰刀、柴刀 */

static void pv_item_sickle(PvMesh *m) {
    const float h0[3] = {0.0f, -0.15f, 0.0f}, h1[3] = {0.0f, 0.24f, 0.0f};
    pv_tube_seg(m, h0, 0.017f, h1, 0.020f, 5, 1, 1, pv_oak);
    pv_box(m, 0.0f, 0.235f, 0.0f, 0.046f, 0.052f, 0.046f, pv_iron);

    const PvPt2 arc[][3] = {
        /* 刀背、内斜、刃口 */
        {{-0.030f, 0.250f}, {0.016f, 0.250f}, {0.034f, 0.250f}},
        {{-0.028f, 0.370f}, {0.020f, 0.355f}, {0.042f, 0.348f}},
        {{ 0.042f, 0.485f}, {0.072f, 0.432f}, {0.088f, 0.415f}},
        {{ 0.168f, 0.515f}, {0.165f, 0.455f}, {0.168f, 0.435f}},
        {{ 0.285f, 0.455f}, {0.258f, 0.410f}, {0.252f, 0.394f}},
        {{ 0.332f, 0.340f}, {0.320f, 0.330f}, {0.318f, 0.322f}}
    };
    const float fz = 0.009f, bz = -0.009f, ez = 0.002f;
    for (int i = 0; i < 5; ++i) {
        float o0f[3] = {arc[i][0].x,   arc[i][0].y,   fz}, o0b[3] = {arc[i][0].x,   arc[i][0].y,   bz};
        float o1f[3] = {arc[i+1][0].x, arc[i+1][0].y, fz}, o1b[3] = {arc[i+1][0].x, arc[i+1][0].y, bz};
        float m0f[3] = {arc[i][1].x,   arc[i][1].y,   fz}, m0b[3] = {arc[i][1].x,   arc[i][1].y,   bz};
        float m1f[3] = {arc[i+1][1].x, arc[i+1][1].y, fz}, m1b[3] = {arc[i+1][1].x, arc[i+1][1].y, bz};
        float e0[3]  = {arc[i][2].x,   arc[i][2].y,   ez}, e1[3]  = {arc[i+1][2].x, arc[i+1][2].y, ez};
        pv_quad(m, o0f, m0f, m1f, o1f, pv_iron);
        pv_quad(m, m0b, o0b, o1b, m1b, pv_iron);
        pv_quad(m, o0b, o0f, o1f, o1b, pv_iron);
        pv_quad(m, m0f, e0, e1, m1f, pv_edge);
        pv_quad(m, e0, m0b, m1b, e1, pv_edge);
    }
    m->has_grip = 1;
}

static void pv_item_billhook(PvMesh *m) {
    const float h0[3] = {0.0f, -0.15f, 0.0f}, h1[3] = {0.0f, 0.08f, 0.0f};
    pv_tube_seg(m, h0, 0.020f, h1, 0.021f, 5, 1, 1, pv_oak);
    pv_box(m, 0.0f, -0.045f, 0.0f, 0.046f, 0.145f, 0.042f, pv_leather);
    pv_box(m, 0.0f, 0.088f, 0.0f, 0.068f, 0.028f, 0.048f, pv_brass);

    const PvPt2 blade[] = {
        {-0.028f, 0.102f}, {0.032f, 0.102f}, {0.046f, 0.310f},
        { 0.115f, 0.425f}, {0.070f, 0.470f}, {-0.032f, 0.405f}
    };
    const PvPt2 bevel[] = {
        {0.018f, 0.105f}, {0.035f, 0.105f}, {0.050f, 0.310f},
        {0.118f, 0.425f}, {0.085f, 0.428f}, {0.028f, 0.308f}
    };
    pv_prism_z(m, blade, 6, 0.0f, 0.022f, pv_iron);
    pv_prism_z(m, bevel, 6, 0.0f, 0.010f, pv_edge);
    m->has_grip = 1;
}
