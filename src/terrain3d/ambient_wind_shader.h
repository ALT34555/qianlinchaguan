#ifndef QLCG_AMBIENT_WIND_SHADER_H
#define QLCG_AMBIENT_WIND_SHADER_H

#define QLCG_AMBIENT_WIND_DIRECTION "vec2(.74, -.67)"

#define QLCG_GRASS_WIND \
    "uniform vec4 uGrassPhase;\n" \
    "uniform float uGrassWind;\n" \
    "const vec2 qlcgGrassWindDirection = " QLCG_AMBIENT_WIND_DIRECTION ";\n" \
    "float qlcgGrassGust(vec2 position) {\n" \
    "    float along = dot(position, qlcgGrassWindDirection);\n" \
    "    float across = dot(position, vec2(.67, .74));\n" \
    "    float front = sin(.20 * along + uGrassPhase.x + .73 * sin(.105 * across + uGrassPhase.y));\n" \
    "    float envelope = .78 + .22 * sin(.07 * along + uGrassPhase.z);\n" \
    "    return smoothstep(-.28, .91, front) * envelope;\n" \
    "}\n"

#define QLCG_PLANT_WIND \
    "float qlcgPlantGust(float time, float yawSine) {\n" \
    "    float phase = .48 * yawSine;\n" \
    "    return .52 + .33 * sin(.94 * time + phase) + .15 * sin(1.83 * time - .5 * phase);\n" \
    "}\n" \
    "vec3 qlcgPlantBend(vec3 p, float flexHeight, float tilt) {\n" \
    "    vec2 dir = normalize(" QLCG_AMBIENT_WIND_DIRECTION ");\n" \
    "    float along = dot(p.xz, dir);\n" \
    "    float c = inversesqrt(1.0 + tilt * tilt), s = tilt * c;\n" \
    "    float shift = s * p.y + (c - 1.0) * along;\n" \
    "    vec3 delta = vec3(dir.x * shift, (c - 1.0) * p.y - s * along, dir.y * shift);\n" \
    "    return p + smoothstep(0.0, max(flexHeight, .002), p.y) * delta;\n" \
    "}\n"

#define QLCG_INSTANCED_PLANT_WIND \
    QLCG_PLANT_WIND \
    "vec3 qlcgPlantPose() {\n" \
    "    float c = cos(iRot), s = sin(iRot);\n" \
    "    vec3 p = aPos * iScale;\n" \
    "    p.xz = vec2(p.x*c - p.z*s, p.x*s + p.z*c);\n" \
    "    if (uEnable <= 0.0 || iLevel <= 0.0) return p;\n" \
    "    float response = 1.0 + .30 * uShrub + .65 * uGrass;\n" \
    "    float tilt = iLevel * (.004 + .0026 * iLevel) * response * qlcgPlantGust(uTime, s);\n" \
    "    return qlcgPlantBend(p, .20 * uHeight * iScale, tilt);\n" \
    "}\n"

#endif
