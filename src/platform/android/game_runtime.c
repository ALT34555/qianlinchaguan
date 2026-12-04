#if defined(__ANDROID__) && defined(QLCG_GAME_ACTIVITY)
#include "app/app_state.h"
#include "egl_backend.h"
#include "bridge.h"
#include "ui/pages/game/view_atlas_layers.h"
#include "ui/ui_touch_gesture.h"
#include "app/frame_pacer.h"
#include <android/configuration.h>
#include <game-activity/native_app_glue/android_native_app_glue.h>
#include <time.h>
#include <string.h>
#include <stdatomic.h>

static float pointer_x(const GameActivityPointerAxes *p) { return p->axisValues[AMOTION_EVENT_AXIS_X]; }
static float pointer_y(const GameActivityPointerAxes *p) { return p->axisValues[AMOTION_EVENT_AXIS_Y]; }
static atomic_int system_edges[4],density_percent=100;
static atomic_bool back_requested;
JNIEXPORT void JNICALL Java_org_qianlinchaguan_MainActivity_back(JNIEnv *env,jclass cls) {
    (void)env;(void)cls;atomic_store(&back_requested,true);
}
JNIEXPORT void JNICALL Java_org_qianlinchaguan_MainActivity_configure(JNIEnv *env,jclass cls,jfloat density,jint left,jint top,jint right,jint bottom) {
    (void)env;(void)cls;atomic_store(&density_percent,(int)(density*100));
    atomic_store(&system_edges[0],left);atomic_store(&system_edges[1],top);
    atomic_store(&system_edges[2],right);atomic_store(&system_edges[3],bottom);
}
static struct android_app *host;
static QlEgl egl;
static bool initialized,graphics,resumed,focused,save_requested;
static int mouse_pointer=-1;
static float pinch,build_angle,scroll_remainder,last_pointer_x,last_pointer_y;
static int pinch_first=-1,pinch_second=-1;
static bool release_pending,release_click,release_double_tap;
static int release_x,release_y;
static UiTouchGesture gesture;
static bool pan_canvas,horizontal_drag,inventory_pointer;
static double last_ms;

