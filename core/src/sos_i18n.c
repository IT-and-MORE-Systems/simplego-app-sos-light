/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "sos_i18n.h"

#include <string.h>

typedef struct {
    const char *key;
    const char *en;
    const char *de;
} row_t;

static const row_t k_rows[SOS_T_COUNT] = {
    [SOS_T_TITLE]               = {"title", "SOS Light", "SOS Light"},
    [SOS_T_READY]               = {"ready", "Ready to signal", "Bereit zum Signal"},
    [SOS_T_NO_INTERNET]         = {"no_internet", "No internet needed", "Kein Internet nötig"},
    [SOS_T_TAB_SOS]             = {"tab_sos", "SOS", "SOS"},
    [SOS_T_TAB_CUSTOM]          = {"tab_custom", "Custom Morse", "Eigener Morsetext"},
    [SOS_T_BRIGHTNESS]          = {"brightness", "Brightness", "Helligkeit"},
    [SOS_T_POWER_PROFILE]       = {"power_profile", "Power profile", "Energieprofil"},
    [SOS_T_PROFILE_NORMAL]      = {"profile_normal", "Normal", "Normal"},
    [SOS_T_PROFILE_NORMAL_LINE] = {"profile_normal_line", "Everything keeps running", "Alles läuft weiter"},
    [SOS_T_PROFILE_SAVER]       = {"profile_saver", "Saver", "Sparen"},
    [SOS_T_PROFILE_SAVER_LINE]  = {"profile_saver_line", "Pauses background apps", "Pausiert Hintergrund-Apps"},
    [SOS_T_PROFILE_RESERVE]     = {"profile_reserve", "Reserve", "Reserve"},
    [SOS_T_PROFILE_RESERVE_LINE] = {"profile_reserve_line", "Pauses radios and background apps", "Pausiert Funk und Hintergrund-Apps"},
    [SOS_T_RESERVE_OFFLINE_NOTE] = {"reserve_offline_note", "No messages arrive while you signal.", "Während des Signals kommen keine Nachrichten an."},
    [SOS_T_HOLD_GO]             = {"hold_go", "Hold GO to signal", "GO halten zum Signalisieren"},
    [SOS_T_LIGHT_ONLY]          = {"light_only", "Light only. No emergency call.", "Nur Licht. Kein Notruf."},
    [SOS_T_STOP_HINT]           = {"stop_hint", "Tap GO to stop", "GO antippen zum Beenden"},
    [SOS_T_REFUSED_CHAR]        = {"refused_char", "\"%s\" has no Morse code", "\xE2\x80\x9E%s\xE2\x80\x9C hat keinen Morsecode"},
    [SOS_T_CUSTOM_PLACEHOLDER]  = {"custom_placeholder", "Type your message", "Nachricht eingeben"},
    [SOS_T_TRANSLIT_NOTE]       = {"translit_note", "%s is sent as %s", "%s wird als %s gesendet"},
};

const char *sos_tr(sos_lang_t lang, sos_text_id_t id)
{
    if ((unsigned)id >= SOS_T_COUNT) return "";
    return lang == SOS_LANG_DE ? k_rows[id].de : k_rows[id].en;
}

const char *sos_text_key(sos_text_id_t id)
{
    if ((unsigned)id >= SOS_T_COUNT) return "";
    return k_rows[id].key;
}

void sos_fmt(char *out, size_t n, const char *tpl, const char *a, const char *b)
{
    size_t o = 0, arg = 0;
    if (!n) return;
    for (const char *p = tpl ? tpl : ""; *p && o + 1 < n; p++) {
        if (p[0] == '%' && p[1] == 's' && arg < 2) {
            const char *v = arg == 0 ? a : b;
            arg++;
            p++;
            for (; v && *v && o + 1 < n; v++) out[o++] = *v;
        } else {
            out[o++] = *p;
        }
    }
    out[o] = 0;
}
