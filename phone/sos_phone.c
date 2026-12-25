/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * SOS Light on the SimpleGo Phone (sg_app.h, SDK 2): the page, GO, the
 * signal's requests to the host and what the App keeps.
 *
 * The signal's light is the host's lamp: the App shows its white overlay and
 * the host switches the backlight, at the times the player scheduled. Every
 * way out of a signal (GO, back, a lock, the page going) ends in the same
 * restore, and the host restores by itself when the page goes.
 */
#include "sos_phone.h"

#include <string.h>

#include "esp_heap_caps.h"
#include "lvgl.h"
#include "sos_app.h"
/* by path: ui/ holds the PC's lv_conf.h, which the Phone's build must not see */
#include "../ui/sos_ui.h"

#define SAVED_VERSION   1
#define HOLD_PRESS_MS   300     /* a longer press let go early is no tap */

typedef struct {
    uint8_t version, brightness, profile, tab;
    char text[SOS_TEXT_MAX_BYTES];
} saved_t;

typedef struct {
    sos_app_t app;
    const sg_app_page_host_t *h;
    lv_obj_t *scr;
    uint32_t go_t0;
    bool go_used;               /* this press stopped a signal */
    saved_t saved;              /* what the host has stored */
} page_t;

/* ---- the player's host (sos_host_t), on the App host's requests ---- */

static sos_host_result_t res(sg_app_err_t e)
{
    return e == SG_APP_OK ? SOS_HOST_OK : SOS_HOST_ERROR;
}

static sos_host_result_t op_background(void *ctx)
{
    page_t *p = ctx;
    return res(p->h->hold_background(p->h->ctx));
}

static sos_host_result_t op_wifi(void *ctx)
{
    page_t *p = ctx;
    return res(p->h->pause_wifi(p->h->ctx));
}

/* the Phone's firmware does not use Bluetooth: there is nothing to pause */
static sos_host_result_t op_bluetooth(void *ctx)
{
    (void)ctx;
    return SOS_HOST_OK;
}

/* the start asks for the level first: the screen becomes a lamp here, white
 * and dark behind it, so that the first light is exactly on time */
static sos_host_result_t op_backlight(void *ctx, uint8_t percent)
{
    page_t *p = ctx;
    if (p->h->set_backlight(p->h->ctx, percent) != SG_APP_OK) return SOS_HOST_ERROR;
    sos_ui_signal_screen(true);
    p->h->full_screen(p->h->ctx, true);
    return SOS_HOST_OK;
}

static void save(page_t *p);

static sos_host_result_t op_awake(void *ctx)
{
    page_t *p = ctx;
    save(p);                    /* a long signal may end with the battery */
    return res(p->h->keep_awake(p->h->ctx));
}

static sos_host_result_t op_restore(void *ctx)
{
    page_t *p = ctx;
    sos_ui_signal_screen(false);    /* the App page is drawn again while dark */
    return res(p->h->release(p->h->ctx));
}

/* ---- the clock and the light ---- */

static uint32_t now_ms(void *ctx)
{
    page_t *p = ctx;
    return p->h->now_ms(p->h->ctx);
}

/* every edge of the player, and the next one armed exactly at its time */
static void light(void *ctx, bool on, uint32_t t)
{
    (void)t;
    page_t *p = ctx;
    p->h->light(p->h->ctx, on);
    uint32_t next;
    bool next_on;
    if (sos_player_next_edge(&p->app.player, &next, &next_on)) p->h->light_at(p->h->ctx, next, next_on);
}

static void chevron(void *ctx)
{
    page_t *p = ctx;
    p->h->close(p->h->ctx);
}

/* ---- what the App keeps (sealed with the profile by the host) ---- */

static void save(page_t *p)
{
    saved_t s = {
        .version = SAVED_VERSION,
        .brightness = p->app.brightness,
        .profile = (uint8_t)p->app.profile,
        .tab = (uint8_t)p->app.tab,
    };
    memcpy(s.text, p->app.text, strlen(p->app.text) + 1);
    /* written only when something changed: a lock closes the page, and a
     * write to flash would hold the lock screen back */
    if (memcmp(&s, &p->saved, sizeof(s)) != 0 && p->h->save(p->h->ctx, &s, sizeof(s))) p->saved = s;
    memset(&s, 0, sizeof(s));
}

static void load(page_t *p)
{
    saved_t s;
    size_t n = 0;
    if (!p->h->load(p->h->ctx, &s, sizeof(s), &n) || n != sizeof(s) || s.version != SAVED_VERSION) return;
    s.text[sizeof(s.text) - 1] = 0;
    p->saved = s;
    sos_app_set_brightness(&p->app, s.brightness);
    if (s.profile < SOS_PROFILE_COUNT) sos_app_set_profile(&p->app, (sos_profile_t)s.profile);
    sos_app_set_tab(&p->app, s.tab == SOS_TAB_CUSTOM ? SOS_TAB_CUSTOM : SOS_TAB_SOS);
    if (s.text[0]) lv_textarea_set_text(sos_ui_textarea(), s.text);
    memset(&s, 0, sizeof(s));
}

