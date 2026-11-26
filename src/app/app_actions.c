/* 顶部提示与聊天日志 */
#include "app/app_state.h"
#include "core/i18n.h"
#include "ui/ui_scroll.h"

enum { TUTORIAL_ATTEMPTS = 8 };
static const double tutorial_window_ms = 10000.0;
static struct {
    const char *key;
    double times[TUTORIAL_ATTEMPTS];
    unsigned count;
} tutorial;

/* 推送通知；不带类型时按信息处理 */
void app_push_toast(const char *msg) {
    app_push_toast_k(UI_TOAST_INFO, NULL, msg);
}

/* 带语义类型的通知推送 */
void app_push_toast_k(int kind, const char *title, const char *msg) {
    ui_toast_push(&g_app.toasts, kind, title, msg, 3.6f);
}

void app_tutorial_error(const char *key, double now_ms) {
    if (!g_app.settings.gameplay_hints) {
        tutorial.count = 0;
        return;
    }
    if (!tutorial.count || strcmp(tutorial.key, key) != 0) {
        tutorial.key = key;
        tutorial.count = 0;
    }
    tutorial.times[tutorial.count++] = now_ms;
    if (tutorial.count < TUTORIAL_ATTEMPTS) return;
    if (now_ms - tutorial.times[0] > tutorial_window_ms) {
        memmove(tutorial.times, tutorial.times + 1,
                (TUTORIAL_ATTEMPTS - 1) * sizeof(tutorial.times[0]));
        tutorial.count--;
        return;
    }
    tutorial.count = 0;
    app_push_toast_k(UI_TOAST_TUTORIAL, NULL, tr(key));
}

void app_reset_tutorial_toasts(bool dismiss) {
    tutorial.count = 0;
    if (dismiss) ui_toast_clear_kind(&g_app.toasts, UI_TOAST_TUTORIAL);
}

/* 推送聊天与指令日志 */
void app_push_chat(const char *line) {
    g_app.chat_last_message_ms = qlcg_now_ms();
    if (!line) line = "";
    if (g_app.chat_log_count < MAX_CHAT_MSGS) {
        ui_u8_copy(g_app.chat_logs[g_app.chat_log_count++],
                   sizeof(g_app.chat_logs[0]), line);
    } else {
        for (int i = 0; i < MAX_CHAT_MSGS - 1; i++) {
            memcpy(g_app.chat_logs[i], g_app.chat_logs[i + 1], sizeof(g_app.chat_logs[0]));
        }
        ui_u8_copy(g_app.chat_logs[MAX_CHAT_MSGS - 1],
                   sizeof(g_app.chat_logs[0]), line);
    }
    ui_scroll_reset(&g_app.ui, UIS_CHAT_LIST);
}
