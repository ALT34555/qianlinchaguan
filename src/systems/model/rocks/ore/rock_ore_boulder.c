#include "rock_ore_boulder.h"
#include "systems/model/rocks/rock_material.h"
#include "systems/model/rocks/rock_def.h"
#include <math.h>

enum { RIM_COUNT=8, PIECE_VERTICES=16 };
typedef struct {double x,y,z;} StonePoint;
typedef struct {double x,z,level;} Cut;
typedef struct {StonePoint vertices[PIECE_VERTICES];int count;} Face;

static const StonePoint skin[]={
    { .50,.17, .00},{ .35,.23, .25},{ .04,.19, .39},{-.29,.27, .31},
    {-.50,.14, .00},{-.34,.17,-.27},{-.04,.23,-.38},{ .32,.19,-.29},
    { .16,.48, .08},{-.19,.41,-.09}
};

static const double sites[7][8][2]={
    {{-.27,-.025},{.25,.078}},
    {{-.30,.044},{.04,-.174},{.26,.137}},
    {{-.28,-.12},{.14,-.18},{-.15,.19},{.28,.105}},
    {{-.31,-.12},{-.047,-.18},{.25,-.12},{-.22,.20},{.13,.19}},
    {{-.32,-.12},{-.064,-.18},{.22,-.13},{-.26,.18},{-.005,.22},{.28,.14}},
    {{-.37,-.08},{-.16,-.21},{.082,-.18},{.31,-.12},{-.28,.17},{-.008,.16},{.26,.19}},
    {{-.36,-.09},{-.19,-.22},{.075,-.18},{.31,-.104},{-.30,.14},{-.105,.25},{.13,.18},{.36,.10}}
};

static bool piece_valid(unsigned count,unsigned element) {
    return count>=2 && count<=8 && element<count;
}

int qlcg_ore_boulder_model(unsigned kind0,unsigned count,unsigned element) {
    if(kind0>=ROCK_ORE_KINDS || !piece_valid(count,element)) return -1;
    return ROCK_ORE_BOULDER_BASE+(int)(ROCK_ORE_KINDS*(count*(count-1)/2-1+element)+kind0);
}

static Cut dividing_plane(unsigned count,unsigned self,unsigned neighbor) {
    const double *a=sites[count-2][self],*b=sites[count-2][neighbor];
    return (Cut){b[0]-a[0],b[1]-a[1],.5*(b[0]*b[0]+b[1]*b[1]-a[0]*a[0]-a[1]*a[1])};
}

static double distance_to_cut(Cut cut,StonePoint p) {
    return cut.x*p.x+cut.z*p.z-cut.level;
}

static Face clip(Face face,Cut cut) {
    Face result={0};
    for(int i=0;i<face.count;i++) {
        StonePoint a=face.vertices[i],b=face.vertices[(i+1)%face.count];
        double da=distance_to_cut(cut,a),db=distance_to_cut(cut,b);
        if(da<=0) result.vertices[result.count++]=a;
        if((da<0 && db>0) || (da>0 && db<0)) {
            double t=da/(da-db);
            result.vertices[result.count++]=(StonePoint){
                a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};
        }
    }
    return result;
}

static Face clip_piece(Face face,const Cut *cuts,int count) {
    for(int i=0;i<count && face.count>=3;i++) face=clip(face,cuts[i]);
    return face;
}

static int piece_cuts(unsigned count,unsigned element,Cut cuts[7]) {
    int n=0;
    for(unsigned other=0;other<count;other++) {
        if(other!=element) cuts[n++]=dividing_plane(count,element,other);
    }
    return n;
}

