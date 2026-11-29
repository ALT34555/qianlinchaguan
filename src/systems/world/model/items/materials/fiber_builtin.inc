static void item_fiber(QlcgItemModelMesh *mesh) {
    static const float fiber[3]={.71f,.59f,.34f};
    for (int i=0;i<5;i++) {
        float x=(i-2)*.045f, y=.40f+(i%3)*.034f;
        const QlcgItemModelPoint strand[]={{x*.46f-.014f,-.061f},{x*.46f+.012f,-.061f},
                                  {x+.018f,y},{x-.008f,y}};
        item_prism(mesh,strand,4,.005f*(i%2),.021f,fiber);
    }
    item_box(mesh,0,.124f,.025f,.137f,.047f,.054f,leather);
}
