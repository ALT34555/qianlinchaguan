#include "binary.h"
#include "platform/platform.h"
#include "game_settings.h"
#include "math_util.h"
#include "i18n.h"
#include <stdio.h>
#include <string.h>

VegetationDensity qlcg_vegetation_density(int level) {
    static const VegetationDensity levels[QLCG_MAX_VEGETATION_DENSITY + 1] = {
        { 1.0f, 1.0f }, { 1.2f, 1.0f }, { 2.0f, 1.0f },
        { 4.0f, 1.0f }, { 8.0f, 1.0f }, { 16.0f, 1.0f },
        { 20.0f, 1.5f }, { 24.0f, 2.0f }, { 28.0f, 2.5f }, { 32.0f, 3.0f }
    };
    return levels[qlcg_clampi(level, 0, QLCG_MAX_VEGETATION_DENSITY)];
}

static const struct {
    bool show_top_bar;
    CharacterStatusMode status;
    CrosshairStyle crosshair;
    bool aim_highlight;
    bool damage_numbers;
} display_presets[DISPLAY_PRESET_COUNT] = {
    [DISPLAY_PRESET_DEFAULT]  = {false, CHAR_STATUS_COMPACT, CROSSHAIR_DOT, true,true},
    [DISPLAY_PRESET_DETAILED] = {true, CHAR_STATUS_DETAILED, CROSSHAIR_CROSS, true,true},
    [DISPLAY_PRESET_MINIMAL]  = {false, CHAR_STATUS_HIDDEN, CROSSHAIR_NONE, false,false}
};

void qlcg_apply_display_preset(GameSettings *s, DisplayPreset preset) {
    if ((unsigned)preset >= DISPLAY_PRESET_COUNT) return;
    s->show_top_bar = display_presets[preset].show_top_bar;
    s->character_status = display_presets[preset].status;
    s->crosshair = display_presets[preset].crosshair;
    s->aim_highlight = display_presets[preset].aim_highlight;
    s->damage_numbers = display_presets[preset].damage_numbers;
}

int qlcg_display_preset(const GameSettings *s) {
    for (int i = 0; i < DISPLAY_PRESET_COUNT; ++i) {
        if (s->show_top_bar == display_presets[i].show_top_bar &&
            s->character_status == display_presets[i].status &&
            s->crosshair == display_presets[i].crosshair &&
            s->aim_highlight == display_presets[i].aim_highlight &&
            s->damage_numbers == display_presets[i].damage_numbers) return i;
    }
    return -1;
}

/* 返回默认游戏设置 */
GameSettings qlcg_default_settings(void) {
    GameSettings s;
    memset(&s, 0, sizeof(s));
    strncpy(s.profile.name, "赤", sizeof(s.profile.name) - 1);
    s.profile.height_cm  = 170;
    s.profile.main_color = 0xCB3A56u;
    s.profile.trim_color = 0x5D3F51u;
    strncpy(s.ren_ming, "赤", sizeof(s.ren_ming) - 1);
    s.measurement_system    = MEAS_METRIC;
    s.theme                 = THEME_AUTO;
    qlcg_apply_display_preset(&s, DISPLAY_PRESET_DEFAULT);
    s.camera_view           = CAMERA_FIRST_PERSON;
    s.profile_palette_to_ui = true;
    s.ui_scale              = 1.0f;

    s.safe_x = 0.0f;
    s.safe_y = 0.0f;
    s.text_scale          = 1.0f;
    strncpy(s.font_id, "system", sizeof(s.font_id) - 1);
    s.reduce_motion = false;
    s.click_indicator = false;
    s.gameplay_hints = true;
    qlcg_binds_default(s.binds);
    s.interface_main_color = 0xCB3A56u;
    s.interface_trim_color = 0x5D3F51u;
    s.mirror_reflections   = false;
    strncpy(s.resolution, "auto", sizeof(s.resolution) - 1);
    strncpy(s.locale, "hans", sizeof(s.locale) - 1);
    s.hidpi_scale = 1.0f;
    s.touch_controls = false;
    s.joystick_style = 0;
    s.touch_opacity  = 1.0f;
    qlcg_touch_layout_default(&s);
    s.invert_look_x = false;
    s.invert_look_y = false;

    s.graphics_preset     = PRESET_HIGH;
    s.fov                 = 70;
    s.render_distance     = 12;
    s.vegetation_distance = 10;
    s.vegetation_form     = VEG_FORM_RICH;
    s.dense_vegetation    = 2;
    s.frame_rate          = 0;
    s.antialias           = true;
    s.water_reflections   = true;
    s.water_mist          = true;
    s.water_waves         = true;
    s.particles           = true;
    s.weather_atmosphere  = true;
    s.decorative_clouds   = true;
    s.natural_physics     = true;
    s.ambient_grass        = true;
    s.status_feedback     = true;
    s.enhanced_lighting   = false;
    s.shadow_distance     = QLCG_DEFAULT_SHADOW_DISTANCE;
    s.plant_detail_distance = QLCG_PROP_FULL_CHUNKS;
    s.scroll_style        = false;
    s.scroll_palette      = 0;
    s.scroll_pigment      = 1.05f;
    s.scroll_ink          = 1.15f;
    s.scroll_line_width   = 1.0f;

    s.view_mode           = VIEW_MODE_2D;
#ifdef __ANDROID__
    s.touch_controls=true;s.frame_rate=30;s.render_distance=4;s.vegetation_distance=0;
    s.antialias=false;s.dense_vegetation=0;s.vegetation_form=VEG_FORM_SIMPLE;
    s.water_reflections=false;
#endif
    return s;
}