void app_apply_hidpi_scale(void) { app_sync_layout_axes(); }
void app_set_mouse_lock(bool on) { (void)on;g_app.terrain.mouse_captured=false; }
bool qlcg_platform_key_down(unsigned key) { (void)key;return false; }
void qlcg_platform_device_language(char language[3]) {
    memset(language,0,3);
    if (host && host->config) AConfiguration_getLanguage(host->config,language);
}
void qlcg_platform_prepare(void) {}
void qlcg_platform_capture(void) {}
void qlcg_platform_poll(void) {}
bool qlcg_platform_window_open(int w,int h) { return qlcg_egl_open(&egl,host->window,w,h); }
void qlcg_platform_window_close(void) { qlcg_egl_close(&egl); }
void qlcg_platform_present(void) {
    if(!qlcg_egl_present(&egl)) {
        app_graphics_release(true);qlcg_egl_close(&egl);graphics=false;
    }
}
void qlcg_frame_pacer_init(FramePacer *p) { p->timer=NULL; }
void qlcg_frame_pacer_shutdown(FramePacer *p) { (void)p; }
void qlcg_frame_pacer_wait(FramePacer *p,double start,int fps) {
    (void)p;double left=1000.0/(fps>0?fps:60)-(qlcg_time_ms()-start);
    if(left>0) { struct timespec t={(time_t)(left/1000),(long)(fmod(left,1000)*1000000)};nanosleep(&t,NULL); }
}
static void clear_input(void) {
    for(int i=0;i<ACT_COUNT;i++)app_action_set_virtual(i,false);
    app_key_track_clear();ui_touch_reset(&g_app.touch);
    g_app.ui.mouse_down=g_app.ui.right_down=g_app.ui.touch_active=false;
    g_app.ui.mouse_pressed=false;
    game_inventory_pointer_cancel();
    game_build_pointer_cancel();
    g_app.atlas.dragging=false;mouse_pointer=-1;pinch=scroll_remainder=0;
    pinch_first=pinch_second=-1;release_pending=false;
    g_app.river_craft.drawing=false;
    memset(&gesture,0,sizeof(gesture));pan_canvas=horizontal_drag=inventory_pointer=false;
    g_app.ui.mouse_clicked=g_app.ui.mouse_dblclicked=false;
    g_app.ui.touch_double_tap=g_app.ui.touch_drag_horizontal=false;
}
static void background_save(void) {
    clear_input();
    save_requested=initialized && g_app.world;
}
static void command(struct android_app *app,int32_t cmd) {
    switch(cmd) {
    case APP_CMD_INIT_WINDOW:
        if(!app->window)break;
        if(!initialized) {
            if(!app_initialize()) { GameActivity_finish(app->activity);break; }
            initialized=graphics=true;g_app.ui.pointer_touch=true;
        } else if(!graphics) {
            if(!qlcg_egl_open(&egl,app->window,0,0))break;
            graphics=app_graphics_restore();
            if(!graphics)qlcg_egl_close(&egl);
        }
        last_ms=qlcg_time_ms();clear_input();break;
    case APP_CMD_TERM_WINDOW:
        if(resumed)background_save();else clear_input();
        if(graphics)app_graphics_release(false);
        graphics=false;qlcg_egl_close(&egl);break;
    case APP_CMD_EDITOR_ACTION: app_input_key_down(QL_KEY_RETURN,false);break;
    case APP_CMD_RESUME: resumed=true;last_ms=qlcg_time_ms();clear_input();break;
    case APP_CMD_PAUSE: resumed=false;background_save();break;
    case APP_CMD_GAINED_FOCUS: focused=true;last_ms=qlcg_time_ms();clear_input();break;
    case APP_CMD_LOST_FOCUS: focused=false;clear_input();break;
    case APP_CMD_LOW_MEMORY:
        if(initialized && graphics) { qlcg_atlas_release_world(&g_app.atlas);qlcg_terrain_release_scene(&g_app.terrain); }
        break;
    default:break;
    }
}
static uint32_t text_id;
static JNIEnv *game_env;
static void clear_text_exception(void) {
    if((*game_env)->ExceptionCheck(game_env))(*game_env)->ExceptionClear(game_env);
}
static uint32_t byte_offset(const char *text,int units) {
    uint32_t at=0;int n=0;
    while(text[at] && n<units) { uint32_t next=ui_u8_next(text,at);n+=next-at==4?2:1;at=next; }
    return at;
}
static int utf16_offset(const char *text,uint32_t bytes) {
    uint32_t at=0;int count=0;
    while(text[at] && at<bytes) { uint32_t next=ui_u8_next(text,at);count+=next-at==4?2:1;at=next; }
    return count;
}
static uint32_t ime_codepoint(const unsigned char **at,size_t *left) {
    const unsigned char *p=*at;
    uint32_t value=p[0],minimum=0;
    size_t bytes=1;
    if(value==0xc0 && *left>=2 && p[1]==0x80) {bytes=2;value=0;}
    else if(value>=0xc2 && value<=0xdf) {bytes=2;minimum=0x80;value&=31;}
    else if(value>=0xe0 && value<=0xef) {bytes=3;minimum=0x800;value&=15;}
    else if(value>=0xf0 && value<=0xf4) {bytes=4;minimum=0x10000;value&=7;}
    else if(value>=0x80) return UINT32_MAX;
    if(bytes>*left) return UINT32_MAX;
    for(size_t i=1;i<bytes;i++) {
        if((p[i]&0xc0)!=0x80) return UINT32_MAX;
        value=(value<<6)|(p[i]&63);
    }
    if(value<minimum || value>0x10ffff) return UINT32_MAX;
    *at+=bytes;*left-=bytes;
    return value;
}
static void text_received(void *unused,const GameTextInputState *state) {
    (void)unused;UiEditField *f=app_text_target();if(!f || !state->text_UTF8)return;
    const unsigned char *text=(const unsigned char *)state->text_UTF8;
    size_t left=(size_t)qlcg_clampi(state->text_length,0,6*4095);
    wchar_t wide[4096];size_t used=0;
    int units=0,anchor=0,caret=0;
    while(left && *text && used<4095) {
        uint32_t cp=ime_codepoint(&text,&left);
        if(cp==UINT32_MAX) break;
        if(cp>=0xd800 && cp<=0xdbff && left && *text) {
            const unsigned char *next=text;
            size_t remaining=left;
            uint32_t low=ime_codepoint(&next,&remaining);
            if(low>=0xdc00 && low<=0xdfff) {
                cp=0x10000+((cp-0xd800)<<10)+low-0xdc00;
                text=next;left=remaining;
            }
        }
        int width=cp>=0x10000?2:1;
        units+=width;
        if(cp<32 || (cp>=0xd800 && cp<=0xdfff)) continue;
        wide[used++]=(wchar_t)cp;
        if(units<=state->selection.start) anchor+=width;
        if(units<=state->selection.end) caret+=width;
    }
    wide[used]=0;char utf8[16384];
    if(qlcg_wide_to_utf8(wide,utf8,sizeof(utf8))) {
        ui_u8_copy(f->buf,f->cap,utf8);
        if(f->max_chars && ui_u8_count(f->buf)>f->max_chars) {
            uint32_t at=0;for(uint32_t i=0;i<f->max_chars;i++)at=ui_u8_next(f->buf,at);f->buf[at]=0;
        }
        f->ed->caret=byte_offset(f->buf,caret);
        f->ed->anchor=byte_offset(f->buf,anchor);g_app.ui.input_dirty=true;
    }
}

