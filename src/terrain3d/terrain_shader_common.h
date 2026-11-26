#ifndef QLCG_TERRAIN_SHADER_COMMON_H
#define QLCG_TERRAIN_SHADER_COMMON_H

#include "equipment_shaders.h"
#include "cloud_shaders.h"
#include "lot_grid_shader.h"

#define QLCG_AIM_VS \
    "uniform vec4 uAimTarget;\n" \
    "flat out float vAim;\n" \
    "float qlcgAimMatch(vec3 origin){\n" \
    "    return uAimTarget.w > 0.0 && all(lessThan(abs(origin - uAimTarget.xyz), vec3(.005))) ? 1.0 : 0.0;\n" \
    "}\n"
#define QLCG_TERRAIN_EDIT_SHADER \
    "uniform vec4 uEditShape,uEditEnds,uEditLimits;\n" \
    "float qlcgEditBox(vec2 p,vec2 a,vec2 b){\n" \
    "    vec2 q=abs(p-(a+b)*.5)-abs(b-a)*.5;\n" \
    "    return max(q.x,q.y);\n" \
    "}\n" \
    "float qlcgEditSegment(vec2 p,vec2 a,vec2 b,out float t){\n" \
    "    vec2 axis=b-a;\n" \
    "    t=clamp(dot(p-a,axis)/max(dot(axis,axis),.0001),0.0,1.0);\n" \
    "    return length(p-a-axis*t);\n" \
    "}\n" \
    "float qlcgEditAlpha(vec2 p){\n" \
    "    float shape=uEditShape.x;\n" \
    "    if(shape==0.0)return 0.0;\n" \
    "    vec2 a=uEditEnds.xy,b=uEditEnds.zw;\n" \
    "    float radius=uEditShape.y,bend=uEditShape.z,d,t;\n" \
    "    if(shape==2.0){\n" \
    "        d=qlcgEditBox(p,a,b);\n" \
    "    } else if(shape==4.0){\n" \
    "        vec2 axis=b-a;\n" \
    "        vec2 side=vec2(-axis.y,axis.x)/max(.01,length(axis));\n" \
    "        vec2 prev=a; d=1e20;\n" \
    "        for(int i=1;i<=4;i++){\n" \
    "            float f=float(i)*.25;\n" \
    "            vec2 next=mix(a,b,f)+side*(i==4?0.0:sin(f*6.2831853)*bend);\n" \
    "            d=min(d,qlcgEditSegment(p,prev,next,t)-radius);\n" \
    "            prev=next;\n" \
    "        }\n" \
    "    } else {\n" \
    "        float distance=qlcgEditSegment(p,a,b,t);\n" \
    "        d=(shape==3.0?abs(distance-sin(t*6.2831853)*bend):distance)-radius;\n" \
    "    }\n" \
    "    if(uEditLimits.z>uEditLimits.x)d=max(d,qlcgEditBox(p,uEditLimits.xy,uEditLimits.zw));\n" \
    "    float aa=max(fwidth(d),.0001);\n" \
    "    float line=1.0-smoothstep(aa*.55,aa*1.35,abs(d));\n" \
    "    float fill=(1.0-smoothstep(-aa*.5,aa*.5,d))*uEditShape.w;\n" \
    "    return max(line,fill);\n" \
    "}\n"
#define QLCG_ENHANCED_HIGHLIGHTS \
    "vec3 qlcgHighlight(vec3 color){\n" \
    "    float peak=max(color.r,max(color.g,color.b));\n" \
    "    float high=max(peak-0.75,0.0);\n" \
    "    return color*((0.75+0.25*high/(0.25+high))/max(peak,0.75));\n" \
    "}\n"
#define QLCG_CAVE_LIGHT_FACTORS \
    "float qlcgCaveAmbient(float sv){return mix(0.035,1.0,sv);}\n" \
    "float qlcgCaveSun(float sv){return smoothstep(0.06,0.65,sv);}\n"

#define QLCG_CAVE_SOIL_SHADER \
    "uniform sampler2D uCaveSoil;\n" \
    "uniform vec3 uCaveSoilUV;\n" \
    "vec3 qlcgCaveSediment(vec3 pos,vec3 normal){\n" \
    "    vec3 p=(pos+vec3(uCaveSoilUV.x,0.0,uCaveSoilUV.y))*uCaveSoilUV.z;\n" \
    "    vec3 weights=normal*normal;weights*=weights;weights/=max(dot(weights,vec3(1.0)),.0001);\n" \
    "    vec3 floorTile=texture(uCaveSoil,p.xz).rgb;\n" \
    "    vec3 wallX=texture(uCaveSoil,p.zy).rgb,wallZ=texture(uCaveSoil,p.xy).rgb;\n" \
    "    float value=dot(weights,vec3(wallX.g,floorTile.r,wallZ.g))-.5;\n" \
    "    float grit=2.0*dot(weights,vec3(wallX.b,floorTile.b,wallZ.b))-1.0;\n" \
    "    float silt=smoothstep(.25,.85,normal.y);\n" \
    "    vec3 clay=mix(vec3(1.01,1.0,.985),vec3(1.085,1.015,.89),silt);\n" \
    "    return mix(clay,vec3(1.04,1.06,1.07),max(grit,0.0))*(1.0+1.56*value+.39*grit);\n" \
    "}\n"

#define QLCG_ENHANCED_PROP_LIGHTING \
    QLCG_ENHANCED_HIGHLIGHTS \
    QLCG_CAVE_LIGHT_FACTORS \
    "uniform int   uEnhanced;\n" \
    "uniform vec3  uSunColor;\n" \
    "uniform vec3  uSkyAmb;\n" \
    "uniform vec3  uGroundAmb;\n" \
    "uniform float uWet;\n" \
    "uniform float uSnowAmt;\n" \
    "const float qlcgSnowStart = 0.55, qlcgSnowEnd = 0.92;\n" \
    "vec3 qlcgPropLight(vec3 albedo, float normalY, float diff, float vis, float snowCoverage, float sky){\n" \
    "    vec3 ambi = mix(uGroundAmb, uSkyAmb, clamp(normalY * 0.5 + 0.5, 0.0, 1.0)) * qlcgCaveAmbient(sky);\n" \
    "    vis *= qlcgCaveSun(sky);\n" \
    "    vec3 col = albedo * (ambi * 0.85 + uSunColor * (diff * 1.15 * vis));\n" \
    "    col *= (1.0 - 0.16 * uWet * smoothstep(0.15,0.65,sky));\n" \
    "    col = col * uLightScale * uTint;\n" \
    "    float snowMask = snowCoverage * uSnowAmt * 0.55 * smoothstep(0.30,0.80,sky);\n" \
    "    col = mix(col, vec3(0.90, 0.94, 1.00) * (ambi + uSunColor * 0.7 * vis) * uLightScale, snowMask);\n" \
    "    return qlcgHighlight(col);\n" \
    "}\n"

#endif