/* 恢复默认但保留界面语言 */
void qlcg_reset_settings_keep_locale(GameSettings *s) {
    if (!s) return;
    char keep[sizeof(s->locale)];
    snprintf(keep, sizeof(keep), "%s", qlcg_i18n_get_locale());
    *s = qlcg_default_settings();
    /* 语言包缺失时回退简体 */
    qlcg_i18n_set_locale(keep);
    snprintf(s->locale, sizeof(s->locale), "%s", qlcg_i18n_get_locale());
}

/* 应用 6 档画质预设联动参数（对齐 base） */
void qlcg_apply_graphics_preset(GameSettings *s, GraphicsPreset preset) {
    s->graphics_preset = preset;
    bool vis = (preset == PRESET_BALANCED || preset == PRESET_HIGH || preset == PRESET_EXTREME);
    if (!vis) s->enhanced_lighting = false;
    s->antialias          = vis;
    s->water_reflections  = vis;
    s->water_waves        = (preset == PRESET_HIGH || preset == PRESET_EXTREME);
    s->weather_atmosphere = vis;
    s->natural_physics    = vis;
    s->decorative_clouds  = vis;
    s->mirror_reflections = false;
    s->particles          = vis;
    s->water_mist         = vis;
    s->vegetation_form    = (preset == PRESET_EXTREME || preset == PRESET_HIGH)
                          ? VEG_FORM_RICH : (vis ? VEG_FORM_NORMAL : VEG_FORM_SIMPLE);
    switch (preset) {
        case PRESET_MINIMAL:
            strncpy(s->resolution, "320x240", sizeof(s->resolution) - 1);
            s->render_distance = 4; s->vegetation_distance = 4;
            s->dense_vegetation = 0; s->frame_rate = 24;
            break;
        case PRESET_LOW:
            strncpy(s->resolution, "1280x720", sizeof(s->resolution) - 1);
            s->render_distance = 6; s->vegetation_distance = 4;
            s->dense_vegetation = 0; s->frame_rate = 30;
            break;
        case PRESET_SMOOTH:
            strncpy(s->resolution, "960x540", sizeof(s->resolution) - 1);
            s->render_distance = 6; s->vegetation_distance = 4;
            s->dense_vegetation = 0; s->frame_rate = 60;
            break;
        case PRESET_BALANCED:
            strncpy(s->resolution, "auto", sizeof(s->resolution) - 1);
            s->render_distance = 12; s->vegetation_distance = 6;
            s->dense_vegetation = 1; s->frame_rate = 60;
            break;
        case PRESET_HIGH:
            strncpy(s->resolution, "1920x1080", sizeof(s->resolution) - 1);
            s->render_distance = 16; s->vegetation_distance = 10;
            s->dense_vegetation = 3; s->frame_rate = 60;
            break;
        case PRESET_EXTREME:
            strncpy(s->resolution, "2560x1440", sizeof(s->resolution) - 1);
            s->render_distance = 20; s->vegetation_distance = 16;
            s->dense_vegetation = 5; s->frame_rate = 120;
            break;
    }
    s->shadow_distance = qlcg_clampi(s->shadow_distance, 0, s->render_distance);
}

