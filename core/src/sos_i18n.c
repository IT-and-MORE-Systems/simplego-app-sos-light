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
    [SOS_T_TAB_LIGHT]           = {"tab_light", "Flashlight", "Taschenlampe"},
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
    [SOS_T_HOLD_LIGHT]          = {"hold_light", "Hold GO for light", "GO halten für Licht"},
    [SOS_T_LIGHT_ONLY]          = {"light_only", "Light only. No emergency call.", "Nur Licht. Kein Notruf."},
    [SOS_T_REFUSED_CHAR]        = {"refused_char", "\"%s\" has no Morse code", "\xE2\x80\x9E%s\xE2\x80\x9C hat keinen Morsecode"},
    [SOS_T_CUSTOM_PLACEHOLDER]  = {"custom_placeholder", "Type your message", "Nachricht eingeben"},
    [SOS_T_TRANSLIT_NOTE]       = {"translit_note", "%s is sent as %s", "%s wird als %s gesendet"},
    [SOS_T_END_TITLE]           = {"end_title", "How the signal ends", "So endet das Signal"},
    [SOS_T_END_WITH]            = {"end_with", "With", "Mit"},
    [SOS_T_END_DOUBLE]          = {"end_double", "Double tap", "Doppeltipp"},
    [SOS_T_END_TRIPLE]          = {"end_triple", "Triple tap", "Dreifachtipp"},
    [SOS_T_END_LOCK]            = {"end_lock", "Nothing ends it for", "Nichts beendet es für"},
    [SOS_T_END_OFF]             = {"end_off", "Off", "Aus"},
    [SOS_T_END_15]              = {"end_15", "15 min", "15 Min."},
    [SOS_T_END_OWN]             = {"end_own", "Custom", "Eigene"},
    [SOS_T_END_MIN]             = {"end_min", "min", "Min."},
    [SOS_T_END_LINE_DOUBLE]     = {"end_line_double", "Double tap ends it", "Doppeltipp beendet es"},
    [SOS_T_END_LINE_TRIPLE]     = {"end_line_triple", "Triple tap ends it", "Dreifachtipp beendet es"},
    [SOS_T_END_LINE_DOUBLE_AFTER] = {"end_line_double_after", "Double tap ends it after %s min",
                                     "Doppeltipp beendet es nach %s Min."},
    [SOS_T_END_LINE_TRIPLE_AFTER] = {"end_line_triple_after", "Triple tap ends it after %s min",
                                     "Dreifachtipp beendet es nach %s Min."},
    [SOS_T_END_NOTE_DOUBLE]     = {"end_note_double",
        "A double tap anywhere on the screen. Nothing else shows while it signals.",
        "Ein Doppeltipp irgendwo auf dem Display. Sonst ist beim Signal nichts zu sehen."},
    [SOS_T_END_NOTE_TRIPLE]     = {"end_note_triple",
        "A triple tap anywhere on the screen. Nothing else shows while it signals.",
        "Ein Dreifachtipp irgendwo auf dem Display. Sonst ist beim Signal nichts zu sehen."},
    [SOS_T_END_NOTE_DOUBLE_1]   = {"end_note_double_1",
        "For 1 minute no touch ends the light. Then a double tap does.",
        "1 Minute lang beendet keine Berührung das Licht. Danach beendet es ein Doppeltipp."},
    [SOS_T_END_NOTE_TRIPLE_1]   = {"end_note_triple_1",
        "For 1 minute no touch ends the light. Then a triple tap does.",
        "1 Minute lang beendet keine Berührung das Licht. Danach beendet es ein Dreifachtipp."},
    [SOS_T_END_NOTE_DOUBLE_N]   = {"end_note_double_n",
        "For %s minutes no touch ends the light. Then a double tap does.",
        "%s Minuten lang beendet keine Berührung das Licht. Danach beendet es ein Doppeltipp."},
    [SOS_T_END_NOTE_TRIPLE_N]   = {"end_note_triple_n",
        "For %s minutes no touch ends the light. Then a triple tap does.",
        "%s Minuten lang beendet keine Berührung das Licht. Danach beendet es ein Dreifachtipp."},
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