/* 分割轮廓的预计算重心 */
static const double piece_centers[35][2]={
    {-0x1.9268351317c02p-3,-0x1.99c4c86e19b26p-6}, {0x1.87f9ee10ddb71p-3,0x1.b2423b9236749p-6},
    {-0x1.fc39c4e95c70ap-3,0x1.ca1b83be169bap-5}, {0x1.71965bf5a39adp-5,-0x1.6c301a90e3dfep-3},
    {0x1.b3ffe18e10145p-3,0x1.f74dd9baec6f0p-4},
    {-0x1.0a9e3b3ba2577p-2,-0x1.c55d3f37fa5fap-4}, {0x1.eb93db6dcb49fp-4,-0x1.70220eb50ee7ep-3},
    {-0x1.f619f9c0c5d16p-4,0x1.7d6ccad9315e2p-3}, {0x1.0b6d833489fcbp-2,0x1.a7c78ecb289e8p-4},
    {-0x1.3d7b00a35d479p-2,-0x1.7afcd444c2ef4p-4}, {-0x1.3389f01e5b81dp-5,-0x1.758558a86b056p-3},
    {0x1.190f5c1ed2004p-2,-0x1.8eee32c25530bp-4}, {-0x1.97d1320e35389p-3,0x1.6b248075e6f5dp-3},
    {0x1.1d14cfa795a95p-3,0x1.78e334ff2fbdbp-3},
    {-0x1.42eefa2bfbd61p-2,-0x1.940e0c5ca9e1bp-4}, {-0x1.c16276e827272p-5,-0x1.78e296b198559p-3},
    {0x1.d691ec5d92c74p-3,-0x1.19ef38a7341ddp-3}, {-0x1.00f3e3b06837ep-2,0x1.3c84c08e58ce0p-3},
    {0x1.537a0a090882dp-8,0x1.a8ab0ea6edc0dp-3}, {0x1.242f9d03137fdp-2,0x1.f0371396af7ddp-4},
    {-0x1.6502535ce6a83p-2,-0x1.fd846c176ddc8p-5}, {-0x1.37914cbe6562dp-3,-0x1.934538fccd93ep-3},
    {0x1.4641e466b4c0ep-4,-0x1.71393bde6df4dp-3}, {0x1.42662d3f49bc8p-2,-0x1.839a65be6e9b8p-4},
    {-0x1.0348053236391p-2,0x1.4c778a68f627fp-3}, {-0x1.3d6fb8ce9d174p-7,0x1.62180ce99fbf4p-3},
    {0x1.02dbab722baa8p-2,0x1.4f0262d660617p-3},
    {-0x1.636f138003b08p-2,-0x1.1bdb29275e83ep-4}, {-0x1.4f6a851760a72p-3,-0x1.985599f74ca84p-3},
    {0x1.0718f01ed8c8ap-4,-0x1.64bb85d1ca47ep-3}, {0x1.2f9ab65b537e8p-2,-0x1.df21a4caf206ep-4},
    {-0x1.18b7bf7948032p-2,0x1.e68fc02c7a84cp-4}, {-0x1.7356feaaa4b09p-4,0x1.ce8d7dee699a4p-3},
    {0x1.f063536207e01p-4,0x1.5e6322e530d79p-3}, {0x1.61bdd8f08b116p-2,0x1.8f2e9e1f9407bp-4},
};

static StonePoint center_of_piece(unsigned count,unsigned element) {
    unsigned index=count*(count-1)/2-1+element;
    return (StonePoint){piece_centers[index][0],0,piece_centers[index][1]};
}

void qlcg_ore_boulder_center(unsigned count,unsigned element,float *x,float *z) {
    StonePoint center=piece_valid(count,element)?center_of_piece(count,element):(StonePoint){0};
    if(x) *x=(float)center.x;
    if(z) *z=(float)center.z;
}

static StonePoint foot(StonePoint p) {
    return (StonePoint){p.x*.86,0,p.z*.86};
}

static StonePoint layer(StonePoint p,double y) {
    return (StonePoint){p.x,y,p.z};
}

static void triangle(RockBuilder *b,StonePoint center,StonePoint a,StonePoint p,StonePoint q,LpRgb color) {
    const double pa[]={a.x-center.x,a.y,a.z-center.z};
    const double pb[]={p.x-center.x,p.y,p.z-center.z};
    const double pc[]={q.x-center.x,q.y,q.z-center.z};
    qlcg_rock_tri(b,pa,pb,pc,color,ROCK_MAT_SOLID);
}

static void panel(RockBuilder *b,StonePoint center,StonePoint a,StonePoint p,StonePoint q,StonePoint r,LpRgb color) {
    triangle(b,center,a,p,q,color);
    triangle(b,center,a,q,r,color);
}

static void seam_face(RockBuilder *b,StonePoint c,StonePoint a,StonePoint p,StonePoint q,StonePoint z,LpRgb color) {
    double dx=z.x-a.x,dz=z.z-a.z,length=hypot(dx,dz);
    double recess=length>0?fmin(.13,.009/length):0;
    StonePoint inside={.5*(a.x+z.x)-dz*recess,.25*(a.y+p.y+q.y+z.y),.5*(a.z+z.z)+dx*recess};
    triangle(b,c,a,p,inside,color);
    triangle(b,c,p,q,inside,color);
    triangle(b,c,q,z,inside,color);
    triangle(b,c,z,a,inside,color);
}

