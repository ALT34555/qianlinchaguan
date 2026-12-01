/* planet_sphere */
#include "planet_macro.h"
#include "world_internal.h"
#include "../../core/math_util.h"
#include "platform/platform.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

void rotate_vec3(const float v[3], const float k[3], float a, float out[3]) {
    float ca = cosf(a), sa = sinf(a);
    float d = qlcg_dot3(k, v);
    float cx[3];
    qlcg_cross3(k, v, cx);
    for (int i = 0; i < 3; ++i) {
        out[i] = v[i] * ca + cx[i] * sa + k[i] * d * (1.0f - ca);
    }
    qlcg_unit3(out);
}

/* 构建球面网格与八邻域弧长 */
void build_sphere_grid(MacroWorld *w) {
    int cols = w->columns, rows = w->rows;
    static const int dxs[8] = {-1,1,0,0,-1,1,-1,1};
    static const int dys[8] = {0,0,-1,1,-1,-1,1,1};
    if (qlcg_world_flat(w)) {
        float cell = w->circumference / cols;
        float flat_area = cell * cell / 1e6f;
        float diag_len = cell * 1.41421356f;
        for (int y = 0; y < rows; y++) {
            float pz = (2.0f * y + 1) / rows - 1;
            for (int x = 0; x < cols; x++) {
                int i = y * cols + x;
                w->points[i * 3] = (2.0f * x + 1) / cols - 1;
                w->points[i * 3 + 1] = 0;
                w->points[i * 3 + 2] = pz;
                w->areas[i] = flat_area;
                for (int d = 0; d < 8; d++) {
                    int nx = qlcg_clampi(x + dxs[d], 0, cols - 1);
                    int ny = qlcg_clampi(y + dys[d], 0, rows - 1);
                    w->neighbors[i * 8 + d] = ny * cols + nx;
                    w->lengths[i * 8 + d] = d < 4 ? cell : diag_len;
                }
            }
        }
        return;
    }
    const double pi = 3.14159265358979323846;
    double radius = w->circumference / (2*pi);
    double cos_lon_buf[1024], sin_lon_buf[1024];
    double *cos_lon = cols <= 1024 ? cos_lon_buf : malloc((size_t)cols * sizeof(double));
    double *sin_lon = cols <= 1024 ? sin_lon_buf : malloc((size_t)cols * sizeof(double));
    for (int x = 0; x < cols; x++) {
        double lon = (x + .5) / cols * (2 * pi) - pi;
        cos_lon[x] = cos(lon);
        sin_lon[x] = sin(lon);
    }
    for (int y = 0; y < rows; y++) {
        double lat = pi/2 - (y+.5)*pi/rows;
        double clat = cos(lat), slat = sin(lat);
        float farea = (float)(radius*radius*(2*pi/cols) *
            (sin(pi/2-y*pi/rows)-sin(pi/2-(y+1)*pi/rows))/1e6);
        for (int x = 0; x < cols; x++) {
            int i = y*cols+x;
            w->points[i*3] = (float)(clat * cos_lon[x]);
            w->points[i*3+1] = (float)slat;
            w->points[i*3+2] = (float)(clat * sin_lon[x]);
            w->areas[i] = farea;
        }
    }
    if (cols > 1024) { free(cos_lon); free(sin_lon); }
    for (int y = 0; y < rows; y++) for (int x = 0; x < cols; x++) {
        int i = y*cols+x;
        for (int d = 0; d < 8; d++) {
            int ny = y+dys[d], nx = x+dxs[d];
            if (ny < 0) { ny = -ny-1; nx += cols/2; }
            if (ny >= rows) { ny = rows*2-ny-1; nx += cols/2; }
            int j = ny*cols+wrap_col(nx,cols);
            w->neighbors[i*8+d] = j;
            /* 复用反向边长 */
            if (x > 0 && d == 0) { w->lengths[i*8+d] = w->lengths[j*8+1]; continue; }
            if (y > 0 && d == 2) { w->lengths[i*8+d] = w->lengths[j*8+3]; continue; }
            if (y > 0 && d == 4) { w->lengths[i*8+d] = w->lengths[j*8+7]; continue; }
            if (y > 0 && d == 5) { w->lengths[i*8+d] = w->lengths[j*8+6]; continue; }
            double dx = (double)w->points[i*3]-w->points[j*3];
            double dy = (double)w->points[i*3+1]-w->points[j*3+1];
            double dz = (double)w->points[i*3+2]-w->points[j*3+2];
            double chord = fmin(1, sqrt(dx*dx+dy*dy+dz*dz)/2);
            w->lengths[i*8+d] = (float)(2*asin(chord)*radius);
        }
    }
}

/* 构建主微构造板块与碰撞裂谷场 */
