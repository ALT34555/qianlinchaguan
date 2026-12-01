/* 生成：祭坛建筑模型 */
static LpGeometry altar_meshes[36];
#include "temple/temple_0001/model_data.inc"
#include "temple/temple_0002/model_data.inc"
#include "temple/temple_0003/model_data.inc"
static const ExtraModel altar_models[]={
#include "temple/temple_0001/models.inc"
#include "temple/temple_0002/models.inc"
#include "temple/temple_0003/models.inc"
};
static const ExtraPack altar_packs[]={
{"temple_0001","尖角祭坛",0,12,shared_templates_7,4,0},
{"temple_0002","青铜祭坛",12,12,shared_templates_7,4,0},
{"temple_0003","白石祭坛",24,12,shared_templates_7,4,0}
};
