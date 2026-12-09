#ifndef QLCG_ROOF_SHAPE_H
#define QLCG_ROOF_SHAPE_H

#include <stdbool.h>
#include <stdint.h>

enum { ROOF_SAMPLE, ROOF_SHED, ROOF_GABLE, ROOF_PYRAMID, ROOF_FLAT };
enum { ROOF_END=4, ROOF_FACE_COUNT=6, ROOF_MANUAL_WIDTH=1, ROOF_MANUAL_DEPTH=2 };
enum { ROOF_EAVE_MAX_CM=400, ROOF_CLIP_MAX=12 };

typedef struct {
    uint16_t width,height,depth,eave;
    uint8_t shape,face,column,row,manual,finish;
} QlcgRoofSpec;

typedef struct {
    double origin[3],across[3],up[3],normal[3];
    double width,length,top_left,top_right;
} QlcgRoofFace;

typedef struct { double u,v,relief; } QlcgRoofPoint;

bool qlcg_roof_face(const QlcgRoofSpec *spec,int side,QlcgRoofFace *out);
void qlcg_roof_point(const QlcgRoofFace *face,QlcgRoofPoint p,double out[3]);
int qlcg_roof_clip(const QlcgRoofFace *face,QlcgRoofPoint polygon[ROOF_CLIP_MAX],int count);
int qlcg_roof_cell(const QlcgRoofFace *face,int column,int row,QlcgRoofPoint polygon[ROOF_CLIP_MAX]);
bool qlcg_roof_hit(const QlcgRoofFace *face,const double origin[3],const double ray[3],
                   double *distance,int *column,int *row);
#endif