static bool send_text(const UiEditField *f) {
    wchar_t wide[4096];jchar units[8192];size_t n=0;
    if(!qlcg_utf8_to_wide(f->buf,wide,4096))return false;
    for(size_t i=0;wide[i];i++) {
        uint32_t cp=wide[i];
        if(cp>0xFFFF){cp-=0x10000;units[n++]=0xD800+(cp>>10);units[n++]=0xDC00+(cp&1023);}
        else units[n++]=(jchar)cp;
    }
    jstring value=(*game_env)->NewString(game_env,units,(jsize)n);
    if(!value){clear_text_exception();return false;}
    const char *text=(*game_env)->GetStringUTFChars(game_env,value,NULL);
    if(text){
        GameTextInputState state={text,(*game_env)->GetStringUTFLength(game_env,value),
            {utf16_offset(f->buf,f->ed->anchor),utf16_offset(f->buf,f->ed->caret)},{-1,-1}};
        GameActivity_setTextInputState(host->activity,&state);
        (*game_env)->ReleaseStringUTFChars(game_env,value,text);
    }
    (*game_env)->DeleteLocalRef(game_env,value);
    if(!text)clear_text_exception();
    return text!=NULL;
}

static void sync_text(void) {
    static char previous[16384];static uint32_t caret,anchor,request_frame;
    bool incoming=host->textInputState!=0;
    if(incoming) { host->textInputState=0;GameActivity_getTextInputState(host->activity,text_received,NULL); }
    UiEditField *f=app_text_target();uint32_t id=g_app.ui.input_id?g_app.ui.input_id:(g_app.chat_open?0xFFFFFFFFu:0);
    bool focus_changed=id!=text_id;
    bool requested=f && request_frame!=g_app.ui.ime_request_frame;
    request_frame=g_app.ui.ime_request_frame;
    bool selection_changed=f && (f->ed->caret!=caret || f->ed->anchor!=anchor || strcmp(previous,f->buf));
    if(focus_changed || (!incoming && selection_changed)) {
        if(f && !send_text(f))return;
        if(!f)GameActivity_hideSoftInput(host->activity,0);
        text_id=id;
    }
    if(f && (focus_changed || requested))GameActivity_showSoftInput(host->activity,0);
    if(f) { ui_u8_copy(previous,sizeof(previous),f->buf);caret=f->ed->caret;anchor=f->ed->anchor; }
}
static bool all_motion(const GameActivityMotionEvent *event) { (void)event;return true; }
static void mouse_release(UiContext *ui) {
    ui->mouse_x=release_x;ui->mouse_y=release_y;
    ui->mouse_down=ui->touch_drag_horizontal=false;
    ui->mouse_clicked=release_click;
    ui->touch_double_tap=release_double_tap;
    release_pending=false;
}

