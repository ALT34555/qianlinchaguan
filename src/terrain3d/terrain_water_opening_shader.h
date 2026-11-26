#ifndef QLCG_TERRAIN_WATER_OPENING_SHADER_H
#define QLCG_TERRAIN_WATER_OPENING_SHADER_H
#define QLCG_CURTAIN_OPENINGS \
    "uniform int uOpeningCount;uniform vec4 uOpeningPath[8],uOpeningSpan[8];\n" \
    "bool freeFallOpening(vec3 p){\n" \
    " for(int i=0;i<uOpeningCount;i++){\n" \
    "   vec4 path=uOpeningPath[i],span=uOpeningSpan[i];vec2 d=p.xz-path.xy;\n" \
    "   float along=dot(d,path.zw),side=abs(dot(d,vec2(path.w,-path.z)))/span.x;\n" \
    "   if(side<1. && along>-.60+side*side && along<span.y*(1.-.15*side*side) && p.y>span.z+.12 && p.y<span.w+.50)return true;\n" \
    " }return false;}\n"
#endif
