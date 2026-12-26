/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * App controller: GO gestures, tabs, custom text, settings frozen while
 * signalling.
 */
#include "tests.h"
#include "test_util.h"
#include "fake_host.h"
#include "sos_app.h"

typedef struct {
    fake_clock_t clk;
    fake_host_t  host;
    sos_app_t    app;
    int          changes;
} fix_t;

static void changed_cb(void *ctx) { ((fix_t *)ctx)->changes++; }

static void fix_init(fix_t *f)
{
    memset(f, 0, sizeof(*f));
    f->clk.t = 777;
    fake_host_init(&f->host, 50);
    sos_app_cfg_t cfg = { .clock = { fake_clock_now, &f->clk },
        .host = fake_host_iface(&f->host), .on_change = changed_cb, .ui_ctx = f };
    sos_app_init(&f->app, &cfg);
}

static void tick(fix_t *f, uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) { f->clk.t++; sos_app_poll(&f->app); }
}

/* hold GO, let it go, and wait for the first flash */
static void hold_start(fix_t *f)
{
    sos_app_go_down(&f->app);
    tick(f, SOS_HOLD_MS + 10);
    sos_app_go_up(&f->app);
    tick(f, SOS_PART_MS + SOS_DARK_MS);
}

static void end_taps(fix_t *f)
{
    sos_app_touch(&f->app, f->clk.t);
    tick(f, 150);
    sos_app_touch(&f->app, f->clk.t);
}

