#include "terrain_render_passes.h"
#include "core/math_util.h"

void qlcg_terrain_draw_weather(TerrainRenderer *tr,const RegionData *reg,const TerrainVisualFrame *frame) {
    const GameSettings *s=frame->settings;
    const WeatherProfile *wp=&frame->weather;
    const float *cam_pos=frame->camera;
    float p_rain = qlcg_maxf(wp->rain, tr->rain_override);
    float p_snow = wp->snow;
    float p_hail = wp->hail;
    float p_dust = wp->dust;
    float p_any = qlcg_maxf(qlcg_maxf(p_rain, p_snow), qlcg_maxf(p_hail, p_dust));
    if (!frame->underwater && s->particles && p_any > 0.02f) {
        qlcg_terrain_prepare_rain_roof(tr,reg);
        if (tr->rain_roof.active && cam_pos[1]+22<tr->rain_roof.minimum) return;
        int limit = s->weather_atmosphere ? 1200 : 240;
        static const float RAIN_COL[3] = { 0.76f, 0.84f, 0.94f };
        static const float SNOW_COL[3] = { 0.96f, 0.98f, 1.00f };
        static const float HAIL_COL[3] = { 1.00f, 1.00f, 1.00f };
        static const float DUST_COL[3] = { 0.75f, 0.76f, 0.70f };
        static const float SAND_COL[3] = { 0.80f, 0.69f, 0.48f };
        static const float INK_RAIN[3] = { 0.22f, 0.20f, 0.18f };
        static const float INK_DUST[3] = { 0.58f, 0.56f, 0.53f };
        bool ink_weather=frame->paint&&s->scroll_palette==2;
        qlcg_gl_program_point_size(true);
        GLuint weather_prog=qlcg_visual_program(tr,tr->weather_prog,QL_VIS_WEATHER);
        qlcg_visual_bind(tr,weather_prog);
        glUniform1i(qlcg_gl_uniform(weather_prog,"uRoofActive"),tr->rain_roof.active);
        glUniform1i(qlcg_gl_uniform(weather_prog,"uRainRoof"),5);
        if (tr->rain_roof.active) {
            float ox=cam_pos[0]-tr->frame_camera[0]+(tr->rain_roof.cx-reg->center_cx)*32-80;
            float oz=cam_pos[2]-tr->frame_camera[2]+(tr->rain_roof.cz-reg->center_cz)*32-80;
            glUniform2f(qlcg_gl_uniform(weather_prog,"uRoofOrigin"),ox,oz);
            glActiveTexture(GL_TEXTURE0+5);glBindTexture(GL_TEXTURE_2D,tr->rain_roof.texture);glActiveTexture(GL_TEXTURE0);
        }
        glUniformMatrix4fv(qlcg_gl_uniform(weather_prog, "uMVP"), 1, GL_FALSE, frame->vp);
        glUniform3f(qlcg_gl_uniform(weather_prog, "uCamPos"), cam_pos[0], cam_pos[1], cam_pos[2]);
        glUniform1f(qlcg_gl_uniform(weather_prog, "uTime"), frame->time);
        glUniform1f(qlcg_gl_uniform(weather_prog, "uWind"), wp->wind);
        glUniform1f(qlcg_gl_uniform(weather_prog, "uVortex"), wp->vortex ? 1.0f : 0.0f);
        GLint u_fall = qlcg_gl_uniform(weather_prog, "uFall");
        GLint u_size = qlcg_gl_uniform(weather_prog, "uSize");
        GLint u_alpha = qlcg_gl_uniform(weather_prog, "uAlpha");
        GLint u_streak = qlcg_gl_uniform(weather_prog, "uStreak");
        GLint u_part_col = qlcg_gl_uniform(weather_prog, "uPartCol");
        GLint u_shelter = qlcg_gl_uniform(weather_prog, "uPlayerShelter");
        glBindVertexArray(tr->weather_vao);
        struct { float rate, fall, size, alpha, streak; const float *col; } passes[4] = {
            { p_rain, 16.0f, 4.0f, 0.60f, 1.0f, ink_weather ? INK_RAIN : RAIN_COL },
            { p_snow,  3.5f, 4.2f, 0.80f, 0.0f, SNOW_COL },
            { p_hail, 10.0f, 4.6f, 0.90f, 0.0f, HAIL_COL },
            { p_dust,  2.0f, 2.4f, 0.50f, 0.0f, ink_weather ? INK_DUST : ((wp->id == 304) ? SAND_COL : DUST_COL) },
        };
        for (int i = 0; i < 4; i++) {
            int cnt = qlcg_clampi((int)(passes[i].rate * (float)limit), 0, limit);
            if (cnt <= 0) continue;
            glUniform4f(u_shelter,(float)(reg->center_x-tr->anchor_x)+tr->x,tr->y,
                        (float)(reg->center_z-tr->anchor_z)+tr->z,tr->cave_weather_sheltered && i<2?1.0f:0.0f);
            glUniform1f(u_fall, passes[i].fall);
            glUniform1f(u_size, passes[i].size);
            glUniform1f(u_alpha, passes[i].alpha);
            glUniform1f(u_streak, passes[i].streak);
            glUniform3f(u_part_col,
                        passes[i].col[0], passes[i].col[1], passes[i].col[2]);
            glDrawArrays(GL_POINTS, 0, cnt);
        }
        qlcg_gl_program_point_size(false);
    }
}
