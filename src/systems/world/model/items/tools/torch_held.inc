static void item_torch_held(QlcgItemModelMesh *mesh) {
    if (!held_torch.positions) qlcg_item_torch_build(&held_torch, NULL, NULL);
    for (int i=0;i<held_torch.index_count;i++) {
        size_t index=3u*held_torch.indices[i];
        const float *p=held_torch.positions+index,*n=held_torch.normals+index;
        const unsigned char *rgb=held_torch.colors+index;
        float color[]={rgb[0]/255.f,rgb[1]/255.f,rgb[2]/255.f};
        float shade=.72f+.28f*fmaxf(0,.35f*n[0]+.65f*n[1]+.68f*n[2]);
        item_vertex(mesh,(QlcgItemModelPoint){p[0],p[1]},p[2],color,shade);
    }
}
