/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * SOS Light on the SimpleGo Phone (sg_app.h, SDK 3): the page, GO, the
 * signal's requests to the host and what the App keeps.
 *
 * The signal's light is the host's lamp: a white screen with nothing on it,
 * and the host switches the backlight at the times the player scheduled.
 * Every way out of a signal (the taps, back, a lock, the page going) ends in
 * the same restore, and the host restores by itself when the page goes.
 */
#include "sos_phone.h"

#include <string.h>

#include "esp_heap_caps.h"
#include "lvgl.h"
#include "sos_app.h"
#include "sos_saved.h"
/* by path: ui/ holds the PC's lv_conf.h, which the Phone's build must not see */
#include "../ui/sos_ui.h"

#if SG_APP_SDK_VERSION < 3
#error "SOS Light needs the Phone's App SDK 3 (sg_app.h): the lamp with nothing on it"
#endif

#define HOLD_PRESS_MS   300     /* a longer press let go early is no tap */

typedef struct {
    sos_app_t app;
    const sg_app_page_host_t *h;
    lv_obj_t *scr;
    uint32_t go_t0;
    bool go_panel;              /* this press of GO closed a panel */
    bool closing;               /* the page goes: nothing comes back */
    uint8_t saved[SOS_SAVED_SIZE];      /* the settings as they were opened or last stored */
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

static bool flashlight(const page_t *p)
{
    const sos_seq_t *q = sos_app_current_seq(&p->app);
    return q && q->steady;
}

/* the start asks for the level first: the screen becomes a lamp here, dark
 * until the first flash; the flashlight goes on from the white the page ends in */
static sos_host_result_t op_backlight(void *ctx, uint8_t percent)
{
    page_t *p = ctx;
    if (p->h->set_backlight(p->h->ctx, percent) != SG_APP_OK) return SOS_HOST_ERROR;
    return p->h->lamp(p->h->ctx, flashlight(p) ? SG_APP_LAMP_LIT : SG_APP_LAMP_DARK) ? SOS_HOST_OK : SOS_HOST_ERROR;
}

static void save(page_t *p);

static sos_host_result_t op_awake(void *ctx)
{
    page_t *p = ctx;
    if (!flashlight(p)) save(p);        /* a long signal may end with the battery */
    return res(p->h->keep_awake(p->h->ctx));
}

static sos_host_result_t op_restore(void *ctx)
{
    page_t *p = ctx;
    if (!p->closing) sos_ui_signal_over();      /* the way back begins, drawn while it is dark */
    return res(p->h->release(p->h->ctx));
}

/* ---- the clock and the light ---- */

static uint32_t now_ms(void *ctx)
{
    page_t *p = ctx;
    return p->h->now_ms(p->h->ctx);
}

/* the next edge of the player, armed exactly at its time */
static void arm(void *ctx)
{
    page_t *p = ctx;
    uint32_t next;
    bool on;
    if (sos_player_next_edge(&p->app.player, &next, &on)) p->h->light_at(p->h->ctx, next, on);
}

/* the lamp is there, the player has started */
static void armed(void *ctx)
{
    page_t *p = ctx;
    if (flashlight(p)) save(p);         /* not before: the way into the light would wait for it */
    arm(p);
}

static void light(void *ctx, bool on, uint32_t t)
{
    (void)t;
    page_t *p = ctx;
    p->h->light(p->h->ctx, on);
    arm(p);
}

/* ---- the UI's other requests ---- */

static void chevron(void *ctx)
{
    page_t *p = ctx;
    p->h->close(p->h->ctx);
}

static bool decode(void *ctx, const uint8_t *jpeg, size_t len, uint16_t w, uint16_t h, uint8_t *out)
{
    page_t *p = ctx;
    return p->h->picture(p->h->ctx, jpeg, len, w, h, out);
}

static sg_app_pic_t pic(const sos_pic_t *p)
{
    return p ? (sg_app_pic_t){ p->buf->data, (uint16_t)p->w, (uint16_t)p->h } : (sg_app_pic_t){ 0 };
}

static bool engine(void *ctx, const sos_job_t *j)
{
    page_t *p = ctx;
    if (!j) return p->h->pixels(p->h->ctx, NULL);
    const sg_app_pixels_t job = {
        .from = pic(j->from), .x = (uint16_t)j->x, .y = (uint16_t)j->y, .w = (uint16_t)j->w, .h = (uint16_t)j->h,
        .over = pic(j->over), .colour = j->colour, .mix = (uint8_t)(j->mix * 255u / 256u),
        .scale16 = (uint8_t)j->scale16, .to = j->to, .to_w = (uint16_t)j->to_w, .to_h = (uint16_t)j->to_h,
        .to_x = (uint16_t)j->to_x, .to_y = (uint16_t)j->to_y, .alone = j->alone, .later = j->later,
    };
    return p->h->pixels(p->h->ctx, &job);
}

/* internal RAM, about 46 KB for less than two seconds */
static void *fast(void *ctx, void *p, size_t n)
{
    (void)ctx;
    if (n) return heap_caps_aligned_alloc(64, n, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT);
    heap_caps_free(p);
    return NULL;
}

#if CONFIG_IDF_TARGET_ESP32P4
/* the vector unit (sos_pie.S) */
extern void sos_pie_mix2c(uint8_t *dst, const uint8_t *a, const uint8_t *b, const uint8_t *par, int blocks);
extern void sos_pie_grow(uint8_t *dst, const uint8_t *src, const uint16_t *at, const uint8_t *wa, const uint8_t *wb,
                         int blocks, uint8_t *buf);

/* whole blocks of 16 pixels, and rows that begin on a multiple of 16 bytes */
static bool blocks(const void *a, const void *b, const void *c, int32_t n)
{
    return n > 0 && (((uintptr_t)a | (uintptr_t)b | (uintptr_t)c | (uint32_t)n) & 15u) == 0;
}

static bool mix2c(uint8_t *dst, const uint8_t *a, const uint8_t *b, uint32_t rgb, unsigned wa, unsigned wc, int32_t n)
{
    static _Alignas(16) uint8_t par[80];
    static uint32_t of = UINT32_MAX;            /* the colour in par */
    const unsigned wb = 256u - wa - wc;
    if (!blocks(dst, a, b, n) || wa > 255 || wb > 255 || wc > 255) return false;        /* a weight is a byte */
    par[0] = (uint8_t)wa;
    par[1] = (uint8_t)wb;
    par[2] = (uint8_t)wc;
    if (of != rgb) {
        memset(par + 16, 128, 16);
        for (int i = 0; i < 48; i++) par[32 + i] = (uint8_t)(rgb >> (8 * (i % 3)));
        of = rgb;
    }
    sos_pie_mix2c(dst, a, b, par, (int)n / 16);
    return true;
}

static bool grow(uint8_t *dst, const uint8_t *src, const uint16_t *at, const uint8_t *wa, const uint8_t *wb, int32_t n)
{
    static _Alignas(16) uint8_t buf[144];
    if (!blocks(dst, wa, wb, n)) return false;
    if (!buf[128]) memset(buf + 128, 128, 16);
    sos_pie_grow(dst, src, at, wa, wb, (int)n / 16, buf);
    return true;
}
#else
#define mix2c NULL
#define grow  NULL
#endif

static void keyboard_away(void *ctx)
{
    page_t *p = ctx;
    p->h->keyboard(p->h->ctx, NULL);
}

static void dock_shift(void *ctx, int px)
{
    page_t *p = ctx;
    p->h->dock_shift(p->h->ctx, px);
    lv_obj_set_height(p->scr, px ? SG_APP_SCREEN_H : SG_APP_PAGE_H);
}

static void every_frame(void *ctx, bool on)
{
    page_t *p = ctx;
    p->h->every_frame(p->h->ctx, on);
}

/* ---- what the App keeps (sealed with the profile by the host) ---- */

/* Written only when something is different from what was opened: a lock
 * closes the page, and a write to flash would hold the lock screen back. And
 * a record this version cannot read stays where it is until the user changes
 * something. */
static void save(page_t *p)
{
    uint8_t rec[SOS_SAVED_SIZE];
    sos_saved_write(&p->app, rec);
    if (memcmp(rec, p->saved, sizeof(rec)) != 0 && p->h->save(p->h->ctx, rec, sizeof(rec)))
        memcpy(p->saved, rec, sizeof(rec));
    memset(rec, 0, sizeof(rec));
}

static void load(page_t *p)
{
    uint8_t rec[SOS_SAVED_SIZE + 64];           /* a longer one is seen as one */
    size_t n = 0;
    if (p->h->load(p->h->ctx, rec, sizeof(rec), &n)) (void)sos_saved_read(&p->app, rec, n);
    memset(rec, 0, sizeof(rec));
    sos_saved_write(&p->app, p->saved);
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
    load(p);
    const sos_tools_t tools = { .ctx = p, .engine = engine, .fast = fast, .mix2c = mix2c, .grow = grow };
    const sos_ui_cfg_t uc = {
        .ctx = p, .on_close = chevron, .decode = decode, .keyboard_away = keyboard_away,
        .dock_shift = dock_shift, .every_frame = every_frame, .tools = &tools, .light = light, .armed = armed,
    };
    sos_ui_create(p->scr, &p->app, &uc);
    /* the UI cleared the screen's style, its place and size with it */
    lv_obj_set_pos(p->scr, 0, 0);
    lv_obj_set_size(p->scr, SG_APP_PAGE_W, SG_APP_PAGE_H);
    lv_obj_add_event_cb(sos_ui_textarea(), ta_keyboard, LV_EVENT_CLICKED, p);
    return p;
}

static void page_close(void *state, sg_app_page_why_t why, void *ctx)
{
    (void)ctx;
    page_t *p = state;
    p->closing = true;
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
        p->go_t0 = now_ms(p);
        p->go_panel = !sos_ui_go_down();
        return false;
    }
    if (p->go_panel) {              /* that press was for the panel */
        p->go_panel = false;
        return ev == SG_APP_GO_UP;
    }
    bool fired = p->app.go_fired;
    uint32_t held = now_ms(p) - p->go_t0;
    sos_app_go_up(&p->app);
    /* a hold let go early is no tap: the page stays */
    return ev == SG_APP_GO_UP && (fired || held >= HOLD_PRESS_MS);
}

