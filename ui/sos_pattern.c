/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "sos_pattern.h"

#include <string.h>

#include "sos_theme.h"

#define MAX_MARKS   (SOS_TEXT_MAX_CHARS * 6 + 8)
#define MAX_GROUPS  (SOS_TEXT_MAX_CHARS + 2)
#define MAX_ROWS    16

typedef struct {
    uint16_t first;
    uint8_t  n;
    uint8_t  gap_after;       /* units: 0 (end), 3 letter, 7 word */
} group_t;

typedef struct {
    int16_t x;                /* inside its row, before centring */
    uint8_t row;
    uint8_t units;            /* 1 dot, 3 dash */
} placed_t;

typedef struct {
    int width, height;
    int unit, rows;
    uint8_t marks[MAX_MARKS];          /* 1 or 3 */
    int     n_marks;
    group_t groups[MAX_GROUPS];
    int     n_groups;
    placed_t placed[MAX_MARKS];
    int16_t row_w[MAX_ROWS];
    int16_t row_x0[MAX_ROWS];
    bool    has;
} pat_t;

static void split_groups(pat_t *p, const sos_seq_t *q)
{
    p->n_marks = 0;
    p->n_groups = 0;
    if (!q) return;
    group_t *g = NULL;
    for (unsigned i = 0; i < q->n; i++) {
        uint8_t s = q->seg[i];
        unsigned u = SOS_SEG_UNITS(s);
        if (SOS_SEG_IS_ON(s)) {
            if (!g) {
                if (p->n_groups >= MAX_GROUPS) return;
                g = &p->groups[p->n_groups++];
                g->first = (uint16_t)p->n_marks;
                g->n = 0;
                g->gap_after = 0;
            }
            if (p->n_marks >= MAX_MARKS) return;
            p->marks[p->n_marks++] = (uint8_t)u;
            g->n++;
        } else if (u >= SOS_GAP_LETTER_UNITS && g) {
            g->gap_after = (uint8_t)u;
            g = NULL;
        }
    }
}

static int group_w(const pat_t *p, const group_t *g, int u)
{
    int w = 0;
    for (int k = 0; k < g->n; k++) w += p->marks[g->first + k] * u;
    return w + (g->n - 1) * u;
}

/* word = groups from i up to the first word gap */
static int word_end(const pat_t *p, int i)
{
    int j = i;
    while (j < p->n_groups - 1 && p->groups[j].gap_after < SOS_GAP_WORD_UNITS) j++;
    return j;
}

static int word_w(const pat_t *p, int i, int j, int u)
{
    int w = 0;
    for (int k = i; k <= j; k++) {
        w += group_w(p, &p->groups[k], u);
        if (k < j) w += p->groups[k].gap_after * u;
    }
    return w;
}

static void place_group(pat_t *p, int gi, int row, int x, int u)
{
    const group_t *g = &p->groups[gi];
    int cx = x;
    for (int k = 0; k < g->n; k++) {
        placed_t *m = &p->placed[g->first + k];
        m->x = (int16_t)cx;
        m->row = (uint8_t)row;
        m->units = p->marks[g->first + k];
        cx += m->units * u + u;
    }
}

/* returns the number of rows, or 0 if it needs more than MAX_ROWS */
static int layout(pat_t *p, int u)
{
    int row = 0, x = 0;
    memset(p->row_w, 0, sizeof(p->row_w));
    int i = 0;
    while (i < p->n_groups) {
        int j = word_end(p, i);
        int ww = word_w(p, i, j, u);
        int gap_before = x > 0 ? p->groups[i - 1].gap_after * u : 0;
        if (ww <= p->width) {
            if (x > 0 && x + gap_before + ww > p->width) {
                row++; x = 0; gap_before = 0;
            }
            if (row >= MAX_ROWS) return 0;
            x += gap_before;
            for (int k = i; k <= j; k++) {
                place_group(p, k, row, x, u);
                x += group_w(p, &p->groups[k], u);
                if (k < j) x += p->groups[k].gap_after * u;
            }
            p->row_w[row] = (int16_t)x;
        } else {
            /* a word wider than the row: letter by letter */
            for (int k = i; k <= j; k++) {
                int gw = group_w(p, &p->groups[k], u);
                int gb = x > 0 ? p->groups[k - 1].gap_after * u : 0;
                if (x > 0 && x + gb + gw > p->width) { row++; x = 0; gb = 0; }
                if (row >= MAX_ROWS) return 0;
                x += gb;
                place_group(p, k, row, x, u);
                x += gw;
                p->row_w[row] = (int16_t)x;
            }
        }
        i = j + 1;
    }
    return row + 1;
}

static int row_pitch(int u) { return u + (u >= 9 ? 12 : 7); }

static void choose(pat_t *p, int fixed_unit)
{
    static const int units[] = { 11, 9, 7, 6, 5, 4, 3 };
    p->rows = 0;
    p->unit = 0;
    if (p->n_groups == 0) return;
    if (fixed_unit > 0) {
        p->unit = fixed_unit;
        p->rows = layout(p, fixed_unit);
        return;
    }
    for (unsigned k = 0; k < sizeof units / sizeof units[0]; k++) {
        int r = layout(p, units[k]);
        if (r > 0 && r * row_pitch(units[k]) - (row_pitch(units[k]) - units[k]) <= p->height) {
            p->unit = units[k];
            p->rows = r;
            return;
        }
    }
    p->unit = 3;
    p->rows = layout(p, 3);
}

static void draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target_obj(e);
    pat_t *p = lv_obj_get_user_data(obj);
    if (!p || p->rows <= 0) return;
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);

    int u = p->unit;
    int pitch = row_pitch(u);
    int total_h = p->rows * pitch - (pitch - u);
    int y0 = a.y1 + (p->height - total_h) / 2;

    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = SOS_COL(SOS_C_GOLD_TOP);
    d.bg_opa = LV_OPA_COVER;
    d.radius = u / 2 + 1;
    for (int r = 0; r < p->rows; r++)
        p->row_x0[r] = (int16_t)((p->width - p->row_w[r]) / 2);
    for (int i = 0; i < p->n_marks; i++) {
        const placed_t *m = &p->placed[i];
        lv_area_t c;
        c.x1 = a.x1 + p->row_x0[m->row] + m->x;
        c.x2 = c.x1 + m->units * u - 1;
        c.y1 = y0 + m->row * pitch;
        c.y2 = c.y1 + u - 1;
        lv_draw_rect(layer, &d, &c);
    }
}

static void delete_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target_obj(e);
    lv_free(lv_obj_get_user_data(obj));
}

lv_obj_t *sos_pattern_create(lv_obj_t *parent, int width, int height)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, width, height);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    pat_t *p = lv_malloc_zeroed(sizeof(*p));
    p->width = width;
    p->height = height;
    lv_obj_set_user_data(obj, p);
    lv_obj_add_event_cb(obj, draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(obj, delete_cb, LV_EVENT_DELETE, NULL);
    return obj;
}

void sos_pattern_set(lv_obj_t *obj, const sos_seq_t *q, int fixed_unit)
{
    pat_t *p = lv_obj_get_user_data(obj);
    split_groups(p, q);
    choose(p, fixed_unit);
    lv_obj_invalidate(obj);
}

int sos_pattern_unit(const lv_obj_t *obj)
{
    const pat_t *p = lv_obj_get_user_data((lv_obj_t *)obj);
    return p->unit;
}

int sos_pattern_rows(const lv_obj_t *obj)
{
    const pat_t *p = lv_obj_get_user_data((lv_obj_t *)obj);
    return p->rows;
}
