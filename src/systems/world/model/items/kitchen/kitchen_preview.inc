/* 厨房未实装预览模型 */

static void pv_item_wok(PvMesh *m) {
    pv_vessel(m, 0.0f, 0.0f, 0.0f, 0.075f, 0.185f, 0.088f, 0.012f, 8, pv_cast_iron, pv_iron);
    const float t0[3] = {0.175f, 0.080f, 0.0f}, t1[3] = {0.255f, 0.112f, 0.0f};
    const float g0[3] = {0.245f, 0.108f, 0.0f}, g1[3] = {0.375f, 0.160f, 0.0f};
    pv_tube_seg(m, t0, 0.013f, t1, 0.014f, 4, 1, 1, pv_iron);
    pv_tube_seg(m, g0, 0.018f, g1, 0.020f, 4, 1, 1, pv_oak);
    pv_box(m, -0.200f, 0.085f, 0.0f, 0.036f, 0.018f, 0.068f, pv_iron);
    m->grip[0] = 0.31f; m->grip[1] = 0.134f; m->grip[2] = 0.0f;
    m->has_grip = 1;
}

static void pv_item_frying_pan(PvMesh *m) {
    pv_vessel(m, 0.0f, 0.0f, 0.0f, 0.140f, 0.160f, 0.048f, 0.011f, 8, pv_cast_iron, pv_iron);
    const float s0[3] = {0.152f, 0.044f, 0.0f}, s1[3] = {0.235f, 0.066f, 0.0f};
    const float g0[3] = {0.228f, 0.064f, 0.0f}, g1[3] = {0.355f, 0.098f, 0.0f};
    pv_tube_seg(m, s0, 0.012f, s1, 0.013f, 4, 1, 1, pv_steel);
    pv_tube_seg(m, g0, 0.016f, g1, 0.018f, 4, 1, 1, pv_dark_wood);
    m->grip[0] = 0.29f; m->grip[1] = 0.080f; m->grip[2] = 0.0f;
    m->has_grip = 1;
}

static void pv_item_soup_pot(PvMesh *m) {
    pv_vessel(m, 0.0f, 0.0f, 0.0f, 0.132f, 0.142f, 0.155f, 0.012f, 8, pv_steel, pv_iron);
    const PvPt2 ear_l[] = {{-0.136f, 0.112f}, {-0.178f, 0.118f}, {-0.184f, 0.138f}, {-0.172f, 0.148f}, {-0.138f, 0.142f}};
    const PvPt2 ear_r[] = {{ 0.136f, 0.112f}, { 0.138f, 0.142f}, { 0.172f, 0.148f}, { 0.184f, 0.138f}, { 0.178f, 0.118f}};
    pv_prism_z(m, ear_l, 5, 0.0f, 0.056f, pv_cast_iron);
    pv_prism_z(m, ear_r, 5, 0.0f, 0.056f, pv_cast_iron);
    m->grip[0] = 0.0f; m->grip[1] = 0.075f; m->grip[2] = 0.0f;
    m->has_grip = 1;
}

static void pv_item_saucepan(PvMesh *m) {
    pv_vessel(m, 0.0f, 0.0f, 0.0f, 0.092f, 0.102f, 0.105f, 0.011f, 8, pv_steel, pv_iron);
    const float s0[3] = {0.096f, 0.090f, 0.0f}, s1[3] = {0.165f, 0.098f, 0.0f};
    const float g0[3] = {0.160f, 0.097f, 0.0f}, g1[3] = {0.275f, 0.110f, 0.0f};
    pv_tube_seg(m, s0, 0.011f, s1, 0.012f, 4, 1, 1, pv_steel);
    pv_tube_seg(m, g0, 0.015f, g1, 0.016f, 4, 1, 1, pv_oak);
    m->grip[0] = 0.215f; m->grip[1] = 0.103f; m->grip[2] = 0.0f;
    m->has_grip = 1;
}

static void pv_item_chopping_board(PvMesh *m) {
    const PvPt2 slab[] = {
        {-0.155f, -0.110f}, {0.155f, -0.110f}, {0.175f, -0.090f}, {0.175f,  0.090f},
        { 0.155f,  0.110f}, {-0.155f, 0.110f}, {-0.175f, 0.090f}, {-0.175f, -0.090f}
    };
    pv_prism_y(m, slab, 8, 0.0f, 0.032f, pv_bamboo);
    pv_box(m, 0.205f, 0.016f, 0.0f, 0.068f, 0.024f, 0.048f, pv_oak);
    pv_box(m, -0.155f, 0.016f, 0.0f, 0.016f, 0.034f, 0.180f, pv_oak);
    m->grip[0] = 0.205f; m->grip[1] = 0.016f; m->grip[2] = 0.0f;
    m->has_grip = 1;
}

