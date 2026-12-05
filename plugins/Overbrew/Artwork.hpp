/*
 * Overbrew - pedal artwork, drawn with cairo.
 *
 * Shared by the scalable plugin UI (UIOverbrew.cpp) and by the modgui
 * renderer (tools/render_modgui.cpp). Everything is drawn in a fixed
 * design space of W x H units; callers scale the cairo context.
 *
 * "The Moka": the face is a full-bleed scene of a curvy stove-top moka
 * pot on a gas hob in a tiled kitchen. Our own pot (rounded body, flared
 * top, brass waist band, small spout and a bolted black handle, no
 * octagonal facet and no maker's mark). HARMONICS and BALANCE are two
 * glass sight glasses on the flanks, the MODEL/CLIP switches are slide
 * switches on the hob, the CHECK lamp is the pilot light and the
 * footswitch is the ignition button. The paint, lettering and the extra
 * switches are ours.
 *
 * Copyright (C) 2026 Dataforte
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <cairo.h>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <utility>

#include "BrandPath.hpp"

namespace ob_art {

constexpr double W = 320.0;
constexpr double H = 580.0;

// ---- palette ---------------------------------------------------------
struct RGB { double r, g, b; };
constexpr RGB kInk       { 0.20, 0.10, 0.05 };
constexpr RGB kInkSoft   { 0.42, 0.26, 0.14 };
constexpr RGB kCream     { 0.965, 0.945, 0.890 };
constexpr RGB kCopper    { 0.70, 0.34, 0.12 };
constexpr RGB kBrass     { 0.62, 0.45, 0.18 };
constexpr RGB kBrassLite { 0.92, 0.77, 0.40 };

// ---- control layout --------------------------------------------------
enum Kind { kSlider, kToggle, kFoot };

struct Control {
    int    param;
    Kind   kind;
    double x, y;       // centre
    double r;          // hit radius (foot)
    double w, h;       // hit box (sliders and toggles)
};

// parameter indices (mirrors DistrhoPluginInfo.h)
enum { P_HARMONICS, P_BALANCE, P_MODEL, P_CLIP, P_BYPASS, P_COUNT };

constexpr double TRACK_TOP = 150.0;
constexpr double TRACK_BOT = 390.0;
constexpr double SLIDER_X[2] = { 47.5, 272.5 };
constexpr double SLIDER_BOX_W = 45.0;
constexpr double SLIDER_BOX_H = 260.0;
constexpr double SLIDER_Y = (TRACK_TOP + TRACK_BOT) / 2.0;   // 270

constexpr double TOG_Y = 480.0;
constexpr double TOG_X[2] = { 107.5, 212.5 };
constexpr double TOG_BOX = 50.0;

constexpr double LED_Y  = 480.0;
constexpr double LED_X  = 160.0;
constexpr double FOOT_Y = 530.0;
constexpr double FOOT_X = 160.0;

constexpr Control kControls[] = {
    { P_HARMONICS, kSlider, SLIDER_X[0], SLIDER_Y, 0, SLIDER_BOX_W, SLIDER_BOX_H },
    { P_BALANCE,   kSlider, SLIDER_X[1], SLIDER_Y, 0, SLIDER_BOX_W, SLIDER_BOX_H },
    { P_MODEL,     kToggle, TOG_X[0],    TOG_Y,   0, TOG_BOX, TOG_BOX },
    { P_CLIP,      kToggle, TOG_X[1],    TOG_Y,   0, TOG_BOX, TOG_BOX },
    { P_BYPASS,    kFoot,   FOOT_X,      FOOT_Y,  26.0, 0, 0 },
};

struct State {
    float value[P_COUNT] = { 6.5f, 9.0f, 1.0f, 0.0f, 0.0f };
};

// ---- helpers ---------------------------------------------------------
inline void set(cairo_t* cr, const RGB& c, double a = 1.0)
{
    cairo_set_source_rgba(cr, c.r, c.g, c.b, a);
}

inline void rounded_rect(cairo_t* cr, double x, double y, double w, double h, double r)
{
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}

inline void ellipse(cairo_t* cr, double x, double y, double rx, double ry)
{
    cairo_save(cr);
    cairo_translate(cr, x, y);
    cairo_scale(cr, rx, ry);
    cairo_arc(cr, 0, 0, 1, 0, 2 * M_PI);
    cairo_restore(cr);
}

inline void ellf(cairo_t* cr, double x, double y, double rx, double ry,
                 const RGB& c, double a = 1.0)
{
    ellipse(cr, x, y, rx, ry);
    set(cr, c, a);
    cairo_fill(cr);
}

enum Align { kLeft, kCenter, kRight };

inline void text(cairo_t* cr, const char* s, double x, double y, double size,
                 const RGB& c, Align align = kCenter, bool bold = true,
                 bool italic = false, const char* family = "DejaVu Sans",
                 double maxw = 0.0, double spacing = 0.0)
{
    cairo_save(cr);
    cairo_select_font_face(cr, family,
                           italic ? CAIRO_FONT_SLANT_ITALIC : CAIRO_FONT_SLANT_NORMAL,
                           bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
    cairo_text_extents_t e;
    cairo_text_extents(cr, s, &e);
    double sx = 1.0;
    if (maxw > 0.0 && e.x_advance > maxw)
        sx = maxw / e.x_advance;
    const double w = e.x_advance * sx + spacing * (std::strlen(s) - 1);
    double x0 = x;
    if (align == kCenter) x0 = x - w / 2;
    else if (align == kRight) x0 = x - w;
    cairo_translate(cr, x0, y);
    cairo_scale(cr, sx, 1.0);
    set(cr, c);
    double cx = 0;
    for (const char* p = s; *p; ++p) {
        char b[2] = { *p, 0 };
        cairo_text_extents(cr, b, &e);
        cairo_move_to(cr, cx, 0);
        cairo_show_text(cr, b);
        cx += e.x_advance + spacing;
    }
    cairo_restore(cr);
    cairo_new_path(cr);
}

inline void spaced(cairo_t* cr, const char* s, double x, double y, double size,
                   double tr, const RGB& c)
{
    text(cr, s, x, y, size, c, kCenter, true, false, "DejaVu Sans", 0.0, tr);
}

inline void vgrad(cairo_t* cr, double y0, double y1,
                  std::initializer_list<std::pair<double, RGB>> stops)
{
    cairo_pattern_t* g = cairo_pattern_create_linear(0, y0, 0, y1);
    for (const auto& s : stops)
        cairo_pattern_add_color_stop_rgb(g, s.first, s.second.r, s.second.g, s.second.b);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
}

inline void radial_fill(cairo_t* cr, double x, double y, double r0, double r1,
                        const RGB& a, double a0, const RGB& b, double a1)
{
    cairo_pattern_t* g = cairo_pattern_create_radial(x, y, r0, x, y, r1);
    cairo_pattern_add_color_stop_rgba(g, 0, a.r, a.g, a.b, a0);
    cairo_pattern_add_color_stop_rgba(g, 1, b.r, b.g, b.b, a1);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
}

inline void alu(cairo_t* cr, double x, double y, double w, double h)
{
    cairo_pattern_t* g = cairo_pattern_create_linear(x, 0, x + w, 0);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.46, 0.47, 0.46);
    cairo_pattern_add_color_stop_rgb(g, 0.16, 0.88, 0.89, 0.87);
    cairo_pattern_add_color_stop_rgb(g, 0.34, 0.97, 0.97, 0.95);
    cairo_pattern_add_color_stop_rgb(g, 0.55, 0.72, 0.73, 0.71);
    cairo_pattern_add_color_stop_rgb(g, 0.78, 0.90, 0.91, 0.88);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.42, 0.43, 0.42);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
}

inline void brass_fill(cairo_t* cr, double x, double y, double w, double h)
{
    cairo_pattern_t* g = cairo_pattern_create_linear(x, y, x + w, y + h);
    cairo_pattern_add_color_stop_rgb(g, 0, kBrassLite.r, kBrassLite.g, kBrassLite.b);
    cairo_pattern_add_color_stop_rgb(g, 0.45, kBrass.r, kBrass.g, kBrass.b);
    cairo_pattern_add_color_stop_rgb(g, 1, kBrassLite.r, kBrassLite.g, kBrassLite.b);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
}

inline void rivet(cairo_t* cr, double x, double y, double r)
{
    cairo_pattern_t* g = cairo_pattern_create_radial(x - r * 0.35, y - r * 0.35,
                                                     r * 0.1, x, y, r);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.82, 0.82, 0.78);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.28, 0.28, 0.26);
    cairo_new_path(cr);
    cairo_arc(cr, x, y, r, 0, 2 * M_PI);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
    cairo_new_path(cr);
}

// ---- parts -----------------------------------------------------------
// A glass sight glass with coffee; the tick scale is on the outside of
// each tube (side = -1 left, +1 right) so the pair reads symmetrically.
inline void sight_tube(cairo_t* cr, double x, double level, int side)
{
    rounded_rect(cr, x - 12, TRACK_TOP - 8, 24, TRACK_BOT - TRACK_TOP + 16, 12);
    cairo_pattern_t* g = cairo_pattern_create_linear(x - 12, 0, x + 12, 0);
    cairo_pattern_add_color_stop_rgba(g, 0, 0.70, 0.80, 0.78, 0.55);
    cairo_pattern_add_color_stop_rgba(g, 0.35, 0.98, 0.99, 0.96, 0.55);
    cairo_pattern_add_color_stop_rgba(g, 0.7, 0.70, 0.80, 0.78, 0.35);
    cairo_pattern_add_color_stop_rgba(g, 1, 0.62, 0.72, 0.70, 0.60);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);

    const double top = TRACK_BOT - (TRACK_BOT - TRACK_TOP) * level;
    cairo_save(cr);
    rounded_rect(cr, x - 10, TRACK_TOP - 6, 20, TRACK_BOT - TRACK_TOP + 12, 10);
    cairo_clip(cr);
    cairo_new_path(cr);
    cairo_rectangle(cr, x - 10, top, 20, TRACK_BOT - top + 8);
    cairo_pattern_t* lg = cairo_pattern_create_linear(x - 10, 0, x + 10, 0);
    cairo_pattern_add_color_stop_rgb(lg, 0, 0.34, 0.17, 0.06);
    cairo_pattern_add_color_stop_rgb(lg, 0.45, 0.62, 0.32, 0.10);
    cairo_pattern_add_color_stop_rgb(lg, 1, 0.30, 0.14, 0.05);
    cairo_set_source(cr, lg);
    cairo_fill(cr);
    cairo_pattern_destroy(lg);
    cairo_new_path(cr);
    cairo_move_to(cr, x - 10, top);
    cairo_line_to(cr, x + 10, top);
    set(cr, { 0.95, 0.82, 0.62 }, 0.8);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);
    cairo_restore(cr);

    rounded_rect(cr, x - 12, TRACK_TOP - 8, 24, TRACK_BOT - TRACK_TOP + 16, 12);
    set(cr, { 0.98, 0.98, 0.95 }, 0.45);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    for (int i = 0; i <= 10; ++i) {
        const double y = TRACK_BOT - (TRACK_BOT - TRACK_TOP) * i / 10.0;
        const bool major = (i == 0 || i == 5 || i == 10);
        set(cr, kInk, major ? 0.75 : 0.40);
        cairo_set_line_width(cr, major ? 1.2 : 0.8);
        cairo_new_path(cr);
        cairo_move_to(cr, x + side * -26, y);
        cairo_line_to(cr, x + side * -16, y);
        cairo_stroke(cr);
    }
    cairo_new_path(cr);
}

inline void slider_handle(cairo_t* cr, double cx, double cy)
{
    const double w = 34.0, h = 18.0, r = 5.0;

    cairo_new_path(cr);
    rounded_rect(cr, cx - w / 2 + 1.5, cy - h / 2 + 2.0, w, h, r);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.38);
    cairo_fill(cr);

    cairo_new_path(cr);
    rounded_rect(cr, cx - w / 2, cy - h / 2, w, h, r);
    cairo_pattern_t* g = cairo_pattern_create_linear(cx, cy - h / 2, cx, cy + h / 2);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.98, 0.96, 0.90);
    cairo_pattern_add_color_stop_rgb(g, 0.45, 0.82, 0.79, 0.70);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.48, 0.45, 0.38);
    cairo_set_source(cr, g);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(g);
    cairo_set_source_rgba(cr, 0.12, 0.10, 0.07, 0.85);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    cairo_new_path(cr);
    rounded_rect(cr, cx - w / 2 + 2.0, cy - h / 2 + 1.6, w - 4.0, h * 0.34, 3.0);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.45);
    cairo_fill(cr);

    set(cr, kInk, 0.55);
    cairo_set_line_width(cr, 0.9);
    for (int i = -2; i <= 2; ++i) {
        cairo_move_to(cr, cx - 8.0, cy + 2.0 + i * 2.4);
        cairo_line_to(cr, cx + 8.0, cy + 2.0 + i * 2.4);
        cairo_stroke(cr);
    }

    set(cr, kCopper, 0.95);
    cairo_set_line_width(cr, 1.4);
    cairo_new_path(cr);
    cairo_move_to(cr, cx - 9.0, cy - h / 2 + 1.5);
    cairo_line_to(cr, cx + 9.0, cy - h / 2 + 1.5);
    cairo_stroke(cr);
    cairo_new_path(cr);
}

// A horizontal slide switch (same signature as the old rotary toggle so
// the modgui film strips keep working).
inline void mini_toggle(cairo_t* cr, double cx, double cy, int pos, int npos)
{
    rounded_rect(cr, cx - 24, cy - 9, 48, 18, 9);
    cairo_pattern_t* sg = cairo_pattern_create_linear(0, cy - 9, 0, cy + 9);
    cairo_pattern_add_color_stop_rgb(sg, 0, 0.05, 0.05, 0.05);
    cairo_pattern_add_color_stop_rgb(sg, 1, 0.14, 0.14, 0.14);
    cairo_set_source(cr, sg);
    cairo_fill(cr);
    cairo_pattern_destroy(sg);
    cairo_new_path(cr);
    rounded_rect(cr, cx - 24, cy - 9, 48, 18, 9);
    set(cr, { 0.70, 0.70, 0.66 }, 0.55);
    cairo_set_line_width(cr, 0.8);
    cairo_stroke(cr);

    const double tx = (npos == 2) ? (pos ? cx + 9.0 : cx - 9.0)
                                  : (cx + (pos - 1) * 13.0);
    rounded_rect(cr, tx - 8, cy - 7, 16, 14, 3);
    cairo_pattern_t* tg = cairo_pattern_create_linear(tx, cy - 7, tx, cy + 7);
    cairo_pattern_add_color_stop_rgb(tg, 0, 0.98, 0.96, 0.90);
    cairo_pattern_add_color_stop_rgb(tg, 0.5, 0.84, 0.81, 0.72);
    cairo_pattern_add_color_stop_rgb(tg, 1, 0.55, 0.52, 0.44);
    cairo_set_source(cr, tg);
    cairo_fill(cr);
    cairo_pattern_destroy(tg);
    cairo_new_path(cr);
    rounded_rect(cr, tx - 8, cy - 7, 16, 14, 3);
    set(cr, { 0.12, 0.10, 0.07 }, 0.85);
    cairo_set_line_width(cr, 0.7);
    cairo_stroke(cr);
    set(cr, { 0.12, 0.10, 0.07 }, 0.5);
    cairo_set_line_width(cr, 0.8);
    for (int i = -1; i <= 1; ++i) {
        cairo_new_path(cr);
        cairo_move_to(cr, tx - 4, cy + 1 + i * 2.4);
        cairo_line_to(cr, tx + 4, cy + 1 + i * 2.4);
        cairo_stroke(cr);
    }
    for (int i = 0; i < npos; ++i) {
        const double x = (npos == 2) ? cx + (i ? 1 : -1) * 20.0
                                     : cx + (i - 1) * 20.0;
        cairo_new_path(cr);
        cairo_arc(cr, x, cy, 1.4, 0, 2 * M_PI);
        set(cr, kBrassLite, 0.8);
        cairo_fill(cr);
    }
    cairo_new_path(cr);
}

inline void footswitch(cairo_t* cr, double cx, double cy)
{
    radial_fill(cr, cx, cy, 10, 28, { 0, 0, 0 }, 0.4, { 0, 0, 0 }, 0.0);
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, 23, 0, 2 * M_PI);
    set(cr, { 0.72, 0.70, 0.64 });
    cairo_fill(cr);
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, 19, 0, 2 * M_PI);
    cairo_pattern_t* p = cairo_pattern_create_radial(cx - 5, cy - 6, 2, cx, cy, 19);
    cairo_pattern_add_color_stop_rgb(p, 0, 1.0, 1.0, 1.0);
    cairo_pattern_add_color_stop_rgb(p, 0.5, 0.80, 0.80, 0.79);
    cairo_pattern_add_color_stop_rgb(p, 1, 0.45, 0.45, 0.44);
    cairo_set_source(cr, p);
    cairo_fill(cr);
    cairo_pattern_destroy(p);
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, 19, 0, 2 * M_PI);
    set(cr, { 0, 0, 0 }, 0.5);
    cairo_set_line_width(cr, 0.9);
    cairo_stroke(cr);
    cairo_new_path(cr);
}

inline void led(cairo_t* cr, double cx, double cy, bool lit)
{
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, 6.5, 0, 2 * M_PI);
    set(cr, { 0.18, 0.16, 0.12 });
    cairo_fill(cr);
    if (lit) {
        cairo_pattern_t* glow = cairo_pattern_create_radial(cx, cy, 2, cx, cy, 18);
        cairo_pattern_add_color_stop_rgba(glow, 0, 1.0, 0.58, 0.18, 0.60);
        cairo_pattern_add_color_stop_rgba(glow, 1, 1.0, 0.58, 0.18, 0.0);
        cairo_arc(cr, cx, cy, 18, 0, 2 * M_PI);
        cairo_set_source(cr, glow);
        cairo_fill(cr);
    }
    cairo_pattern_t* g = cairo_pattern_create_radial(cx - 1.2, cy - 1.4, 0.5,
                                                     cx, cy, 5.0);
    if (lit) {
        cairo_pattern_add_color_stop_rgb(g, 0, 1.0, 0.98, 0.86);
        cairo_pattern_add_color_stop_rgb(g, 0.45, 1.0, 0.70, 0.24);
        cairo_pattern_add_color_stop_rgb(g, 1, 0.55, 0.20, 0.02);
    } else {
        cairo_pattern_add_color_stop_rgb(g, 0, 0.45, 0.35, 0.20);
        cairo_pattern_add_color_stop_rgb(g, 1, 0.16, 0.10, 0.04);
    }
    cairo_arc(cr, cx, cy, 5.0, 0, 2 * M_PI);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
    cairo_new_path(cr);
}

// ---- the pot ---------------------------------------------------------
inline void moka(cairo_t* cr)
{
    ellf(cr, 160, 448, 92, 12, { 0.06, 0.06, 0.06 }, 0.45);

    // boiler
    cairo_new_path(cr);
    cairo_move_to(cr, 84, 432);
    cairo_curve_to(cr, 78, 374, 88, 332, 112, 322);
    cairo_line_to(cr, 208, 322);
    cairo_curve_to(cr, 232, 332, 242, 374, 236, 432);
    cairo_curve_to(cr, 210, 442, 110, 442, 84, 432);
    cairo_close_path(cr);
    alu(cr, 80, 320, 160, 124);
    cairo_new_path(cr);
    cairo_move_to(cr, 84, 432);
    cairo_curve_to(cr, 78, 374, 88, 332, 112, 322);
    cairo_line_to(cr, 208, 322);
    cairo_curve_to(cr, 232, 332, 242, 374, 236, 432);
    cairo_curve_to(cr, 210, 442, 110, 442, 84, 432);
    cairo_close_path(cr);
    set(cr, { 0.20, 0.20, 0.19 }, 0.7);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);
    for (int i = 0; i < 3; ++i) {
        const double x = 110 + i * 22;
        cairo_new_path(cr);
        cairo_move_to(cr, x, 330);
        cairo_curve_to(cr, x - 4, 370, x - 6, 405, x - 2, 436);
        set(cr, { 1, 1, 1 }, 0.18);
        cairo_set_line_width(cr, 3.0);
        cairo_stroke(cr);
    }
    cairo_new_path(cr);
    cairo_move_to(cr, 128, 330);
    cairo_curve_to(cr, 120, 372, 122, 408, 128, 436);
    set(cr, { 1, 1, 1 }, 0.35);
    cairo_set_line_width(cr, 7.0);
    cairo_stroke(cr);

    // safety valve, well inside the boiler
    cairo_new_path(cr);
    cairo_arc(cr, 206, 366, 7, 0, 2 * M_PI);
    brass_fill(cr, 199, 359, 14, 14);
    cairo_new_path(cr);
    cairo_arc(cr, 206, 366, 3.2, 0, 2 * M_PI);
    set(cr, { 0.16, 0.12, 0.05 });
    cairo_fill(cr);

    // waist band
    cairo_new_path(cr);
    rounded_rect(cr, 100, 306, 120, 18, 7);
    brass_fill(cr, 100, 306, 120, 18);
    cairo_new_path(cr);
    rounded_rect(cr, 100, 306, 120, 18, 7);
    set(cr, { 0.22, 0.14, 0.04 }, 0.75);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    for (int i = 0; i < 6; ++i)
        rivet(cr, 112 + i * 19, 315, 1.8);

    // top chamber, flared wider at the top
    cairo_new_path(cr);
    cairo_move_to(cr, 112, 306);
    cairo_curve_to(cr, 100, 268, 92, 226, 96, 208);
    cairo_line_to(cr, 224, 208);
    cairo_curve_to(cr, 228, 226, 220, 268, 208, 306);
    cairo_close_path(cr);
    alu(cr, 92, 206, 136, 102);
    cairo_new_path(cr);
    cairo_move_to(cr, 112, 306);
    cairo_curve_to(cr, 100, 268, 92, 226, 96, 208);
    cairo_line_to(cr, 224, 208);
    cairo_curve_to(cr, 228, 226, 220, 268, 208, 306);
    cairo_close_path(cr);
    set(cr, { 0.20, 0.20, 0.19 }, 0.7);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);
    for (int i = 0; i < 2; ++i) {
        const double x = 116 + i * 88;
        cairo_new_path(cr);
        cairo_move_to(cr, x, 216);
        cairo_curve_to(cr, x - 4, 248, x - 5, 278, x - 3, 302);
        set(cr, { 1, 1, 1 }, 0.20);
        cairo_set_line_width(cr, 4.0);
        cairo_stroke(cr);
    }

    // lid: wide rim, shallow dome, small vent, no knob
    cairo_new_path(cr);
    rounded_rect(cr, 92, 192, 136, 14, 6);
    alu(cr, 92, 192, 136, 14);
    cairo_new_path(cr);
    rounded_rect(cr, 92, 192, 136, 14, 6);
    set(cr, { 0.20, 0.20, 0.19 }, 0.7);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, 96, 192);
    cairo_curve_to(cr, 102, 176, 218, 176, 224, 192);
    cairo_close_path(cr);
    alu(cr, 96, 176, 128, 18);
    cairo_new_path(cr);
    cairo_move_to(cr, 96, 192);
    cairo_curve_to(cr, 102, 176, 218, 176, 224, 192);
    cairo_close_path(cr);
    set(cr, { 0.20, 0.20, 0.19 }, 0.7);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_arc(cr, 160, 184, 3.0, 0, 2 * M_PI);
    set(cr, { 0.16, 0.16, 0.15 });
    cairo_fill(cr);

    // spout (left): a tapered horn off the chamber shoulder
    cairo_new_path(cr);
    cairo_move_to(cr, 101, 250);
    cairo_curve_to(cr, 91, 238, 83, 227, 80, 214);
    cairo_line_to(cr, 89, 209);
    cairo_curve_to(cr, 93, 221, 101, 232, 112, 239);
    cairo_close_path(cr);
    alu(cr, 80, 209, 32, 41);
    cairo_new_path(cr);
    cairo_move_to(cr, 101, 250);
    cairo_curve_to(cr, 91, 238, 83, 227, 80, 214);
    cairo_line_to(cr, 89, 209);
    cairo_curve_to(cr, 93, 221, 101, 232, 112, 239);
    cairo_close_path(cr);
    set(cr, { 0.20, 0.20, 0.19 }, 0.7);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    // the open mouth
    cairo_save(cr);
    cairo_translate(cr, 84.5, 211.5);
    cairo_rotate(cr, -0.85);
    ellipse(cr, 0, 0, 5.0, 2.2);
    set(cr, { 0.09, 0.09, 0.09 });
    cairo_fill(cr);
    cairo_restore(cr);
    cairo_new_path(cr);

    // black D-handle, merged into the chamber at both mounts
    for (int i = 0; i < 2; ++i) {
        cairo_new_path(cr);
        rounded_rect(cr, 202, i ? 288 : 220, 24, 18, 5);
        set(cr, { 0.16, 0.16, 0.15 });
        cairo_fill(cr);
        rivet(cr, 210, i ? 297 : 229, 2.2);
    }
    cairo_new_path(cr);
    cairo_move_to(cr, 214, 224);
    cairo_curve_to(cr, 248, 220, 264, 248, 256, 276);
    cairo_curve_to(cr, 251, 294, 234, 300, 216, 296);
    cairo_curve_to(cr, 232, 288, 241, 274, 241, 258);
    cairo_curve_to(cr, 241, 242, 228, 234, 212, 236);
    cairo_close_path(cr);
    cairo_pattern_t* hg = cairo_pattern_create_linear(212, 224, 260, 300);
    cairo_pattern_add_color_stop_rgb(hg, 0, 0.26, 0.25, 0.24);
    cairo_pattern_add_color_stop_rgb(hg, 0.5, 0.10, 0.10, 0.10);
    cairo_pattern_add_color_stop_rgb(hg, 1, 0.03, 0.03, 0.03);
    cairo_set_source(cr, hg);
    cairo_fill(cr);
    cairo_pattern_destroy(hg);
    cairo_new_path(cr);
    cairo_move_to(cr, 228, 238);
    cairo_curve_to(cr, 244, 240, 250, 254, 246, 268);
    set(cr, { 1, 1, 1 }, 0.22);
    cairo_set_line_width(cr, 2.5);
    cairo_stroke(cr);

    // steam off the spout
    for (int i = 0; i < 3; ++i) {
        cairo_new_path(cr);
        cairo_move_to(cr, 82 + i * 6, 204);
        cairo_curve_to(cr, 70 + i * 6, 180, 90 + i * 6, 164, 76 + i * 6, 138);
        set(cr, { 1, 1, 1 }, 0.15);
        cairo_set_line_width(cr, 4.5);
        cairo_stroke(cr);
    }
}

inline void scene(cairo_t* cr)
{
    // tiled kitchen
    cairo_new_path(cr);
    cairo_rectangle(cr, 0, 0, W, 430);
    vgrad(cr, 0, 430, { { 0, { 0.86, 0.80, 0.70 } },
                        { 0.6, { 0.78, 0.70, 0.58 } },
                        { 1, { 0.60, 0.52, 0.42 } } });
    for (int r = 0; r < 10; ++r)
        for (int c = 0; c < 9; ++c) {
            cairo_new_path(cr);
            cairo_rectangle(cr, 2 + c * 36 + (r % 2) * 18, 2 + r * 42, 34, 40);
            set(cr, { 0.55, 0.45, 0.34 }, 0.16);
            cairo_set_line_width(cr, 0.7);
            cairo_stroke(cr);
        }
    cairo_new_path(cr);
    cairo_rectangle(cr, 0, 0, W, 430);
    radial_fill(cr, 30, 20, 10, 300, { 1.0, 0.95, 0.80 }, 0.30,
                { 1.0, 0.95, 0.80 }, 0.0);

    // hob
    cairo_new_path(cr);
    cairo_rectangle(cr, 0, 430, W, 150);
    vgrad(cr, 430, 580, { { 0, { 0.28, 0.28, 0.28 } },
                          { 0.12, { 0.20, 0.20, 0.20 } },
                          { 1, { 0.09, 0.09, 0.09 } } });
    cairo_new_path(cr);
    rounded_rect(cr, 78, 436, 164, 14, 5);
    set(cr, { 0.10, 0.10, 0.10 });
    cairo_fill(cr);
    for (int i = 0; i < 5; ++i) {
        cairo_new_path(cr);
        cairo_move_to(cr, 90 + i * 35, 436);
        cairo_line_to(cr, 90 + i * 35, 450);
        set(cr, { 0.22, 0.22, 0.21 }, 0.8);
        cairo_set_line_width(cr, 2.0);
        cairo_stroke(cr);
    }
    for (int i = 0; i < 9; ++i) {
        const double x = 96 + i * 17;
        cairo_new_path(cr);
        cairo_move_to(cr, x - 5, 438);
        cairo_curve_to(cr, x - 3, 430, x, 424, x, 418);
        cairo_curve_to(cr, x, 424, x + 3, 430, x + 5, 438);
        cairo_close_path(cr);
        cairo_pattern_t* fg = cairo_pattern_create_linear(0, 418, 0, 440);
        cairo_pattern_add_color_stop_rgb(fg, 0, 0.55, 0.75, 1.0);
        cairo_pattern_add_color_stop_rgb(fg, 1, 0.15, 0.35, 0.95);
        cairo_set_source(cr, fg);
        cairo_fill(cr);
        cairo_pattern_destroy(fg);
    }

    moka(cr);

    // title
    text(cr, "OVERBREW", W / 2 + 1.0, 57.0, 34, { 0.02, 0.02, 0.02 }, kCenter,
         true, false, "DejaVu Serif");
    text(cr, "OVERBREW", W / 2, 56.0, 34, kInk, kCenter, true, false,
         "DejaVu Serif");
    set(cr, kCopper, 0.9);
    cairo_set_line_width(cr, 1.1);
    cairo_new_path(cr);
    cairo_move_to(cr, 66, 66);
    cairo_line_to(cr, W - 66, 66);
    cairo_stroke(cr);
    spaced(cr, "HYBRID FUZZ / DRIVE", W / 2, 80.0, 8.0, 2.0, kInkSoft);
}

inline const char* kSliderNames[2] = { "HARMONICS", "BALANCE" };

struct TogglePrint {
    const char* name;
    int         param;
    int         npos;
    const char* labels[3];
};

constexpr TogglePrint kToggles[2] = {
    { "MODEL", P_MODEL, 2, { "STOCK", "ALBINI", nullptr } },
    { "CLIP",  P_CLIP,  3, { "GE", "OFF", "SI" } },
};

// ---- layers ----------------------------------------------------------
enum Layer {
    kLayerBody    = 1 << 0,
    kLayerHandles = 1 << 1,
    kLayerToggles = 1 << 2,
    kLayerLeds    = 1 << 3,
    kLayerAll     = 0xff
};

inline double norm(const State& s, int p)
{
    if (p == P_HARMONICS || p == P_BALANCE)
        return s.value[p] / 10.0;
    return 0.0;
}

inline double handleY(double n)
{
    return TRACK_BOT - (TRACK_BOT - TRACK_TOP) * n;
}

inline void draw(cairo_t* cr, const State& s, unsigned layers = kLayerAll)
{
    if (layers & kLayerBody) {
        // the scene is the face: clip it to the enclosure
        cairo_new_path(cr);
        rounded_rect(cr, 0, 0, W, H, 12);
        set(cr, { 0.06, 0.05, 0.05 });
        cairo_fill(cr);
        cairo_save(cr);
        rounded_rect(cr, 1.2, 1.2, W - 2.4, H - 2.4, 11);
        cairo_clip(cr);
        scene(cr);
        cairo_restore(cr);
        cairo_new_path(cr);
        rounded_rect(cr, 1.2, 1.2, W - 2.4, H - 2.4, 11);
        set(cr, { 0.96, 0.93, 0.86 }, 0.30);
        cairo_set_line_width(cr, 0.9);
        cairo_stroke(cr);

        // the two sight glasses, ticks mirrored
        sight_tube(cr, SLIDER_X[0], 0.65, -1);
        sight_tube(cr, SLIDER_X[1], 0.90, 1);

        text(cr, kSliderNames[0], SLIDER_X[0], 138.0, 7.5, kInk, kCenter, true,
             false, "DejaVu Sans");
        text(cr, kSliderNames[1], SLIDER_X[1], 138.0, 7.5, kInk, kCenter, true,
             false, "DejaVu Sans");

        // switch legends (the switches themselves are film strips)
        for (int t = 0; t < 2; ++t) {
            const TogglePrint& tp = kToggles[t];
            text(cr, tp.name, TOG_X[t], 460.0, 7.0, kCream, kCenter, true,
                 false, "DejaVu Sans", 0, 1.6);
            for (int i = 0; i < tp.npos; ++i) {
                const double lx = TOG_X[t] + (tp.npos == 2 ? (i ? 15.0 : -15.0)
                                                           : (i - 1) * 15.0);
                text(cr, tp.labels[i], lx, 494.0, 6.0, { 0.88, 0.85, 0.76 },
                     kCenter, false, false, "DejaVu Sans", 30, 0.2);
            }
        }

        // lamp well
        cairo_new_path(cr);
        cairo_arc(cr, LED_X, LED_Y, 8.5, 0, 2 * M_PI);
        set(cr, { 0.10, 0.09, 0.07 }, 0.8);
        cairo_fill(cr);
        cairo_new_path(cr);
        cairo_arc(cr, LED_X, LED_Y, 8.5, 0, 2 * M_PI);
        set(cr, kBrassLite, 0.35);
        cairo_set_line_width(cr, 0.8);
        cairo_stroke(cr);

        footswitch(cr, FOOT_X, FOOT_Y);

        set(cr, kCream, 0.85);
        ob_brand::draw(cr, W / 2, H - 9.0, 10.5);
    }

    if (layers & kLayerHandles) {
        for (int i = 0; i < 2; ++i)
            slider_handle(cr, SLIDER_X[i],
                          handleY(norm(s, i == 0 ? P_HARMONICS : P_BALANCE)));
    }
    if (layers & kLayerToggles) {
        mini_toggle(cr, TOG_X[0], TOG_Y, (int)std::lround(s.value[P_MODEL]), 2);
        mini_toggle(cr, TOG_X[1], TOG_Y, (int)std::lround(s.value[P_CLIP]), 3);
    }
    if (layers & kLayerLeds) {
        led(cr, LED_X, LED_Y, s.value[P_BYPASS] < 0.5f);
    }
}

} // namespace ob_art
