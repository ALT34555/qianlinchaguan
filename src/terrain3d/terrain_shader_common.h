#ifndef QLCG_TERRAIN_SHADER_COMMON_H
#define QLCG_TERRAIN_SHADER_COMMON_H

#include "equipment_shaders.h"
#include "cloud_shaders.h"
#include "lot_grid_shader.h"
#include "build_zone_shader.h"

/* 屏幕导数求面法线并依绕序校正 */
#define QLCG_FACET_NORMAL \
    "vec3 qlcgFacetNormal(vec3 position) {\n" \
    "    vec3 n=cross(dFdx(position),dFdy(position));\n" \
    "    float length2=dot(n,n);\n" \
    "    if(!(length2>1e-30)) return vec3(0.0,1.0,0.0);\n" \
    "    return n*inversesqrt(length2)*(gl_FrontFacing?1.0:-1.0);\n" \
    "}\n"

#define QLCG_SHADOW_RANGE \
    "uniform vec4 uShadowRange;\n" \
    "float qlcgShadowWeight(vec2 p) {\n" \
    "    float r = uShadowRange.z;\n" \
    "    if (r <= 0.0) return 0.0;\n" \
    "    vec2 d = p - uShadowRange.xy;\n" \
    "    float inner = max(0.0, r - 8.0);\n" \
    "    return 1.0 - smoothstep(inner * inner, r * r, dot(d, d));\n" \
    "}\n"

#define QLCG_TERRAIN_SHADOW \
    "uniform mat4 uTerrainShadowVP;\n" \
    "uniform highp sampler2DShadow uTerrainShadowTex;\n" \
    "uniform int uTerrainShadowOn;\n" \
    "uniform vec4 uTerrainShadowParams;\n" \
    "float qlcgTerrainShadow(vec3 wp, vec3 n) {\n" \
    "    if (uTerrainShadowOn == 0) return 1.0;\n" \
    "    vec3 sp = wp + n * uTerrainShadowParams.w;\n" \
    "    vec3 pt = (uTerrainShadowVP * vec4(sp, 1.0)).xyz * .5 + .5;\n" \
    "    vec2 edge = abs(pt.xy * 2.0 - 1.0);\n" \
    "    float d = max(edge.x, edge.y);\n" \
    "    if (d >= 1.0 || pt.z <= 0.0 || pt.z >= 1.0) return 1.0;\n" \
    "    float stepUv = uTerrainShadowParams.x * 1.15;\n" \
    "    float bias = .00055 * uTerrainShadowParams.y;\n" \
    "    float sum = 0.0;\n" \
    "    for (int i = -1; i <= 1; i++)\n" \
    "        for (int j = -1; j <= 1; j++)\n" \
    "            sum += texture(uTerrainShadowTex, vec3(pt.xy + vec2(float(i), float(j)) * stepUv, pt.z - bias));\n" \
    "    float vis = mix(sum / 9.0, 1.0, smoothstep(.84, 1.0, d));\n" \
    "    return mix(1.0, vis, uTerrainShadowParams.z);\n" \
    "}\n"

/* 合并相邻的帐篷滤波权重 */
#define QLCG_SURFACE_SHADOWS \
    QLCG_SHADOW_RANGE \
    QLCG_TERRAIN_SHADOW \
    "uniform mat4 uShadowVP, uShadowNearVP;\n" \
    "uniform highp sampler2DShadow uShadowTex, uShadowNearTex;\n" \
    "uniform int uShadowOn;\n" \
    "uniform vec2 uShadowTexel;\n" \
    "float qlcgNearShadowRow(vec3 x, float y, float depth, vec3 w) {\n" \
    "    return dot(w, vec3(texture(uShadowNearTex, vec3(x.x, y, depth)),\n" \
    "                       texture(uShadowNearTex, vec3(x.y, y, depth)),\n" \
    "                       texture(uShadowNearTex, vec3(x.z, y, depth))));\n" \
    "}\n" \
    "float qlcgNearShadow(vec3 p) {\n" \
    "    vec2 cell = p.xy / uShadowTexel - .5;\n" \
    "    vec2 f = fract(cell), base = (floor(cell) + .5) * uShadowTexel;\n" \
    "    vec2 a = 3.0 - 2.0 * f, b = 1.0 + 2.0 * f;\n" \
    "    vec3 wx = vec3(a.x, 5.0, b.x) / 9.0;\n" \
    "    vec3 wy = vec3(a.y, 5.0, b.y) / 9.0;\n" \
    "    vec2 lo = base + (-2.0 + (2.0 - f) / a) * uShadowTexel;\n" \
    "    vec2 mid = base + ((2.0 + f) / 5.0) * uShadowTexel;\n" \
    "    vec2 hi = base + (2.0 + f / b) * uShadowTexel;\n" \
    "    vec3 x = vec3(lo.x, mid.x, hi.x);\n" \
    "    float d = p.z - .00025;\n" \
    "    return dot(wy, vec3(qlcgNearShadowRow(x, lo.y, d, wx),\n" \
    "                        qlcgNearShadowRow(x, mid.y, d, wx),\n" \
    "                        qlcgNearShadowRow(x, hi.y, d, wx)));\n" \
    "}\n" \
    "float qlcgDetailShadow(vec3 wp, float weight) {\n" \
    "    if (uShadowOn == 0 || weight <= 0.0) return 1.0;\n" \
    "    vec3 pn = (uShadowNearVP * vec4(wp, 1.0)).xyz * .5 + .5;\n" \
    "    vec2 nearEdge = abs(pn.xy * 2.0 - 1.0);\n" \
    "    float nearDist = max(nearEdge.x, nearEdge.y);\n" \
    "    bool inNear = nearDist < 1.0 && pn.z > 0.0 && pn.z < 1.0;\n" \
    "    float farVis = 1.0;\n" \
    "    if (!inNear || nearDist > .82) {\n" \
    "        vec3 pc = (uShadowVP * vec4(wp, 1.0)).xyz * .5 + .5;\n" \
    "        vec2 farEdge = abs(pc.xy * 2.0 - 1.0);\n" \
    "        float farDist = max(farEdge.x, farEdge.y);\n" \
    "        if (farDist < 1.0 && pc.z > 0.0 && pc.z < 1.0) {\n" \
    "            float sum = 0.0;\n" \
    "            for (int i = -1; i <= 1; i++)\n" \
    "                for (int j = -1; j <= 1; j++)\n" \
    "                    sum += texture(uShadowTex, vec3(pc.xy + vec2(float(i), float(j)) * uShadowTexel, pc.z - .0012*uShadowRange.w));\n" \
    "            farVis = mix(sum / 9.0, 1.0, smoothstep(.84, 1.0, farDist));\n" \
    "        }\n" \
    "    }\n" \
    "    float vis = inNear ? mix(qlcgNearShadow(pn), farVis, smoothstep(.82, 1.0, nearDist)) : farVis;\n" \
    "    return mix(1.0, vis, weight);\n" \
    "}\n" \
    "float qlcgShadow(vec3 wp,vec3 face) {\n" \
    "    return min(qlcgDetailShadow(wp,qlcgShadowWeight(wp.xz)),qlcgTerrainShadow(wp,face));\n" \
    "}\n"

