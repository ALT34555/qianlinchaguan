/* 小工具未实装预览模型 */

static void pv_item_hammer(PvMesh *m) {
    const float h0[3] = {0.0f, -0.15f, 0.0f}, h1[3] = {0.0f, 0.27f, 0.0f};
    pv_tube_seg(m, h0, 0.018f, h1, 0.020f, 6, 1, 1, pv_oak);
    pv_box(m, 0.0f, -0.055f, 0.0f, 0.044f, 0.140f, 0.042f, pv_leather);
    pv_box(m, 0.0f, 0.270f, 0.0f, 0.072f, 0.058f, 0.052f, pv_cast_iron);
    const float f0[3] = {-0.035f, 0.270f, 0.0f}, f1[3] = {-0.098f, 0.270f, 0.0f};
    pv_tube_seg(m, f0, 0.024f, f1, 0.027f, 6, 0, 1, pv_iron);
    const PvPt2 claw[] = {{0.034f, 0.246f}, {0.088f, 0.222f}, {0.105f, 0.246f}, {0.078f, 0.288f}, {0.034f, 0.298f}};
    pv_prism_z(m, claw, 5, 0.0f, 0.042f, pv_iron);
    m->has_grip = 1;
}

static void pv_item_saw(PvMesh *m) {
    pv_box(m, -0.022f, -0.005f, 0.0f, 0.030f, 0.135f, 0.030f, pv_oak);
    pv_box(m,  0.018f,  0.054f, 0.0f, 0.092f, 0.024f, 0.032f, pv_oak);
    pv_box(m,  0.018f, -0.064f, 0.0f, 0.092f, 0.024f, 0.032f, pv_oak);

    const PvPt2 blade[] = {{-0.015f, 0.066f}, {0.058f, 0.066f}, {0.036f, 0.505f}, {-0.015f, 0.505f}};
    pv_prism_z(m, blade, 4, 0.0f, 0.007f, pv_steel);

    for (int i = 0; i < 5; ++i) {
        float y0 = 0.095f + (float)i * 0.076f;
        float y1 = y0 + 0.058f;
        float x0 = 0.058f - (float)i * 0.0044f;
        float x1 = 0.058f - (float)(i + 0.8f) * 0.0044f;
        const PvPt2 tooth[] = {{x0 - 0.004f, y0}, {x0 + 0.022f, (y0 + y1) * 0.5f}, {x1 - 0.004f, y1}};
        pv_prism_z(m, tooth, 3, 0.0f, 0.005f, pv_edge);
    }
    m->has_grip = 1;
}

static void pv_item_broom(PvMesh *m) {
    const float h0[3] = {0.0f, -0.36f, 0.0f}, h1[3] = {0.0f, 0.62f, 0.0f};
    pv_tube_seg(m, h0, 0.015f, h1, 0.016f, 6, 1, 1, pv_bamboo);
    pv_box(m, 0.0f, -0.375f, 0.0f, 0.064f, 0.068f, 0.044f, pv_cord_red);
    pv_box(m, 0.0f, -0.430f, 0.0f, 0.094f, 0.026f, 0.048f, pv_cord_red);

    const PvPt2 fan_mid[]   = {{-0.035f, -0.405f}, {0.035f, -0.405f}, {0.076f, -0.680f}, {-0.076f, -0.680f}};
    const PvPt2 fan_left[]  = {{-0.042f, -0.425f}, {-0.010f, -0.425f}, {-0.058f, -0.665f}, {-0.122f, -0.655f}};
    const PvPt2 fan_right[] = {{ 0.010f, -0.425f}, { 0.042f, -0.425f}, { 0.122f, -0.655f}, { 0.058f, -0.665f}};
    pv_prism_z(m, fan_mid,   4,  0.000f, 0.036f, pv_straw);
    pv_prism_z(m, fan_left,  4,  0.004f, 0.028f, pv_straw);
    pv_prism_z(m, fan_right, 4, -0.004f, 0.028f, pv_straw);
    m->has_grip = 1;
}
