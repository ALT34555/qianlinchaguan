#include "terrain3d/road_textures.h"
#include "core/png_image.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    ROAD_ATLAS_WIDTH = 1024,
    ROAD_ATLAS_HEIGHT = 128,
    /* 7级收敛至单格1x1，禁跨格混色 */
    ROAD_ATLAS_MAX_LEVEL = 7,
    ROAD_COLOR_UNIT = 8
};

static bool road_upload_mips(const uint8_t *base, int width, int height) {
    uint8_t *prev = malloc((size_t)width * height * 4);
    uint8_t *next = malloc((size_t)(width / 2) * (height / 2) * 4);
    if (!prev || !next) {
        free(prev);
        free(next);
        return false;
    }
    memcpy(prev, base, (size_t)width * height * 4);
    int pw = width, ph = height;
    for (int level = 1; level <= ROAD_ATLAS_MAX_LEVEL; level++) {
        int nw = pw / 2, nh = ph / 2, ptw = pw / 8, ntw = nw / 8;
        for (int tile = 0; tile < 8; tile++) {
            for (int y = 0; y < nh; y++) {
                int y0 = (2 * y) % ph, y1 = (2 * y + 1) % ph;
                for (int x = 0; x < ntw; x++) {
                    int x0 = tile * ptw + 2 * x;
                    int x1 = tile * ptw + (2 * x + 1 < ptw ? 2 * x + 1 : ptw - 1);
                    const uint8_t *p00 = prev + ((size_t)y0 * pw + x0) * 4;
                    const uint8_t *p10 = prev + ((size_t)y0 * pw + x1) * 4;
                    const uint8_t *p01 = prev + ((size_t)y1 * pw + x0) * 4;
                    const uint8_t *p11 = prev + ((size_t)y1 * pw + x1) * 4;
                    uint8_t *dst = next + ((size_t)y * nw + tile * ntw + x) * 4;
                    for (int c = 0; c < 4; c++)
                        dst[c] = (uint8_t)((p00[c] + p10[c] + p01[c] + p11[c] + 2) >> 2);
                }
            }
        }
        glTexImage2D(GL_TEXTURE_2D, level, GL_RGBA8, nw, nh, 0, GL_RGBA, GL_UNSIGNED_BYTE, next);
        memcpy(prev, next, (size_t)nw * nh * 4);
        pw = nw;
        ph = nh;
    }
    free(prev);
    free(next);
    return true;
}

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
        if (qlcg_gl_caps.max_anisotropy > 1.0f)
            glTexParameterf(GL_TEXTURE_2D, 0x84FE, fminf(8.0f, qlcg_gl_caps.max_anisotropy));
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        if (road_upload_mips(pixels, width, height)) {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, ROAD_ATLAS_MAX_LEVEL);
        } else {
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 4);
            glGenerateMipmap(GL_TEXTURE_2D);
        }
        glPixelStorei(GL_UNPACK_ROW_LENGTH, row_length);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, skip_rows);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, skip_pixels);
        glBindTexture(GL_TEXTURE_2D, (GLuint)previous);
    }
    free(pixels);
    return texture;
}

bool qlcg_road_textures_load(RoadTextures *textures) {
    if (!textures->color) {
        textures->color = road_load_atlas(L"content/assets/sprites/road/road_color.png");
    }
    return textures->color!=0;
}

void qlcg_road_textures_release(RoadTextures *textures) {
    if (textures->color) glDeleteTextures(1, &textures->color);
    *textures = (RoadTextures){0};
}

void qlcg_road_textures_bind(const RoadTextures *textures, GLint color_uniform) {
    if (color_uniform<0) return;
    GLint active;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
    glActiveTexture(GL_TEXTURE0 + ROAD_COLOR_UNIT);
    glBindTexture(GL_TEXTURE_2D, textures->color);
    glUniform1i(color_uniform, ROAD_COLOR_UNIT);
    glActiveTexture((GLenum)active);
}