void qlcg_touch_layout_default(GameSettings *s) {
    static const float kDefault[QLCG_MOVE_LAYOUT_COUNT][3] = {
        { 0.0400f, 0.7400f, 1.0f },   /* 摇杆 */
        { 0.8768f, 0.8103f, 1.0f },   /* 冲刺 */
        { 0.9672f, 0.6775f, 1.0f },   /* 跳跃 */
        { 0.8933f, 0.9512f, 1.0f }    /* 下蹲 */
    };
    static const float actions[QLCG_ACTION_LAYOUT_COUNT][3] = {
        { 0.9672f, 0.4050f, 1.0f },
        { 0.8300f, 0.5450f, 1.0f },
        { 0.9672f, 0.5450f, 1.0f }
    };
    if (!s) return;
    memcpy(s->touch_layout, kDefault, sizeof(kDefault));
    memcpy(s->touch_action_layout, actions, sizeof(actions));
}

static void settings_locale_fields(QlCodec *io, char *code, size_t capacity) {
    if (!io->reading && memchr(code, '\0', capacity)) qlcg_i18n_migrate_code(code);
    qlcg_io_string(io, code, capacity);
    if (io->reading && io->ok) qlcg_i18n_migrate_code(code);
}

void qlcg_fields_profile(QlCodec *io, PlayerProfile *s) {
    qlcg_io_string(io, s->name, 256);
    s->height_cm = (int)qlcg_io_i32(io, (int32_t)s->height_cm);
    s->main_color = (uint32_t)qlcg_io_uint(io, (uint64_t)s->main_color, 4);
    s->trim_color = (uint32_t)qlcg_io_uint(io, (uint64_t)s->trim_color, 4);
}

void qlcg_fields_bind(QlCodec *io, QlBind *s) {
    s->key = (uint16_t)qlcg_io_uint(io, (uint64_t)s->key, 2);
    s->mods = (uint8_t)qlcg_io_uint(io, (uint64_t)s->mods, 1);
    s->mouse = (int8_t)qlcg_io_uint(io, (uint64_t)s->mouse, 1);
    s->pad = (int8_t)qlcg_io_uint(io, (uint64_t)s->pad, 1);
    s->touch = (int8_t)qlcg_io_uint(io, (uint64_t)s->touch, 1);
}