static bool hud_pointer(int id) {
    const UiTouch *touch=&g_app.touch;
    if(id==touch->stick_pointer)return true;
    for(int i=0;i<UI_TOUCH_BTN_COUNT;i++)if(id==touch->btn_pointer[i])return true;
    return false;
}

static void pinch_motion(const GameActivityMotionEvent *event,int action,int index) {
    bool building=game_build_open();
    bool atlas=(pan_canvas || pinch_first>=0) && g_app.view_mode==VIEW_MODE_ATLAS && !g_app.esc_paused && g_app.world;
    const GameActivityPointerAxes *a=NULL,*b=NULL;
    if(building || atlas)for(uint32_t i=0;i<event->pointerCount;i++) {
        const GameActivityPointerAxes *p=&event->pointers[i];
        if((action==AMOTION_EVENT_ACTION_POINTER_UP && (int)i==index) || hud_pointer(p->id))continue;
        if(!a)a=p;
        else {b=p;break;}
    }
    if(!b || action==AMOTION_EVENT_ACTION_UP){
        if(pinch_first>=0) {
            mouse_pointer=-1;pan_canvas=horizontal_drag=inventory_pointer=false;
            scroll_remainder=0;
        }
        pinch=0;pinch_first=pinch_second=-1;
        return;
    }
    if(a->id>b->id){const GameActivityPointerAxes *tmp=a;a=b;b=tmp;}
    float x=pointer_x(b)-pointer_x(a),y=pointer_y(b)-pointer_y(a);
    float length=hypotf(x,y),angle=atan2f(y,x);
    if(action==AMOTION_EVENT_ACTION_MOVE && a->id==pinch_first && b->id==pinch_second && pinch>1 && length>1){
        if(building)game_build_gesture(pinch/length,remainderf(angle-build_angle,6.2831853f));
        else qlcg_atlas_zoom_step(&g_app.atlas,g_app.world,logf(length/pinch)/logf(1.42f),
            (pointer_x(a)+pointer_x(b))*.5f,(pointer_y(a)+pointer_y(b))*.5f,
            g_app.atlas.last_vp_x,g_app.atlas.last_vp_y,g_app.atlas.last_vp_w,g_app.atlas.last_vp_h);
    }
    if(!gesture.cancelled){
        app_river_craft_pointer(false,false);
        game_inventory_pointer_cancel();
        game_build_pointer_cancel();
    }
    if(g_app.touch.look_pointer==a->id || g_app.touch.look_pointer==b->id){
        ui_touch_up(&g_app.touch,&g_app.ui,g_app.touch.look_pointer);
        g_app.touch.look_dx=g_app.touch.look_dy=0;
    }
    pinch=length;pinch_first=a->id;pinch_second=b->id;build_angle=angle;
    ui_gesture_cancel(&gesture);
    mouse_pointer=-1;pan_canvas=horizontal_drag=inventory_pointer=false;
    g_app.atlas.dragging=false;
    g_app.ui.mouse_down=g_app.ui.mouse_clicked=g_app.ui.mouse_pressed=false;
    g_app.ui.touch_double_tap=g_app.ui.touch_drag_horizontal=false;
    release_pending=false;
}