static void ta_keyboard(lv_event_t *e)
{
    page_t *p = lv_event_get_user_data(e);
    p->h->keyboard(p->h->ctx, lv_event_get_target_obj(e));
}

/* ---- the page ---- */

static void *page_open(struct _lv_obj_t *parent, const sg_app_page_host_t *host, void *ctx)
{
    (void)ctx;
    page_t *p = heap_caps_calloc(1, sizeof(page_t), MALLOC_CAP_SPIRAM);
    if (!p) return NULL;
    p->h = host;
    p->scr = lv_obj_create(parent);
    const sos_app_cfg_t ac = {
        .clock = { now_ms, p },
        .host = { p, op_background, op_wifi, op_bluetooth, op_backlight, op_awake, op_restore },
        .lang = host->lang == SG_APP_LANG_DE ? SOS_LANG_DE : SOS_LANG_EN,
    };
    sos_app_init(&p->app, &ac);
    const sos_ui_cfg_t uc = { .on_close = chevron, .ctx = p, .light = light };
    sos_ui_create(p->scr, &p->app, &uc);
    /* the UI cleared the screen's style, its place and size with it */
    lv_obj_set_pos(p->scr, 0, 0);
    lv_obj_set_size(p->scr, SG_APP_PAGE_W, SG_APP_PAGE_H);
    lv_obj_add_event_cb(sos_ui_textarea(), ta_keyboard, LV_EVENT_CLICKED, p);
    load(p);
    sos_ui_refresh();
    return p;
}

static void page_close(void *state, sg_app_page_why_t why, void *ctx)
{
    (void)ctx;
    page_t *p = state;
    if (why == SG_APP_PAGE_LOCK) sos_app_on_lock(&p->app);
    else sos_app_on_close(&p->app);
    save(p);
    p->h->keyboard(p->h->ctx, NULL);
    /* what the user typed is overwritten where it stands, then the page goes */
    lv_obj_t *ta = sos_ui_textarea();
    char *t = (char *)lv_textarea_get_text(ta);
    if (t[0]) memset(t, ' ', strlen(t));
    lv_textarea_set_text(ta, "");
    sos_ui_destroy();
    lv_obj_delete(p->scr);
    memset(p, 0, sizeof(*p));
    heap_caps_free(p);
}

static bool page_go(void *state, sg_app_go_t ev, void *ctx)
{
    (void)ctx;
    page_t *p = state;
    if (ev == SG_APP_GO_DOWN) {
        p->go_used = sos_app_signalling(&p->app);   /* a press while signalling stops it */
        p->go_t0 = now_ms(p);
        sos_app_go_down(&p->app);
        return p->go_used;
    }
    bool fired = p->app.go_fired;
    uint32_t held = now_ms(p) - p->go_t0;
    sos_app_go_up(&p->app);
    /* a hold let go early is no tap: the page stays */
    return ev == SG_APP_GO_UP && (p->go_used || fired || held >= HOLD_PRESS_MS);
}

static bool page_back(void *state, void *ctx)
{
    (void)state;
    (void)ctx;
    return sos_ui_menu_close();
}

static const sg_hook_page_ops_t PAGE = {
    .flags = SG_APP_PAGE_GO_HOLD,   /* "Hold GO to signal" */
    .open = page_open,
    .close = page_close,
    .go = page_go,
    .back = page_back,
};

static const sg_hook_t HOOKS[] = {
    { SG_HOOK_PAGE, "S_SOS_NAME", &PAGE, NULL },
};

/* what the Store says about it (each sentence true for this firmware) */
static const sg_app_info_t INFO = {
    .line_key = "S_SOS_LINE",
    .about_key = "S_SOS_ABOUT",
    .does = { "S_SOS_D1", "S_SOS_D2", "S_SOS_D3", "S_SOS_D4" },
    .news = { "S_SOS_N1" },
    .date = 20261225,
    .category_key = "S_AP_C_SAFETY",
    .scope_key = "S_AP_PROFILE",
    .scope_sub_key = "S_AP_THIS_PROF",
    .stored_key = "S_SOS_STORED",
    .leaves_key = "S_SOS_LEAVES",
    .sees_key = "S_AP_NOTHING",
    .use = { { SG_APP_USE_NETWORK, "S_SOS_U1" },
             { SG_APP_USE_DOCK, "S_SOS_U2" } },
    .know = { "S_SOS_K1", "S_SOS_K2", "S_SOS_K3", "S_SOS_K4" },
    .needs_key = "S_SOS_NEEDS",
    .offline_key = "S_AP_WORKS",
};

const sg_app_desc_t simplego_sos_light_app = {
    .sdk_version = SG_APP_SDK_VERSION,
    .id = SOS_PHONE_APP_ID,
    .name_key = "S_SOS_NAME",
    .version = 1,
    .default_state = SG_APP_ABSENT,
    .deactivate_policy = SG_APP_STOP_KEEP_DATA,
    .hooks = HOOKS,
    .n_hooks = SG_APP_COUNT_OF(HOOKS),
    .remove_warning_key = "S_SOS_LOST",
    .info = &INFO,
};