void qlcg_fields_settings(QlCodec *io, GameSettings *s) {
    /* 档案 */
    qlcg_fields_profile(io, &s->profile);
    qlcg_io_string(io, s->ren_ming, 256);
    s->measurement_system = (MeasurementSystem)qlcg_io_i32(io, (int32_t)s->measurement_system);

    /* 界面 */
    s->theme = (ThemeMode)qlcg_io_i32(io, (int32_t)s->theme);
    s->show_top_bar = qlcg_io_bool(io, s->show_top_bar);
    s->crosshair = (CrosshairStyle)qlcg_io_i32(io, (int32_t)s->crosshair);
    s->profile_palette_to_ui = qlcg_io_bool(io, s->profile_palette_to_ui);
    s->interface_main_color = (uint32_t)qlcg_io_uint(io, (uint64_t)s->interface_main_color, 4);
    s->interface_trim_color = (uint32_t)qlcg_io_uint(io, (uint64_t)s->interface_trim_color, 4);
    qlcg_io_string(io, s->font_id, 96);
    settings_locale_fields(io, s->locale, sizeof(s->locale));
    s->ui_scale = qlcg_io_f32(io, s->ui_scale);
    s->text_scale = qlcg_io_f32(io, s->text_scale);
    s->hidpi_scale = qlcg_io_f32(io, s->hidpi_scale);
    s->safe_x = qlcg_io_f32(io, s->safe_x);
    s->safe_y = qlcg_io_f32(io, s->safe_y);
    s->reduce_motion = qlcg_io_bool(io, s->reduce_motion);
    s->status_feedback = qlcg_io_bool(io, s->status_feedback);
    s->scroll_style = qlcg_io_bool(io, s->scroll_style);
    s->scroll_palette = (int)qlcg_io_i32(io, s->scroll_palette);
    s->scroll_pigment = qlcg_io_f32(io, s->scroll_pigment);
    s->scroll_ink = qlcg_io_f32(io, s->scroll_ink);
    s->scroll_line_width = qlcg_io_f32(io, s->scroll_line_width);
    int mode = qlcg_io_i32(io, s->window_mode);
    s->window_mode = mode >= WINDOW_DECORATED && mode <= WINDOW_FULLSCREEN ? (WindowMode)mode : WINDOW_DECORATED;
    qlcg_io_string(io, s->resolution, 16);
    s->view_mode = (ViewMode)qlcg_io_i32(io, (int32_t)s->view_mode);
    int camera = qlcg_io_i32(io, s->camera_view), status = qlcg_io_i32(io, s->character_status);
    s->camera_view = camera >= CAMERA_FIRST_PERSON && camera <= CAMERA_THIRD_PERSON ? (CameraView)camera : CAMERA_FIRST_PERSON;
    s->character_status = status >= CHAR_STATUS_DETAILED && status <= CHAR_STATUS_HIDDEN ? (CharacterStatusMode)status : CHAR_STATUS_DETAILED;
    s->click_indicator = qlcg_io_bool(io, s->click_indicator);
    s->aim_highlight = qlcg_io_bool(io, s->aim_highlight);
    s->damage_numbers = qlcg_io_bool(io, s->damage_numbers);
    s->gameplay_hints = qlcg_io_bool(io, s->gameplay_hints);

    /* 图像 */
    s->graphics_preset = (GraphicsPreset)qlcg_io_i32(io, (int32_t)s->graphics_preset);
    s->fov = (int)qlcg_io_i32(io, (int32_t)s->fov);
    s->render_distance = (int)qlcg_io_i32(io, (int32_t)s->render_distance);
    s->shadow_distance = qlcg_io_i32(io, s->shadow_distance);
    s->plant_detail_distance = qlcg_io_i32(io, s->plant_detail_distance);
    s->vegetation_distance = (int)qlcg_io_i32(io, (int32_t)s->vegetation_distance);
    s->vegetation_form = (VegetationForm)qlcg_io_i32(io, (int32_t)s->vegetation_form);
    s->dense_vegetation = (int)qlcg_io_i32(io, (int32_t)s->dense_vegetation);
    s->frame_rate = (int)qlcg_io_i32(io, (int32_t)s->frame_rate);
    s->antialias = qlcg_io_bool(io, s->antialias);
    s->water_reflections = qlcg_io_bool(io, s->water_reflections);
    s->mirror_reflections = qlcg_io_bool(io, s->mirror_reflections);
    s->water_mist = qlcg_io_bool(io, s->water_mist);
    s->water_waves = qlcg_io_bool(io, s->water_waves);
    s->particles = qlcg_io_bool(io, s->particles);
    s->weather_atmosphere = qlcg_io_bool(io, s->weather_atmosphere);
    s->decorative_clouds = qlcg_io_bool(io, s->decorative_clouds);
    s->natural_physics = qlcg_io_bool(io, s->natural_physics);
    s->enhanced_lighting = qlcg_io_bool(io, s->enhanced_lighting);
    s->ambient_wind = qlcg_io_bool(io, s->ambient_wind);
    s->ambient_grass = qlcg_io_bool(io, s->ambient_grass);

    /* 触控 */
    s->touch_controls = qlcg_io_bool(io, s->touch_controls);
    s->joystick_style = (int)qlcg_io_i32(io, (int32_t)s->joystick_style);
    s->touch_opacity = qlcg_io_f32(io, s->touch_opacity);
    for (int i = 0; i < QLCG_MOVE_LAYOUT_COUNT; i++) {
        for (int j = 0; j < 3; j++) s->touch_layout[i][j] = qlcg_io_f32(io, s->touch_layout[i][j]);
    }
    for (int i = 0; i < QLCG_ACTION_LAYOUT_COUNT; i++) {
        for (int j = 0; j < 3; j++) s->touch_action_layout[i][j] = qlcg_io_f32(io, s->touch_action_layout[i][j]);
    }
    s->invert_look_x = qlcg_io_bool(io, s->invert_look_x);
    s->invert_look_y = qlcg_io_bool(io, s->invert_look_y);

    /* 键位 */
    for (int i = 0; i < ACT_COUNT; i++) qlcg_fields_bind(io, &s->binds[i]);
}

