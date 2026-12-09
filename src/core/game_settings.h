#ifndef QLCG_GAME_SETTINGS_H
#define QLCG_GAME_SETTINGS_H

#include "config.h"
#include "input_bind.h"
#include "binary.h"

/* 玩家档案配置（对齐 PlayerProf */
typedef struct {
    char     name[256];
    int      height_cm;
    uint32_t main_color;
    uint32_t trim_color;
} PlayerProfile;

enum { QLCG_MOVE_LAYOUT_COUNT = 4, QLCG_ACTION_LAYOUT_COUNT = 3 };
#define QLCG_TOUCH_LAYOUT(s, i) ((int)(i) < QLCG_MOVE_LAYOUT_COUNT ? \
    (s)->touch_layout[(int)(i)] : (s)->touch_action_layout[(int)(i) - QLCG_MOVE_LAYOUT_COUNT])

typedef enum { CAMERA_FIRST_PERSON, CAMERA_SHOULDER, CAMERA_THIRD_PERSON } CameraView;
typedef enum { CHAR_STATUS_DETAILED, CHAR_STATUS_COMPACT, CHAR_STATUS_HIDDEN } CharacterStatusMode;
typedef enum { DISPLAY_PRESET_DEFAULT, DISPLAY_PRESET_DETAILED, DISPLAY_PRESET_MINIMAL, DISPLAY_PRESET_COUNT } DisplayPreset;
typedef enum { WINDOW_DECORATED, WINDOW_BORDERLESS, WINDOW_FULLSCREEN } WindowMode;
typedef enum { GPU_DEFAULT, GPU_DISCRETE, GPU_INTEGRATED } RenderDevice;

/* 全局游戏设置 */
typedef struct GameSettings {
    /* 档案 */
    PlayerProfile     profile;
    char              ren_ming[256];
    MeasurementSystem measurement_system;

    /* 界面 */
    ThemeMode         theme;
    bool              show_top_bar;
    CrosshairStyle    crosshair;
    bool              profile_palette_to_ui;
    uint32_t          interface_main_color;
    uint32_t          interface_trim_color;
    char              font_id[96];
    char              locale[32];
    float             ui_scale;
    float             text_scale;
    float             hidpi_scale;
    float             safe_x;
    float             safe_y;
    bool              reduce_motion;
    bool              status_feedback;
    bool              scroll_style;
    int               scroll_palette;
    float             scroll_pigment;
    float             scroll_ink;
    float             scroll_line_width;
    WindowMode        window_mode;
    char              resolution[16];
    ViewMode          view_mode;
    CameraView        camera_view;
    CharacterStatusMode character_status;
    bool              click_indicator;
    bool              aim_highlight;
    bool              damage_numbers;
    bool              gameplay_hints;

    /* 图像 */
    RenderDevice      render_device;
    GraphicsPreset    graphics_preset;
    int               fov;
    int               render_distance;
    int               shadow_distance;
    int               plant_detail_distance;
    int               vegetation_distance;
    VegetationForm    vegetation_form;
    int               dense_vegetation;
    int               frame_rate;
    bool              antialias;
    bool              water_reflections;
    bool              mirror_reflections;
    bool              water_mist;
    bool              water_waves;
    bool              particles;
    bool              weather_atmosphere;
    bool              decorative_clouds;
    bool              natural_physics;
    bool              enhanced_lighting;
    bool              ambient_wind;
    bool              ambient_grass;

    /* 触控 */
    bool              touch_controls;
    int               joystick_style;
    float             touch_opacity;
    float             touch_layout[QLCG_MOVE_LAYOUT_COUNT][3];
    float             touch_action_layout[QLCG_ACTION_LAYOUT_COUNT][3];
    bool              invert_look_x;
    bool              invert_look_y;

    /* 键位 */
    QlBind            binds[ACT_COUNT];
} GameSettings;

#define QLCG_SETTINGS_MAGIC    "QLCGST17"
#define QLCG_MAX_VEGETATION_DENSITY 9
#define QLCG_DEFAULT_SHADOW_DISTANCE 4

typedef struct {
    float understory;
    float trees;
} VegetationDensity;

/* 初始化、校验与持久化设置接口 */
GameSettings qlcg_default_settings(void);
VegetationDensity qlcg_vegetation_density(int level);
/* 恢复默认但保留界面语言：语言属于使用习惯 */
void         qlcg_reset_settings_keep_locale(GameSettings *s);
void         qlcg_apply_graphics_preset(GameSettings *s, GraphicsPreset preset);
void         qlcg_apply_display_preset(GameSettings *s, DisplayPreset preset);
int          qlcg_display_preset(const GameSettings *s);
void         qlcg_load_settings_disk(GameSettings *s);
bool         qlcg_settings_write(const char *path, const GameSettings *s);
bool         qlcg_save_settings_disk(const GameSettings *s);
/* 对齐 base 默认触屏布局 */
void         qlcg_touch_layout_default(GameSettings *s);
void         qlcg_fields_profile(QlCodec *io, PlayerProfile *s);
void         qlcg_fields_bind(QlCodec *io, QlBind *s);
void         qlcg_fields_settings(QlCodec *io, GameSettings *s);
const char  *qlcg_graphics_preset_name(GraphicsPreset p);
const char  *qlcg_veg_form_name(VegetationForm f);
const char  *qlcg_crosshair_name(CrosshairStyle c);
const char  *qlcg_theme_name(ThemeMode t);

#endif /* QLCG_GAME_SETTINGS_H */