static void motion(const GameActivityMotionEvent *event) {
    UiContext *ui=&g_app.ui;
    int action=event->action&AMOTION_EVENT_ACTION_MASK;
    int index=(event->action&AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)>>AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    float density=fmaxf(1,ui->device_density);
    if(action==AMOTION_EVENT_ACTION_CANCEL) { clear_input();return; }
    bool press=action==AMOTION_EVENT_ACTION_DOWN || action==AMOTION_EVENT_ACTION_POINTER_DOWN;
    if(!press)pinch_motion(event,action,index);
    for(uint32_t i=0;i<event->pointerCount;i++) {
        int id=event->pointers[i].id;
        float x=pointer_x(&event->pointers[i]),y=pointer_y(&event->pointers[i]);
        bool down=(action==AMOTION_EVENT_ACTION_DOWN || action==AMOTION_EVENT_ACTION_POINTER_DOWN) && (int)i==index;
        bool up=(action==AMOTION_EVENT_ACTION_UP || action==AMOTION_EVENT_ACTION_POINTER_UP) && (int)i==index;
        if(down) {
            int previous_x=ui->mouse_x,previous_y=ui->mouse_y;
            bool previous_toast=ui->toast_blocked;
            ui->mouse_x=(int)x;ui->mouse_y=(int)y;
            ui->toast_blocked=app_toast_over_ui(ui);
            bool taken=!game_scene_over_ui(ui) && ui_touch_down(&g_app.touch,ui,id,x,y);
            if(taken || mouse_pointer>=0 || pinch_first>=0) {
                ui->mouse_x=previous_x;ui->mouse_y=previous_y;
                ui->toast_blocked=previous_toast;
            } else {
                release_pending=false;
                mouse_pointer=id;ui->mouse_down=true;ui->mouse_pressed=true;ui->mouse_clicked=false;
                inventory_pointer=game_inventory_pointer_down(ui) || game_build_pointer_down(ui);
                ui_gesture_down(&gesture,x,y,qlcg_time_ms());
                last_pointer_x=x;last_pointer_y=y;
                horizontal_drag=false;ui->touch_drag_horizontal=false;scroll_remainder=0;
                pan_canvas=g_app.screen==SCREEN_IN_GAME && g_app.view_mode==VIEW_MODE_ATLAS &&
                    g_app.world && !game_atlas_over_ui(ui) && !g_app.river_craft.active && !g_app.road_craft.active && g_app.atlas.eng_tool==ENG_TOOL_NONE;
                app_river_craft_pointer(true,true);
            }
        } else if(action==AMOTION_EVENT_ACTION_MOVE) {
            if(id!=pinch_first && id!=pinch_second)ui_touch_move(&g_app.touch,ui,id,x,y);
            if(id==mouse_pointer && !gesture.cancelled) {
                bool was_dragged=gesture.dragged;
                bool dragged=ui_gesture_move(&gesture,x,y,density);
                float dx=x-(was_dragged?last_pointer_x:gesture.start_x);
                float dy=y-(was_dragged?last_pointer_y:gesture.start_y);
                last_pointer_x=x;last_pointer_y=y;
                ui->mouse_x=(int)x;ui->mouse_y=(int)y;
                if(dragged) {
                    if(pan_canvas) {
                        g_app.atlas.dragging=true;
                        qlcg_atlas_drag(&g_app.atlas,g_app.world,x,y,dx,dy);
                    } else if(id!=g_app.touch.look_pointer && (!game_build_open() || (game_build_stores_open() && !game_build_warehouse_dragging())) &&
                              (g_app.screen!=SCREEN_IN_GAME || game_scene_over_ui(ui) ||
                              (g_app.view_mode==VIEW_MODE_ATLAS && game_atlas_over_ui(ui)))) {
                        if(!was_dragged)horizontal_drag=fabsf(x-gesture.start_x)>fabsf(y-gesture.start_y)*1.2f;
                        ui->touch_drag_horizontal=horizontal_drag;
                        if(!horizontal_drag) {
                            scroll_remainder+=dy*120/(48*fmaxf(1,ui->met.size));
                            int wheel=(int)scroll_remainder;ui->wheel_delta+=wheel;scroll_remainder-=wheel;
                        }
                    }
                    app_river_craft_pointer(false,ui->mouse_down);
                }
            }
        }
        if(up) {
            ui_touch_up(&g_app.touch,ui,id);
            if(id==mouse_pointer) {
                release_x=(int)x;release_y=(int)y;
                bool clicked=ui_gesture_up(&gesture,x,y,qlcg_time_ms(),density);
                release_click=clicked && (!inventory_pointer || g_app.inventory_ui.open || game_build_stores_open());
                release_double_tap=release_click && gesture.double_tap;
                if(ui->mouse_pressed) {
                    ui->mouse_x=(int)gesture.start_x;ui->mouse_y=(int)gesture.start_y;
                    release_pending=true;
                }
                else mouse_release(ui);
                app_river_craft_pointer(false,false);g_app.atlas.dragging=false;mouse_pointer=-1;pan_canvas=inventory_pointer=false;
            }
        }
    }
    if(press)pinch_motion(event,action,index);
}

