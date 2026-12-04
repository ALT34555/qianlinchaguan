#ifdef _WIN32
#include "platform/win32/native.h"
#include "ui/ui_core.h"
#include <stdlib.h>

void qlcg_platform_teacup(UiContext *ui, const wchar_t *path) {
    uint8_t *buf = NULL;
    int w = 0, h = 0;
    if (!win32_wic_decode_png(path, true, 512, 512, &buf, &w, &h)) return;
    glBindTexture(GL_TEXTURE_2D, ui->atlas_tex);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 4, 4, (GLsizei)w, (GLsizei)h,
                    GL_RGBA, GL_UNSIGNED_BYTE, buf);
    ui->has_teacup = true;
    ui->cup_w  = w;
    ui->cup_h  = h;
    ui->cup_u0 = 4.0f / (float)UI_ATLAS_W;
    ui->cup_v0 = 4.0f / (float)UI_ATLAS_H;
    ui->cup_u1 = (float)(4 + w) / (float)UI_ATLAS_W;
    ui->cup_v1 = (float)(4 + h) / (float)UI_ATLAS_H;
    ui->shelf_y = h + 12;
    free(buf);
}

bool ui_load_png_texture(const wchar_t *path, GLuint *tex, int *out_w, int *out_h) {
    uint8_t *buf = NULL;
    int w = 0, h = 0;
    if (!win32_wic_decode_png(path, true, 0, 0, &buf, &w, &h)) return false;
    glGenTextures(1, tex);
    glBindTexture(GL_TEXTURE_2D, *tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    /* 转换与上传格式一致 */
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei)w, (GLsizei)h, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, buf);
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
    free(buf);
    return true;
}
#endif
