#include "road_textures.h"
#include "core/png_image.h"
#include <stdlib.h>

enum {
    ROAD_ATLAS_WIDTH = 1024,
    ROAD_ATLAS_HEIGHT = 128,
    /* 4级时外侧U命中边纹素中心 */
    ROAD_ATLAS_MAX_LEVEL = 4,
    ROAD_COLOR_UNIT = 8,
    ROAD_NORMAL_UNIT = 9
};

static GLuint road_load_atlas(const wchar_t *path) {
    int width, height;
    uint8_t *pixels = NULL;
    if (!qlcg_png_load_bgra(path, &pixels, &width, &height)) return 0;
    if (width != ROAD_ATLAS_WIDTH || height != ROAD_ATLAS_HEIGHT) {
        free(pixels);
        return 0;
    }

    qlcg_gl_bgra_to_rgba(pixels, (size_t)width * height);
    GLuint texture = 0;
    glGenTextures(1, &texture);
    if (texture) {
        GLint previous, row_length, skip_rows, skip_pixels;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
        glGetIntegerv(GL_UNPACK_ROW_LENGTH, &row_length);
        glGetIntegerv(GL_UNPACK_SKIP_ROWS, &skip_rows);
        glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &skip_pixels);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, ROAD_ATLAS_MAX_LEVEL);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        glGenerateMipmap(GL_TEXTURE_2D);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, row_length);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, skip_rows);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, skip_pixels);
        glBindTexture(GL_TEXTURE_2D, (GLuint)previous);
    }
    free(pixels);
    return texture;
}

bool qlcg_road_textures_load(RoadTextures *textures, bool with_normal) {
    if (!textures->color) {
        textures->color = road_load_atlas(L"src/systems/world/model/road/road_color.png");
    }
    if (textures->color && with_normal && !textures->normal) {
        textures->normal = road_load_atlas(L"src/systems/world/model/road/road_normal.png");
    }
    return textures->color && (!with_normal || textures->normal);
}

void qlcg_road_textures_release(RoadTextures *textures) {
    if (textures->color) glDeleteTextures(1, &textures->color);
    if (textures->normal) glDeleteTextures(1, &textures->normal);
    *textures = (RoadTextures){0};
}

void qlcg_road_textures_bind(const RoadTextures *textures, GLint color_uniform, GLint normal_uniform) {
    GLint active;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
    if (color_uniform >= 0) {
        glActiveTexture(GL_TEXTURE0 + ROAD_COLOR_UNIT);
        glBindTexture(GL_TEXTURE_2D, textures->color);
        glUniform1i(color_uniform, ROAD_COLOR_UNIT);
    }
    if (normal_uniform >= 0) {
        glActiveTexture(GL_TEXTURE0 + ROAD_NORMAL_UNIT);
        glBindTexture(GL_TEXTURE_2D, textures->normal);
        glUniform1i(normal_uniform, ROAD_NORMAL_UNIT);
    }
    glActiveTexture((GLenum)active);
}
