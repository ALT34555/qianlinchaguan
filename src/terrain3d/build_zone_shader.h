#ifndef QLCG_BUILD_ZONE_SHADER_H
#define QLCG_BUILD_ZONE_SHADER_H

#define QLCG_BUILD_ZONE_SHADER \
    "uniform int uBuildZoneMode;\n" \
    "uniform sampler2D uBuildZones;\n" \
    "uniform vec2 uBuildZoneOrigin;\n" \
    "uniform vec3 uBuildZonePalette[7];\n" \
    "int qlcgBuildMaterial(vec2 position){\n" \
    "    if(uBuildZoneMode==0)return 7;\n" \
    "    ivec2 metre=ivec2(floor(position-uBuildZoneOrigin));\n" \
    "    ivec2 pixel=metre>>1;\n" \
    "    if(any(lessThan(pixel,ivec2(0))) || any(greaterThanEqual(pixel,textureSize(uBuildZones,0))))return 0;\n" \
    "    int channel=(metre.x&1)+2*(metre.y&1);\n" \
    "    return int(texelFetch(uBuildZones,pixel,0)[channel]*255.0+.5);\n" \
    "}\n" \
    "vec3 qlcgBuildClay(int material,vec3 normal,vec3 sun){\n" \
    "    float shade=.55+.30*max(dot(normalize(normal),sun),0.0)+.15*clamp(normal.y,0.0,1.0);\n" \
    "    return uBuildZonePalette[clamp(material,0,6)]*shade;\n" \
    "}\n" \
    "float qlcgBuildGrid(vec2 position){\n" \
    "    vec2 cell=abs(fract((position-uBuildZoneOrigin)/32.0+.5)-.5)*32.0;\n" \
    "    vec2 px=clamp(fwidth(position),vec2(.025),vec2(8.0));\n" \
    "    vec2 line=vec2(1.0)-smoothstep(px*.33,px*1.25,cell);\n" \
    "    return max(line.x,line.y);\n" \
    "}\n" \
    "bool qlcgBuildGround(int material,vec3 normal,vec3 sun,float grid,out vec3 color){\n" \
    "    if(material==0){\n" \
    "        if(grid<.27)discard;\n" \
    "        color=mix(vec3(.48,.53,.57),vec3(.29,.35,.40),grid);return true;\n" \
    "    }\n" \
    "    if(material>=7)return false;\n" \
    "    color=qlcgBuildClay(material,normal,sun);\n" \
    "    if(uBuildZoneMode==2)color*=1.0-.27*grid;\n" \
    "    return true;\n" \
    "}\n"

#endif