static void cut_side(RockBuilder *b,StonePoint c,StonePoint a,StonePoint z,int kind,LpRgb stone) {
    const LpRgb host[]={qlcg_lp_rgb(37,34,38),qlcg_lp_rgb(75,56,42),qlcg_lp_rgb(75,57,48)};
    const LpRgb seam[]={qlcg_lp_rgb(65,59,70),qlcg_lp_rgb(75,162,120),qlcg_lp_rgb(172,78,49)};
    StonePoint a0=layer(a,.064),z0=layer(z,.064);
    StonePoint a1=layer(a,.068+a.y*(.28+.16*a.x-.12*a.z));
    StonePoint z1=layer(z,.068+z.y*(.28+.16*z.x-.12*z.z));
    StonePoint a2=layer(a,a1.y+.25*(a.y-a1.y)),z2=layer(z,z1.y+.25*(z.y-z1.y));
    StonePoint a3=layer(a,a.y-.022),z3=layer(z,z.y-.022);
    LpRgb wall=kind<0?stone:host[kind],band=kind<0?stone:seam[kind];
    panel(b,c,foot(a),a0,z0,foot(z),stone);
    panel(b,c,a0,a1,z1,z0,wall);
    if(kind>=0) seam_face(b,c,a1,a2,z2,z1,band);
    else panel(b,c,a1,a2,z2,z1,band);
    panel(b,c,a2,a3,z3,z2,wall);
    panel(b,c,a3,a,z,z3,stone);
}

static bool along_cut(Cut cut,StonePoint a,StonePoint z) {
    return fabs(distance_to_cut(cut,a))<1e-8 && fabs(distance_to_cut(cut,z))<1e-8;
}

void qlcg_ore_boulder_build(int index,RockGeometry *out) {
    const int known=index-ROCK_ORE_BOULDER_BASE;
    if(known<0 || index>=ROCK_ORE_ARCH_BASE+ROCK_ORE_COUNT) return;
    unsigned count=2,element=(unsigned)known/ROCK_ORE_KINDS;
    while(element>=count) {element-=count;count++;}
    int kind=known%ROCK_ORE_KINDS;
    Cut cuts[7];
    int n=piece_cuts(count,element,cuts);
    StonePoint center=center_of_piece(count,element);
    static const uint8_t top[][3]={
        {0,1,8},{1,2,8},{2,3,8},{3,4,8},{4,5,9},{5,6,9},{6,7,9},{7,0,9},{0,8,9},{4,9,8}
    };
    const LpRgb rock[]={qlcg_lp_rgb(108,106,105),qlcg_lp_rgb(99,97,93),qlcg_lp_rgb(116,111,104)};
    RockBuilder b;
    qlcg_rock_builder_init(&b,NULL);
    for(unsigned i=0;i<sizeof(top)/sizeof(*top);i++) {
        StonePoint a=skin[top[i][0]],z=skin[top[i][1]],tip=skin[top[i][2]];
        Face outline=clip_piece((Face){.vertices={a,z,tip},.count=3},cuts,n);
        if(outline.count<3) continue;
        const StonePoint *p=outline.vertices;
        for(int j=1;j<outline.count-1;j++) {
            triangle(&b,center,p[0],p[j+1],p[j],rock[(i*5)%3]);
            triangle(&b,center,foot(p[0]),foot(p[j]),foot(p[j+1]),rock[1]);
        }
        Cut rim={z.z-a.z,a.x-z.x,0};
        rim.level=rim.x*a.x+rim.z*a.z;
        for(int j=0;j<outline.count;j++) {
            StonePoint u=p[j],v=p[(j+1)%outline.count];
            if(i<RIM_COUNT && along_cut(rim,u,v)) {
                cut_side(&b,center,u,v,-1,rock[i%3]);
                continue;
            }
            for(int k=0;k<n;k++) if(along_cut(cuts[k],u,v)) {
                cut_side(&b,center,u,v,kind,rock[i%3]);
                break;
            }
        }
    }
    qlcg_rock_build(&b,out);
    qlcg_rock_builder_free(&b);
}