/* the host's way back: an open panel first; nothing on the way to the signal */
static bool page_back(void *state, void *ctx)
{
    (void)ctx;
    page_t *p = state;
    return sos_app_busy(&p->app) || sos_ui_panel_close();
}

static void page_touch(void *state, uint32_t t_ms, void *ctx)
{
    (void)ctx;
    page_t *p = state;
    sos_app_touch(&p->app, t_ms);
}

static const sg_hook_page_ops_t PAGE = {
    .flags = SG_APP_PAGE_GO_HOLD,   /* "Hold GO to signal" */
    .open = page_open,
    .close = page_close,
    .go = page_go,
    .back = page_back,
    .touch = page_touch,
};

static const sg_hook_t HOOKS[] = {
    { SG_HOOK_PAGE, "S_SOS_NAME", &PAGE, NULL },
};

/* what the Store says about it (each sentence true for this firmware) */
static const sg_app_info_t INFO = {
    .line_key = "S_SOS_LINE",
    .about_key = "S_SOS_ABOUT",
    .does = { "S_SOS_D1", "S_SOS_D2", "S_SOS_D3", "S_SOS_D4", "S_SOS_D5", "S_SOS_D6" },
    .news = { "S_SOS_N1", "S_SOS_N2", "S_SOS_N3", "S_SOS_N4" },
    .date = 20261226,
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
    .version = 2,
    .default_state = SG_APP_ABSENT,
    .deactivate_policy = SG_APP_STOP_KEEP_DATA,
    .hooks = HOOKS,
    .n_hooks = SG_APP_COUNT_OF(HOOKS),
    .remove_warning_key = "S_SOS_LOST",
    .info = &INFO,
};