static bool read_settings(const char *path,GameSettings *out) {
    FILE *fp=qlcg_platform_fopen(path,"rb");
    if (!fp) return false;
    char magic[8];
    long end,size=qlcg_file_size(fp);
    bool ok=size>8 && size<65536 && fread(magic,1,sizeof(magic),fp)==sizeof(magic) &&
        !memcmp(magic,QLCG_SETTINGS_MAGIC,sizeof(magic)) && qlcg_section_open(fp,"SETT",size,&end) && end==size;
    if (ok) {
        QlCodec io=qlcg_codec(fp,true,(uint64_t)(end-ftell(fp)));
        qlcg_fields_settings(&io,out);
        ok=io.ok && io.bytes==io.limit && ftell(fp)==size;
    }
    fclose(fp);
    return ok;
}

void qlcg_load_settings_disk(GameSettings *s) {
    if (!s) return;
    GameSettings tmp = *s;
    if (!read_settings("userdata/settings.bin",&tmp)) return;
    QlBind defaults[ACT_COUNT];
    qlcg_binds_default(defaults);

    tmp.fov = qlcg_clampi(tmp.fov, 30, 120);
    tmp.render_distance = qlcg_clampi(tmp.render_distance, 4, 32);
    tmp.shadow_distance = qlcg_clampi(tmp.shadow_distance, 0, tmp.render_distance);
    tmp.plant_detail_distance = qlcg_clampi(tmp.plant_detail_distance, 0, MAX_RENDER_DISTANCE);
    tmp.vegetation_distance = qlcg_clampi(tmp.vegetation_distance, 0, tmp.render_distance);
    tmp.dense_vegetation = qlcg_clampi(tmp.dense_vegetation, 0, QLCG_MAX_VEGETATION_DENSITY);
    tmp.safe_x = qlcg_clampf(tmp.safe_x, 0.0f, 35.0f);
    tmp.safe_y = qlcg_clampf(tmp.safe_y, 0.0f, 35.0f);
    tmp.text_scale  = qlcg_clampf(tmp.text_scale,  0.6f, 4.0f);
    tmp.ui_scale    = qlcg_clampf(tmp.ui_scale,    0.25f, 4.0f);
    tmp.hidpi_scale = qlcg_clampf(tmp.hidpi_scale, 0.5f, 4.0f);
    tmp.touch_opacity = qlcg_clampf(tmp.touch_opacity, 0.1f, 1.0f);
    for (int i = 0; i < QLCG_MOVE_LAYOUT_COUNT + QLCG_ACTION_LAYOUT_COUNT; i++) {
        float *layout = QLCG_TOUCH_LAYOUT(&tmp,i);
        for (int k = 0; k < 3; k++) {
            float v = layout[k];
            if (v != v) v = 0.0f;                       /* NaN 保护 */
            layout[k] = (k < 2) ? qlcg_clampf(v, 0.0f, 1.0f)
                                             : qlcg_clampf(v, 0.5f, 2.0f);
        }
    }
    tmp.joystick_style = qlcg_clampi(tmp.joystick_style, 0, 7);
    tmp.invert_look_x = tmp.invert_look_x != 0;
    tmp.invert_look_y = tmp.invert_look_y != 0;
    tmp.scroll_palette = qlcg_clampi(tmp.scroll_palette, 0, 2);
    tmp.scroll_pigment = qlcg_clampf(isfinite(tmp.scroll_pigment) ? tmp.scroll_pigment : 1.05f, 0.2f, 1.6f);
    tmp.scroll_ink = qlcg_clampf(isfinite(tmp.scroll_ink) ? tmp.scroll_ink : 1.15f, 0.0f, 1.6f);
    tmp.scroll_line_width = qlcg_clampf(isfinite(tmp.scroll_line_width) ? tmp.scroll_line_width : 1.0f, 0.5f, 2.0f);
    if (tmp.text_scale <= 0.0f) tmp.text_scale = 1.0f;
    {
        bool sane = tmp.font_id[0] != '\0';
        for (const char *p = tmp.font_id; sane && *p; p++) {
            unsigned char c = (unsigned char)*p;
            if (c < 0x20 || c == 0x7F) sane = false;
        }
        if (!sane) strncpy(tmp.font_id, "system", sizeof(tmp.font_id) - 1);
    }
    {
        bool sane = tmp.locale[0] != '\0';
        for (const char *p = tmp.locale; sane && *p; p++) {
            unsigned char c = (unsigned char)*p;
            if (c < 0x20 || c == 0x7F) sane = false;
        }
        if (sane) qlcg_i18n_migrate_code(tmp.locale);
        else snprintf(tmp.locale, sizeof(tmp.locale), "%s", s->locale[0] ? s->locale : "hans");
    }
    for (int i=0;i<ACT_COUNT;i++) {
        if (tmp.binds[i].key==0xE5 || tmp.binds[i].key==0xE7) {
            tmp.binds[i].key=defaults[i].key;
            tmp.binds[i].mods=defaults[i].mods;
        }
    }
    *s = tmp;
}