void test_app(void)
{
    test_group("GO gestures");
    static fix_t f;
    fix_init(&f);

    ROW_INT("starts on the SOS tab", SOS_TAB_SOS, f.app.tab);
    ROW_INT("default profile is Normal", SOS_PROFILE_NORMAL, f.app.profile);
    ROW_INT("default brightness", 80, f.app.brightness);
    ROW_INT("hold time is 1000 ms", 1000, SOS_HOLD_MS);

    sos_app_go_down(&f.app);
    tick(&f, 500);
    ROW_INT("progress after 500 ms of holding", 500, sos_app_go_progress(&f.app));
    ROW_BOOL("not started after 500 ms", false, sos_app_signalling(&f.app));
    sos_app_go_up(&f.app);
    ROW_INT("progress after letting go", 0, sos_app_go_progress(&f.app));
    ROW_BOOL("letting go early does not start", false, sos_app_signalling(&f.app));

    /* GO held for a second: the page parts, it is dark, then the first flash */
    sos_app_go_down(&f.app);
    tick(&f, SOS_HOLD_MS - 1);
    ROW_INT("999 ms: still the page", SOS_PH_PAGE, f.app.phase);
    tick(&f, 1);
    ROW_INT("1000 ms: the page parts", SOS_PH_PARTING, f.app.phase);
    ROW_BOOL("parting: no signal yet", false, sos_app_signalling(&f.app));
    ROW_INT("parting: the host was not asked for anything", 0, f.host.n_log);
    ROW_INT("progress is 0 once fired", 0, sos_app_go_progress(&f.app));
    tick(&f, SOS_PART_MS - 1);
    ROW_INT("559 ms later: still parting", SOS_PH_PARTING, f.app.phase);
    tick(&f, 1);
    ROW_INT("560 ms later: the lamp", SOS_PH_SIGNAL, f.app.phase);
    ROW_BOOL("the lamp is dark first", false, sos_player_level(&f.app.player));
    {
        uint32_t at = 0;
        bool on = false;
        ROW_BOOL("the first flash is told ahead", true, sos_player_next_edge(&f.app.player, &at, &on) && on);
        ROW_INT("the first flash comes 400 ms after the parting", 400, (long long)(at - f.clk.t));
    }
    tick(&f, SOS_DARK_MS - 1);
    ROW_BOOL("399 ms: dark", false, sos_player_level(&f.app.player));
    tick(&f, 1);
    ROW_BOOL("400 ms: the light is on", true, sos_player_level(&f.app.player));

    /* GO does nothing while it signals */
    sos_app_go_up(&f.app);
    ROW_BOOL("lifting the finger that started it does not stop it", true, sos_app_signalling(&f.app));
    tick(&f, 3000);
    sos_app_go_down(&f.app); tick(&f, 40); sos_app_go_up(&f.app);
    ROW_BOOL("a tap on GO does not stop it", true, sos_app_signalling(&f.app));
    sos_app_go_down(&f.app); tick(&f, 3000); sos_app_go_up(&f.app);
    ROW_BOOL("a hold on GO does not stop it", true, sos_app_signalling(&f.app));

    /* the double tap ends it, the page comes back */
    sos_app_touch(&f.app, f.clk.t);
    ROW_BOOL("one touch does not stop it", true, sos_app_signalling(&f.app));
    tick(&f, 200);
    sos_app_touch(&f.app, f.clk.t);
    ROW_BOOL("the second touch ends it (on touch down)", false, sos_app_signalling(&f.app));
    ROW_BOOL("light is off", false, sos_player_level(&f.app.player));
    ROW_INT("the page comes back", SOS_PH_RETURN, f.app.phase);
    sos_app_go_down(&f.app); tick(&f, SOS_RETURN_MS - 1);
    ROW_INT("759 ms later: still on the way back", SOS_PH_RETURN, f.app.phase);
    tick(&f, 1);
    ROW_INT("760 ms later: the page", SOS_PH_PAGE, f.app.phase);
    tick(&f, 2000);
    ROW_BOOL("a press of GO that began on the way back does not start", false, sos_app_busy(&f.app));
    sos_app_go_up(&f.app);

    /* a lock while the page parts: no signal comes after it */
    sos_app_go_down(&f.app); tick(&f, SOS_HOLD_MS + 100); sos_app_go_up(&f.app);
    ROW_INT("parting again", SOS_PH_PARTING, f.app.phase);
    sos_app_on_lock(&f.app);
    tick(&f, 3000);
    ROW_BOOL("a lock while the page parts: no signal", false, sos_app_busy(&f.app));
    ROW_INT("and the host was asked for one signal only", 1, fake_host_count(&f.host, CALL_AWAKE));

    test_group("settings during a signal");
    hold_start(&f);
    sos_app_set_tab(&f.app, SOS_TAB_CUSTOM);
    sos_app_set_profile(&f.app, SOS_PROFILE_RESERVE);
    sos_app_set_brightness(&f.app, 15);
    ROW_INT("tab cannot change while signalling", SOS_TAB_SOS, f.app.tab);
    ROW_INT("profile cannot change while signalling", SOS_PROFILE_NORMAL, f.app.profile);
    ROW_INT("brightness cannot change while signalling", 80, f.app.brightness);
    sos_app_set_end(&f.app, 3, SOS_LOCK_OFF, 25);
    ROW_INT("how it ends cannot change while signalling", 2, f.app.end_taps);
    end_taps(&f);
    sos_app_set_brightness(&f.app, 15);
    ROW_INT("nor on the way back", 80, f.app.brightness);
    tick(&f, SOS_RETURN_MS);
    sos_app_set_profile(&f.app, SOS_PROFILE_COUNT);
    ROW_INT("an invalid profile is ignored", SOS_PROFILE_NORMAL, f.app.profile);

    test_group("custom Morse tab");
    fix_init(&f);
    sos_app_set_tab(&f.app, SOS_TAB_CUSTOM);
    ROW_INT("custom tab with no text: no sequence", 1, sos_app_current_seq(&f.app) == NULL);
    hold_start(&f);
    ROW_BOOL("hold GO with no text: no signal", false, sos_app_signalling(&f.app));
    ROW_INT("hold GO with no text: start result", SOS_START_EMPTY, f.app.last_start);
    ROW_BOOL("hold GO with no text: flagged for the UI", true, f.app.start_refused_empty);
    sos_app_set_text(&f.app, "A");
    ROW_BOOL("typing a character takes the amber flag away", false, f.app.start_refused_empty);
    sos_app_set_text(&f.app, "");
    ROW_INT("hold GO with no text: no host call", 0, f.host.n_log);

    ROW_INT("set text 'SOS 12'", SOS_TEXT_OK, sos_app_set_text(&f.app, "SOS 12"));
    ROW_INT("character count", 6, (long long)f.app.text_chars);
    ROW_BOOL("custom sequence valid", true, f.app.custom_valid);
    ROW_INT("custom repeat gap", 14, f.app.seq_custom.repeat_units);
    ROW_INT("the sequence on the custom tab is the custom one", 1, sos_app_current_seq(&f.app) == &f.app.seq_custom);
    sos_app_set_tab(&f.app, SOS_TAB_SOS);
    ROW_INT("the sequence on the SOS tab is SOS", 1, sos_app_current_seq(&f.app) == &f.app.seq_sos);
    ROW_INT("SOS repeat gap", 7, f.app.seq_sos.repeat_units);
    sos_app_set_tab(&f.app, SOS_TAB_CUSTOM);

    ROW_INT("a text with ! is refused by set_text", SOS_TEXT_BAD_CHAR, sos_app_set_text(&f.app, "HELP!"));
    ROW_STR("the refused text did not replace the stored one", "SOS 12", f.app.text);
    ROW_BOOL("a field holding a refused text is not sendable", false, f.app.custom_valid);

    ROW_INT("empty text", SOS_TEXT_EMPTY, sos_app_set_text(&f.app, ""));
    ROW_BOOL("empty text: nothing to send", false, f.app.custom_valid);

    sos_app_set_text(&f.app, "SOS 12");
    hold_start(&f);
    ROW_BOOL("custom text signalling", true, sos_app_signalling(&f.app));
    ROW_INT("custom text: pass length 14 units gap, shown by the player", 14, f.app.player.seq.repeat_units);
    end_taps(&f);
    tick(&f, SOS_RETURN_MS);
    ROW_BOOL("stopped", false, sos_app_signalling(&f.app));
    ROW_BOOL("phone restored", true, fake_host_pristine(&f.host) && f.host.backlight == 50);

    /* the UI is told about changes */
    int before = f.changes;
    sos_app_set_brightness(&f.app, 30);
    ROW_BOOL("a setting change reaches the UI", true, f.changes > before);
}
