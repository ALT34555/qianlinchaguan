static void item_ore(QlcgItemModelMesh *mesh,InventoryItem item) {
    const RockGeometry *rock=qlcg_rock_geometry(ROCK_ORE_ARCH_BASE+item-INV_ITEM_COAL,ROCK_FORM_OUTCROP,0,1);
    if (!rock) return;
    for (int i=0;i<rock->index_count;i++) {
        size_t index=3u*rock->indices[i];
        const float *p=rock->positions+index,*n=rock->normals+index;
        const unsigned char *rgb=rock->colors+index;
        float color[]={rgb[0]/255.0f,rgb[1]/255.0f,rgb[2]/255.0f};
        QlcgItemModelPoint points={.17f*(.866f*p[0]+.5f*p[2]),.012f+.22f*p[1]};
        float depth=.17f*(.866f*p[2]-.5f*p[0]);
        float shade=.74f+.29f*fmaxf(0, -.29f*n[0]+.87f*n[1]+.39f*n[2]);
        item_vertex(mesh,points,depth,color,shade);
    }
}
