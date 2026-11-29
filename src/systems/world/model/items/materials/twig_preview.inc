/* 树枝未实装预览模型 */

static void pv_item_twig_straight(PvMesh *m) {
    const float p0[3] = {0.000f, -0.160f,  0.000f};
    const float p1[3] = {0.012f,  0.040f,  0.008f};
    const float p2[3] = {0.004f,  0.250f, -0.006f};
    const float p3[3] = {0.018f,  0.430f,  0.004f};
    pv_tube_seg(m, p0, 0.022f, p1, 0.019f, 5, 1, 0, pv_bark);
    pv_tube_seg(m, p1, 0.019f, p2, 0.016f, 5, 0, 0, pv_bark);
    pv_tube_seg(m, p2, 0.016f, p3, 0.011f, 5, 0, 1, pv_bark);
    const float s0[3] = {0.009f, 0.140f, 0.004f}, s1[3] = {0.068f, 0.210f, 0.022f};
    const float t0[3] = {0.008f, 0.310f, -0.002f}, t1[3] = {-0.045f, 0.375f, 0.018f};
    pv_tube_seg(m, s0, 0.009f, s1, 0.005f, 4, 0, 1, pv_bark_pale);
    pv_tube_seg(m, t0, 0.008f, t1, 0.004f, 4, 0, 1, pv_bark_pale);
    m->has_grip = 1;
}

static void pv_item_twig_forked(PvMesh *m) {
    const float p0[3] = {0.000f, -0.140f, 0.000f};
    const float p1[3] = {0.005f,  0.020f, 0.006f};
    const float p2[3] = {0.000f,  0.165f, 0.000f};
    pv_tube_seg(m, p0, 0.021f, p1, 0.018f, 5, 1, 0, pv_bark);
    pv_tube_seg(m, p1, 0.018f, p2, 0.016f, 5, 0, 1, pv_bark);
    const float l1[3] = {-0.095f, 0.320f,  0.025f};
    const float r1[3] = { 0.105f, 0.340f, -0.020f};
    const float s1[3] = { 0.045f, 0.095f,  0.032f};
    pv_tube_seg(m, p2, 0.013f, l1, 0.007f, 4, 0, 1, pv_bark);
    pv_tube_seg(m, p2, 0.014f, r1, 0.007f, 4, 0, 1, pv_bark);
    pv_tube_seg(m, p1, 0.009f, s1, 0.005f, 4, 0, 1, pv_bark_pale);
    m->has_grip = 1;
}

static void pv_item_twig_hooked(PvMesh *m) {
    const float p0[3] = {0.000f, -0.150f,  0.000f};
    const float p1[3] = {-0.010f, 0.050f,  0.006f};
    const float p2[3] = {-0.005f, 0.220f,  0.010f};
    const float p3[3] = { 0.055f, 0.315f,  0.000f};
    const float p4[3] = { 0.135f, 0.295f, -0.015f};
    const float p5[3] = { 0.155f, 0.235f, -0.022f};
    pv_tube_seg(m, p0, 0.019f, p1, 0.017f, 4, 1, 0, pv_bark_pale);
    pv_tube_seg(m, p1, 0.017f, p2, 0.015f, 4, 0, 0, pv_bark_pale);
    pv_tube_seg(m, p2, 0.015f, p3, 0.013f, 4, 0, 0, pv_bark_pale);
    pv_tube_seg(m, p3, 0.013f, p4, 0.010f, 4, 0, 0, pv_bark_pale);
    pv_tube_seg(m, p4, 0.010f, p5, 0.006f, 4, 0, 1, pv_bark_pale);
    const float s0[3] = {-0.006f, 0.145f, 0.008f}, s1[3] = {-0.072f, 0.215f, -0.012f};
    pv_tube_seg(m, s0, 0.009f, s1, 0.005f, 4, 0, 1, pv_bark);
    m->has_grip = 1;
}

static void pv_twig_leaf(PvMesh *m, const float base[3], const float tip[3], const float side[3]) {
    float mid[3], a[3], b[3];
    for (int i = 0; i < 3; ++i) {
        mid[i] = base[i] * 0.55f + tip[i] * 0.45f;
        a[i] = mid[i] + side[i];
        b[i] = mid[i] - side[i];
    }
    pv_tri(m, base, a, tip, pv_leaf);
    pv_tri(m, base, tip, b, pv_leaf);
}

static void pv_item_twig_leafy(PvMesh *m) {
    const float p0[3] = {0.000f, -0.120f, 0.000f};
    const float p1[3] = {0.008f,  0.045f, 0.006f};
    const float p2[3] = {0.025f,  0.195f, 0.014f};
    const float p3[3] = {0.048f,  0.310f, 0.008f};
    pv_tube_seg(m, p0, 0.015f, p1, 0.013f, 4, 1, 0, pv_bark);
    pv_tube_seg(m, p1, 0.013f, p2, 0.010f, 4, 0, 0, pv_bark);
    pv_tube_seg(m, p2, 0.010f, p3, 0.006f, 4, 0, 1, pv_bark);
    const float b1[3] = {-0.078f, 0.215f, 0.030f};
    const float b2[3] = { 0.105f, 0.255f, -0.020f};
    pv_tube_seg(m, p1, 0.008f, b1, 0.004f, 4, 0, 1, pv_bark);
    pv_tube_seg(m, p2, 0.007f, b2, 0.004f, 4, 0, 1, pv_bark);

    const float lt1[3] = {-0.135f, 0.275f,  0.042f}, ls1[3] = {0.018f, 0.006f, 0.026f};
    const float lt2[3] = { 0.165f, 0.305f, -0.032f}, ls2[3] = {-0.016f, 0.008f, 0.024f};
    const float lt3[3] = { 0.068f, 0.385f,  0.012f}, ls3[3] = {0.026f, 0.000f, 0.018f};
    pv_twig_leaf(m, b1, lt1, ls1);
    pv_twig_leaf(m, b2, lt2, ls2);
    pv_twig_leaf(m, p3, lt3, ls3);
    m->has_grip = 1;
}

static void pv_item_twig_gnarled(PvMesh *m) {
    const float p0[3] = { 0.000f, -0.145f,  0.000f};
    const float p1[3] = { 0.022f, -0.005f, -0.012f};
    const float p2[3] = {-0.018f,  0.140f,  0.016f};
    const float p3[3] = { 0.014f,  0.265f, -0.008f};
    pv_tube_seg(m, p0, 0.030f, p1, 0.027f, 5, 1, 0, pv_bark_dark);
    pv_tube_seg(m, p1, 0.027f, p2, 0.024f, 5, 0, 0, pv_bark_dark);
    pv_tube_seg(m, p2, 0.024f, p3, 0.018f, 5, 0, 1, pv_bark_dark);
    const float k0[3] = { 0.015f, 0.035f, -0.006f}, k1[3] = { 0.088f, 0.095f, -0.038f};
    const float n0[3] = {-0.012f, 0.155f,  0.012f}, n1[3] = {-0.075f, 0.220f,  0.044f};
    pv_tube_seg(m, k0, 0.015f, k1, 0.010f, 4, 0, 1, pv_bark);
    pv_tube_seg(m, n0, 0.013f, n1, 0.008f, 4, 0, 1, pv_bark);
    pv_box(m, 0.004f, -0.080f, 0.022f, 0.018f, 0.095f, 0.016f, pv_oak);
    m->has_grip = 1;
}
