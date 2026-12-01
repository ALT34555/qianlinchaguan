#ifndef QLCG_AMBIENT_WIND_SHADER_H
#define QLCG_AMBIENT_WIND_SHADER_H

#define QLCG_GRASS_WIND \
    "uniform vec4 uGrassPhase;\n" \
    "uniform float uGrassWind;\n" \
    "const vec2 qlcgGrassWindDirection = vec2(.74, -.67);\n" \
    "float qlcgGrassGust(vec2 position) {\n" \
    "    float along = dot(position, qlcgGrassWindDirection);\n" \
    "    float across = dot(position, vec2(.67, .74));\n" \
    "    float front = sin(.20 * along + uGrassPhase.x + .73 * sin(.105 * across + uGrassPhase.y));\n" \
    "    float envelope = .78 + .22 * sin(.07 * along + uGrassPhase.z);\n" \
    "    return smoothstep(-.28, .91, front) * envelope;\n" \
    "}\n"

#endif