void android_main(struct android_app *app) {
    initialized=graphics=resumed=focused=save_requested=false;text_id=0;
    host=app;
    if((*app->activity->vm)->AttachCurrentThread(app->activity->vm,&game_env,NULL)!=JNI_OK){
        GameActivity_finish(app->activity);
        return;
    }
    app->onAppCmd=command;android_app_set_motion_event_filter(app,all_motion);
    FramePacer pacer;qlcg_frame_pacer_init(&pacer);
    while(!app->destroyRequested) {
        struct android_poll_source *source;int events;
        bool active=initialized && graphics && resumed && focused;
        int timeout=active?0:((initialized && app->window && resumed && focused)?250:-1);
        int result=ALooper_pollOnce(timeout,NULL,&events,(void **)&source);
        while(result>=0) {
            if(source)source->process(app,source);
            if(app->destroyRequested)break;
            result=ALooper_pollOnce(0,NULL,&events,(void **)&source);
        }
        if(save_requested) { save_requested=false;app_save_current(SAVE_SLOT_AUTO,false); }
        if(app->destroyRequested)break;
        if(initialized && !graphics && app->window && resumed && focused) {
            if(qlcg_egl_open(&egl,app->window,0,0)) {
                graphics=app_graphics_restore();last_ms=qlcg_time_ms();clear_input();
                if(!graphics)qlcg_egl_close(&egl);
            }
        }
        if(!initialized || !graphics || !resumed || !focused)continue;
        if(release_pending)mouse_release(&g_app.ui);
        struct android_input_buffer *input=android_app_swap_input_buffers(app);
        if(input) {
            for(uint64_t i=0;i<input->motionEventsCount;i++)motion(&input->motionEvents[i]);
            for(uint64_t i=0;i<input->keyEventsCount;i++) {
                GameActivityKeyEvent *k=&input->keyEvents[i];
                if(k->action==AKEY_EVENT_ACTION_DOWN && k->keyCode==AKEYCODE_BACK) {
                    if(app->softwareKeyboardVisible)GameActivity_hideSoftInput(app->activity,0);
                    else app_input_key_down(QL_KEY_ESCAPE,false);
                }
            }
            android_app_clear_motion_events(input);android_app_clear_key_events(input);
        }
        g_app.win_w=ANativeWindow_getWidth(app->window);g_app.win_h=ANativeWindow_getHeight(app->window);
        double start=qlcg_time_ms();float dt=qlcg_clampf((float)((start-last_ms)*.001),.001f,.05f);last_ms=start;
        g_app.ui.device_density=atomic_load(&density_percent)/100.f;
        for(int i=0;i<4;i++)g_app.ui.system_edges[i]=(float)atomic_load(&system_edges[i]);
        if(atomic_exchange(&back_requested,false)) {
            if(app->softwareKeyboardVisible)GameActivity_hideSoftInput(app->activity,0);
            else app_input_key_down(QL_KEY_ESCAPE,false);
        }
        sync_text();app_update(dt);app_render_frame(dt);
        if(!g_app.running) { GameActivity_finish(app->activity);break; }
        qlcg_frame_pacer_wait(&pacer,start,g_app.settings.frame_rate);
    }
    if(initialized) { if(g_app.world)app_save_current(SAVE_SLOT_AUTO,false);app_shutdown(); }
    qlcg_android_release_activity(game_env,app->activity->javaGameActivity);
    (*app->activity->vm)->DetachCurrentThread(app->activity->vm);
}
#endif