#define QLCG_BUILDING_FRAG_INPUTS \
    "flat in int vBuildingMaterial,vSurfaceMaterial,vSurfaceKind,vSurfaceTexture;\n" \
    "in vec3 vSurfacePos;flat in vec4 vMaterialResponse;flat in float vTextureDepth;in float vSurfaceOpacity;\n" \
    "uniform bool uSurfaceBlend;\n"

#define QLCG_POLISHED_GLASS \
    "flat in float vPolishedGlass;\n" \
    "uniform vec3 uGlassHorizon,uGlassZenith;\n" \
    "vec3 qlcgPolishedGlass(vec3 base,vec3 normal,vec3 view,vec3 sun){\n" \
    "    vec3 reflected=reflect(-view,normal);\n" \
    "    float f=1.0-clamp(dot(view,normal),0.0,1.0),f2=f*f;\n" \
    "    float fresnel=.075+.79*f2*f2*f;\n" \
    "    vec3 sky=mix(uGlassHorizon,uGlassZenith,smoothstep(-.12,.88,reflected.y));\n" \
    "    float glint=pow(max(dot(reflected,sun),0.0),112.0)*smoothstep(-.02,.10,sun.y);\n" \
    "    return mix(base,sky,fresnel)+vec3(1.0,.94,.84)*glint*.38;\n" \
    "}\n"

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
    "    float high=max(peak-0.82,0.0);\n" \
    "    return color*((0.82+0.18*high/(0.18+high))/max(peak,0.82));\n" \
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
    "uniform vec3  uSunColor, uTwilightLight, uTwilightDir;\n" \
    "uniform vec3  uSkyAmb;\n" \
    "uniform vec3  uGroundAmb;\n" \
    "uniform float uWet;\n" \
    "uniform float uSnowAmt;\n" \
    "const float qlcgSnowStart = 0.55, qlcgSnowEnd = 0.92;\n" \
    "vec3 qlcgPropLight(vec3 albedo, float normalY, float diff, float vis, float snowCoverage, float sky){\n" \
    "    vec3 ambi = mix(uGroundAmb, uSkyAmb, clamp(normalY * 0.5 + 0.5, 0.0, 1.0)) * qlcgCaveAmbient(sky);\n" \
    "    vis *= qlcgCaveSun(sky);\n" \
    "    float tw = max(normalY * uTwilightDir.y + 0.42, 0.0);\n" \
    "    vec3 col = albedo * (ambi * 0.85 + uSunColor * (diff * 1.15 * vis) + uTwilightLight * (tw * vis));\n" \
    "    col *= (1.0 - 0.16 * uWet * smoothstep(0.15,0.65,sky));\n" \
    "    col = col * uLightScale * uTint;\n" \
    "    float snowMask = snowCoverage * uSnowAmt * 0.55 * smoothstep(0.30,0.80,sky);\n" \
    "    col = mix(col, vec3(0.90, 0.94, 1.00) * (ambi + uSunColor * 0.7 * vis) * uLightScale, snowMask);\n" \
    "    return qlcgHighlight(col);\n" \
    "}\n"

#endif
