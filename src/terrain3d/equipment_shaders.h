#ifndef QLCG_EQUIPMENT_SHADERS_H
#define QLCG_EQUIPMENT_SHADERS_H

#define QLCG_EQUIPMENT_VISION \
    "uniform vec4 uLotLights[4];\n" \
    "uniform int uLotLightCount;\n" \
    "uniform vec4 uEquipmentBeam;\n" \
    "uniform float uEquipmentBeamRange;\n" \
    "uniform vec3 uEquipmentOriginDelta;\n" \
    "uniform float uEquipmentNightVision, uEquipmentAquaticVision;\n" \
    "float qlcgWaterFog(float dist) {\n" \
    "    return clamp((dist - 1.0) / mix(35.0, 150.0, uEquipmentAquaticVision), 0.0, 1.0);\n" \
    "}\n" \
    "vec3 qlcgNightVision(vec3 col) {\n" \
    "    if (uEquipmentNightVision <= 0.0) return col;\n" \
    "    vec3 lifted = sqrt(max(col, vec3(0.0))) * vec3(0.76, 1.14, 0.85) + vec3(0.015, 0.036, 0.018);\n" \
    "    return mix(col, lifted, 0.84 * uEquipmentNightVision);\n" \
    "}\n" \
    "vec3 qlcgLotLight(vec3 col,vec3 ray){\n" \
    "    if(uLotLightCount==0) return col;\n" \
    "    vec3 n=cross(dFdx(ray),dFdy(ray));\n" \
    "    vec3 reflectance=0.22+min(vec3(0.78),2.5*sqrt(max(col,vec3(0.0))));\n" \
    "    for(int i=0;i<4;i++) {\n" \
    "        if(i>=uLotLightCount) break;\n" \
    "        vec3 delta=uLotLights[i].xyz-ray;float d2=dot(delta,delta);\n" \
    "        float glow=1.0-smoothstep(0.3,6.0,sqrt(d2));\n" \
    "        float strength=uLotLights[i].w;\n" \
    "        if(strength<0.0){\n" \
    "            float facing=clamp(dot(n,delta)*inversesqrt(max(1e-18,d2*dot(n,n))),0.0,1.0);\n" \
    "            float falloff=glow*(0.28+0.72*facing)/(1.0+1.20*d2);\n" \
    "            col+=vec3(1.0,0.48,0.16)*reflectance*falloff*(-strength);\n" \
    "        }else col+=vec3(0.56,0.24,0.075)*glow*glow*strength;\n" \
    "    }\n" \
    "    return col;\n" \
    "}\n" \
    "vec3 qlcgEquipmentLight(vec3 col, vec3 ray, float dist) {\n" \
    "    col=qlcgLotLight(col,ray);\n" \
    "    ray -= uEquipmentOriginDelta;dist = length(ray);\n" \
    "    float range = uEquipmentBeamRange > 0.5 ? uEquipmentBeamRange : 3.0;\n" \
    "    if (uEquipmentBeam.w > 0.0 && dist < range) {\n" \
    "        float aim = dot(ray, uEquipmentBeam.xyz) / max(dist, 0.001);\n" \
    "        float beam = uEquipmentBeam.w * smoothstep(0.77, 0.94, aim) * (1.0 - smoothstep(range * 0.30, range, dist));\n" \
    "        float boost = smoothstep(3.5, 10.0, range) * 0.06;\n" \
    "        vec3 warm = sqrt(max(col, vec3(0.0))) * vec3(1.0, 0.90, 0.74) + vec3(0.11, 0.085, 0.055) + vec3(boost, boost * 0.85, boost * 0.65);\n" \
    "        col = mix(col, max(col, warm), beam);\n" \
    "    }\n" \
    "    return qlcgNightVision(col);\n" \
    "}\n"

#endif