static void pv_item_cleaver(PvMesh *m) {
    const float h0[3] = {0.0f, -0.11f, 0.0f}, h1[3] = {0.0f, 0.045f, 0.0f};
    pv_tube_seg(m, h0, 0.016f, h1, 0.017f, 6, 1, 1, pv_dark_wood);
    pv_box(m, 0.0f, 0.052f, 0.0f, 0.036f, 0.020f, 0.034f, pv_brass);
    const PvPt2 blade[] = {{-0.040f, 0.064f}, {0.045f, 0.064f}, {0.049f, 0.245f}, {0.034f, 0.268f}, {-0.042f, 0.265f}};
    const PvPt2 bevel[] = {{0.032f, 0.064f}, {0.048f, 0.064f}, {0.052f, 0.245f}, {0.036f, 0.268f}};
    pv_prism_z(m, blade, 5, 0.0f, 0.012f, pv_iron);
    pv_prism_z(m, bevel, 4, 0.0f, 0.005f, pv_edge);
    pv_box(m, -0.041f, 0.165f, 0.0f, 0.008f, 0.200f, 0.016f, pv_steel);
    m->has_grip = 1;
}

static void pv_item_pointed_knife(PvMesh *m) {
    const float h0[3] = {0.0f, -0.105f, 0.0f}, h1[3] = {0.0f, 0.040f, 0.0f};
    pv_tube_seg(m, h0, 0.015f, h1, 0.016f, 6, 1, 1, pv_dark_wood);
    pv_box(m, 0.0f, 0.048f, 0.0f, 0.034f, 0.018f, 0.030f, pv_brass);
    const PvPt2 blade[] = {{-0.022f, 0.057f}, {0.024f, 0.057f}, {0.022f, 0.205f}, {-0.016f, 0.295f}, {-0.022f, 0.205f}};
    const PvPt2 bevel[] = {{0.012f, 0.057f}, {0.026f, 0.057f}, {0.023f, 0.205f}, {-0.016f, 0.295f}};
    pv_prism_z(m, blade, 5, 0.0f, 0.010f, pv_steel);
    pv_prism_z(m, bevel, 4, 0.0f, 0.004f, pv_edge);
    m->has_grip = 1;
}

static void pv_item_boning_knife(PvMesh *m) {
    const float h0[3] = {0.0f, -0.10f, 0.0f}, h1[3] = {0.0f, 0.038f, 0.0f};
    pv_tube_seg(m, h0, 0.014f, h1, 0.015f, 6, 1, 1, pv_leather);
    pv_box(m, 0.0f, 0.045f, 0.0f, 0.044f, 0.015f, 0.028f, pv_brass);
    const PvPt2 blade[] = {{-0.014f, 0.052f}, {0.016f, 0.052f}, {0.012f, 0.165f}, {-0.010f, 0.265f}, {-0.012f, 0.155f}};
    const PvPt2 bevel[] = {{0.005f, 0.052f}, {0.017f, 0.052f}, {0.013f, 0.165f}, {-0.010f, 0.265f}};
    pv_prism_z(m, blade, 5, 0.0f, 0.009f, pv_steel);
    pv_prism_z(m, bevel, 4, 0.0f, 0.004f, pv_edge);
    m->has_grip = 1;
}

static void pv_item_fruit_knife(PvMesh *m) {
    const float h0[3] = {0.0f, -0.078f, 0.0f}, h1[3] = {0.0f, 0.024f, 0.0f};
    pv_tube_seg(m, h0, 0.012f, h1, 0.013f, 6, 1, 1, pv_oak);
    pv_box(m, 0.0f, 0.030f, 0.0f, 0.026f, 0.012f, 0.022f, pv_brass);
    const PvPt2 blade[] = {{-0.013f, 0.036f}, {0.014f, 0.036f}, {0.012f, 0.115f}, {-0.012f, 0.162f}};
    const PvPt2 bevel[] = {{0.004f, 0.036f}, {0.015f, 0.036f}, {0.013f, 0.115f}, {-0.012f, 0.162f}};
    pv_prism_z(m, blade, 4, 0.0f, 0.007f, pv_steel);
    pv_prism_z(m, bevel, 4, 0.0f, 0.003f, pv_edge);
    m->has_grip = 1;
}

static void pv_item_soup_ladle(PvMesh *m) {
    pv_vessel(m, 0.0f, -0.220f, 0.028f, 0.028f, 0.056f, 0.050f, 0.008f, 6, pv_steel, pv_edge);
    const float n0[3] = {0.0f, -0.178f, -0.022f}, n1[3] = {0.0f, -0.015f, 0.0f};
    const float s0[3] = {0.0f, -0.020f, 0.0f},    s1[3] = {0.0f,  0.115f, 0.0f};
    const float g0[3] = {0.0f,  0.110f, 0.0f},    g1[3] = {0.0f,  0.245f, 0.0f};
    pv_tube_seg(m, n0, 0.008f, n1, 0.009f, 4, 1, 1, pv_steel);
    pv_tube_seg(m, s0, 0.009f, s1, 0.010f, 4, 1, 1, pv_steel);
    pv_tube_seg(m, g0, 0.013f, g1, 0.014f, 4, 1, 1, pv_bamboo);
    m->grip[0] = 0.0f; m->grip[1] = 0.15f; m->grip[2] = 0.0f;
    m->has_grip = 1;
}
