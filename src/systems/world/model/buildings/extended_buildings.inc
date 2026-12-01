/* 扩展建筑模型汇总表 */
static LpGeometry extended_meshes[1124];
#include "house/house_2005/model_data.inc"
#include "house/house_3002/model_data.inc"
#include "house/house_3003/model_data.inc"
#include "house/house_3004/model_data.inc"
#include "house/house_3005/model_data.inc"
#include "temple/temple_0004/model_data.inc"
#include "temple/temple_1001/model_data.inc"
#include "temple/temple_1002/model_data.inc"
#include "temple/temple_1003/model_data.inc"
#include "temple/temple_1004/model_data.inc"
#include "tent/tent_2005/model_data.inc"
#include "tent/tent_2006/model_data.inc"
#include "tent/tent_2007/model_data.inc"
#include "tent/tent_1003/model_data.inc"
#include "tent/tent_1006/model_data.inc"
#include "tent/tent_1007/model_data.inc"
#include "tent/tent_0002/model_data.inc"
#include "tent/tent_0003/model_data.inc"
#include "tent/tent_0004/model_data.inc"
#include "house/house_0006/model_data.inc"
#include "house/house_0007/model_data.inc"
#include "house/house_1006/model_data.inc"
#include "house/house_1007/model_data.inc"
#include "house/house_2006/model_data.inc"
#include "house/house_2007/model_data.inc"
#include "house/house_3006/model_data.inc"
#include "house/house_3007/model_data.inc"
#include "house/house_4001/model_data.inc"
#include "house/house_4002/model_data.inc"
#include "house/house_4003/model_data.inc"
#include "house/house_4004/model_data.inc"
#include "house/house_4005/model_data.inc"
#include "house/house_4006/model_data.inc"
#include "house/house_4007/model_data.inc"
#include "house/house_5001/model_data.inc"
#include "house/house_5002/model_data.inc"
#include "house/house_5003/model_data.inc"
#include "house/house_5004/model_data.inc"
#include "house/house_5005/model_data.inc"
#include "house/house_5006/model_data.inc"
#include "house/house_5007/model_data.inc"
static const ExtraModel extended_models[]={
#include "house/house_2005/models.inc"
#include "house/house_3002/models.inc"
#include "house/house_3003/models.inc"
#include "house/house_3004/models.inc"
#include "house/house_3005/models.inc"
#include "temple/temple_0004/models.inc"
#include "temple/temple_1001/models.inc"
#include "temple/temple_1002/models.inc"
#include "temple/temple_1003/models.inc"
#include "temple/temple_1004/models.inc"
#include "tent/tent_2005/models.inc"
#include "tent/tent_2006/models.inc"
#include "tent/tent_2007/models.inc"
#include "tent/tent_1003/models.inc"
#include "tent/tent_1006/models.inc"
#include "tent/tent_1007/models.inc"
#include "tent/tent_0002/models.inc"
#include "tent/tent_0003/models.inc"
#include "tent/tent_0004/models.inc"
#include "house/house_0006/models.inc"
#include "house/house_0007/models.inc"
#include "house/house_1006/models.inc"
#include "house/house_1007/models.inc"
#include "house/house_2006/models.inc"
#include "house/house_2007/models.inc"
#include "house/house_3006/models.inc"
#include "house/house_3007/models.inc"
#include "house/house_4001/models.inc"
#include "house/house_4002/models.inc"
#include "house/house_4003/models.inc"
#include "house/house_4004/models.inc"
#include "house/house_4005/models.inc"
#include "house/house_4006/models.inc"
#include "house/house_4007/models.inc"
#include "house/house_5001/models.inc"
#include "house/house_5002/models.inc"
#include "house/house_5003/models.inc"
#include "house/house_5004/models.inc"
#include "house/house_5005/models.inc"
#include "house/house_5006/models.inc"
#include "house/house_5007/models.inc"
};
static const ExtraPack extended_packs[]={
{"house_2005","红瓦砖房",0,23,shared_templates_5,12,0},
{"house_3002","水阁庄园",23,30,shared_templates_0,201,0,.special_unit=28},
{"house_3003","绿洲庄园",53,29,shared_templates_0,201,0,.special_unit=26},
{"house_3004","海风庄园",82,30,shared_templates_0,201,0,.special_unit=27},
{"house_3005","红瓦庄园",112,29,shared_templates_0,201,0,.special_unit=25},
{"temple_0004","血腥祭坛",141,12,shared_templates_7,4,0},
{"temple_1001","天地祭坛",153,12,shared_templates_7,4,0},
{"temple_1002","黄金祭坛",165,12,shared_templates_7,4,0},
{"temple_1003","高山祭坛",177,12,shared_templates_7,4,0},
{"temple_1004","战神祭坛",189,12,shared_templates_7,4,0},
{"tent_2005","行商大营",201,19,shared_templates_1,13,8,.special_unit=10},
{"tent_2006","侠客会盟营",220,19,shared_templates_1,13,8,.special_unit=11},
{"tent_2007","弦歌演艺营",239,19,shared_templates_1,13,8,.special_unit=10},
{"tent_1003","沙地行军营帐",258,26,shared_templates_1,13,8,extended_doors_13},
{"tent_1006","云游侠客行营",284,11,shared_templates_8,10,5},
{"tent_1007","吟游诗人行营",295,11,shared_templates_8,10,5},
{"tent_0002","游猎行帐营地",306,11,shared_templates_8,10,5},
{"tent_0003","逐水耕作营地",317,11,shared_templates_8,10,5},
{"tent_0004","漂舟渔营",328,11,shared_templates_8,10,5},
{"house_0006","竹篷行舍",339,16,shared_templates_2,13,0},
{"house_0007","暮帷小舍",355,16,shared_templates_2,13,0},
{"house_1006","听竹客舍",371,24,shared_templates_3,13,0},
{"house_1007","弦灯居",395,24,shared_templates_3,13,0},
{"house_2006","青篁会馆",419,24,shared_templates_6,20,0,.distinct_yards=true},
{"house_2007","棱光艺馆",443,24,shared_templates_6,20,0},
{"house_3006","听风山庄",467,29,shared_templates_0,201,0,.distinct_yards=true},
{"house_3007","星弦庄园",496,29,shared_templates_0,201,0},
{"house_4001","田家大院",525,36,.manor=1},
{"house_4002","曲水别院",561,38,.manor=2},
{"house_4003","沙泉庭院",599,37,.manor=3},
{"house_4004","望潮别院",636,38,.manor=4},
{"house_4005","朱瓦深院",674,37,.manor=5},
{"house_4006","竹溪别院",711,37,.manor=6},
{"house_4007","星弦高阁",748,38,.manor=7},
{"house_5001","丰谷田庄",786,47,.manor=8},
{"house_5002","河埠大宅",833,49,.manor=9},
{"house_5003","渠首大院",882,48,.manor=10},
{"house_5004","海港公馆",930,49,.manor=11},
{"house_5005","窑坊大院",979,48,.manor=12},
{"house_5006","云岭山庄",1027,48,.manor=13},
{"house_5007","星仪学馆",1075,49,.manor=14}
};