bool qlcg_settings_write(const char *path, const GameSettings *s) {
    if(!path || !s) return false;
    char temporary[1024];
    int n=snprintf(temporary,sizeof(temporary),"%s.new",path);
    if(n<0 || n>=(int)sizeof(temporary)) return false;
    FILE *fp=qlcg_platform_fopen(temporary,"w+b"); if(!fp) return false;
    bool ok=fwrite(QLCG_SETTINGS_MAGIC,1,8,fp)==8;
    long start=qlcg_section_begin(fp,"SETT");
    GameSettings tmp=*s; QlCodec io=qlcg_codec(fp,false,65536);
    qlcg_fields_settings(&io,&tmp);
    ok=ok && start==8 && io.ok && qlcg_section_finish(fp,start) && qlcg_platform_sync(fp);
    if(fclose(fp)) ok=false;
    if(ok) ok=read_settings(temporary,&tmp);
    if(ok) ok=qlcg_platform_replace(temporary,path)==0;
    if(!ok) qlcg_platform_remove(temporary);
    return ok;
}
bool qlcg_save_settings_disk(const GameSettings *s) {
    qlcg_platform_mkdir("userdata");
    return qlcg_settings_write("userdata/settings.bin",s);
}

const char *qlcg_graphics_preset_name(GraphicsPreset p) {
    static const char *const KEYS[] = {
        "settings.graphicsPreset.minimal", "settings.graphicsPreset.low",
        "settings.graphicsPreset.smooth",  "settings.graphicsPreset.balanced",
        "settings.graphicsPreset.high",    "settings.graphicsPreset.extreme"
    };
    return tr(KEYS[qlcg_clampi((int)p, 0, 5)]);
}

const char *qlcg_veg_form_name(VegetationForm f) {
    static const char *const KEYS[] = {
        "settings.vegetationForm.simple", "settings.vegetationForm.normal",
        "settings.vegetationForm.rich"
    };
    return tr(KEYS[qlcg_clampi((int)f, 0, 2)]);
}

const char *qlcg_crosshair_name(CrosshairStyle c) {
    static const char *const KEYS[] = {
        "settings.crosshair.none", "settings.crosshair.dot", "settings.crosshair.cross",
        "settings.crosshair.aim",  "settings.crosshair.ring"
    };
    return tr(KEYS[qlcg_clampi((int)c, 0, 4)]);
}

const char *qlcg_theme_name(ThemeMode t) {
    static const char *const KEYS[] = {
        "settings.theme.light", "settings.theme.dark", "settings.theme.auto"
    };
    return tr(KEYS[qlcg_clampi((int)t, 0, 2)]);
}
