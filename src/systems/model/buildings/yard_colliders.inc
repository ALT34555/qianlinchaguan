#define BOX(x0,x1,z0,z1,y0,y1) {((x0)+(x1))*.5f,((z0)+(z1))*.5f,((x1)-(x0))*.5f,((z1)-(z0))*.5f,y0,y1,false}
#define ROUND(x,z,r,y0,y1) {x,z,r,r,y0,y1,true}
#define POST(x,z,r,y1) {x,z,r,r,-.28f,y1,false}
#define TRELLIS(z) \
    BOX(-1.65f,-1.55f,(z)-.76f,(z)+.76f,-.05f,1.85f), \
    BOX(-.05f,.05f,(z)-.76f,(z)+.76f,-.05f,1.85f), \
    BOX(1.55f,1.65f,(z)-.76f,(z)+.76f,-.05f,1.85f), \
    BOX(-2.2f,2.2f,(z)-.045f,(z)+.045f,1.67f,1.74f)

static const struct {
    const char *id;
    int count;
    BuildingCollider boxes[12];
} yard_colliders[]={
#include "house/house_0001/yard_colliders.inc"
#include "house/house_0002/yard_colliders.inc"
#include "house/house_0003/yard_colliders.inc"
#include "house/house_0004/yard_colliders.inc"
};

#undef TRELLIS
#undef POST
#undef ROUND
#undef BOX
