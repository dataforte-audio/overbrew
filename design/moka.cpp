/*
 * Overbrew - the Moka study.
 *
 * A curvy stove-top moka pot on a gas hob, drawn with the same cairo
 * vocabulary the plugin ships with (paths, gradients, no bitmaps) at the
 * real design size (320 x 580). Our own pot: rounded body, brass bands and
 * two glass sight glasses on a small brewing rig, no octagonal facet, no
 * maker's mark. The two long sliders are the sight-glass floats.
 *
 *   build:  g++ -O2 -std=c++17 -o build/moka design/moka.cpp \
 *                $(pkg-config --cflags --libs cairo)
 *   render: build/moka design/concepts
 *
 * Copyright (C) 2026 Dataforte
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "../plugins/Overbrew/BrandPath.hpp"

#include <cairo.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace ob_moka {

constexpr double W = 320.0, H = 580.0;
constexpr double TUBE_X[2] = { 48.0, 272.0 };
constexpr double TRACK_TOP = 150.0, TRACK_BOT = 390.0;
constexpr double TOG_X[2] = { 108.0, 212.0 }, TOG_Y = 480.0;
constexpr double LED_X = 160.0, LED_Y = 508.0;
constexpr double FOOT_X = 160.0, FOOT_Y = 538.0;

struct RGB { double r, g, b; };
inline void set(cairo_t* cr, const RGB& c, double a = 1.0)
{ cairo_set_source_rgba(cr, c.r, c.g, c.b, a); }

inline void rrect(cairo_t* cr, double x, double y, double w, double h, double r)
{
    cairo_new_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}

inline void ell(cairo_t* cr, double x, double y, double rx, double ry)
{
    cairo_save(cr);
    cairo_translate(cr, x, y);
    cairo_scale(cr, rx, ry);
    cairo_arc(cr, 0, 0, 1, 0, 2 * M_PI);
    cairo_restore(cr);
}

inline void ellf(cairo_t* cr, double x, double y, double rx, double ry,
                 const RGB& c, double a = 1.0)
{ ell(cr, x, y, rx, ry); set(cr, c, a); cairo_fill(cr); }

enum Align { kLeft, kCenter, kRight };
inline void text(cairo_t* cr, const char* s, double x, double y, double size,
                 const RGB& c, Align al = kCenter, bool bold = true,
                 const char* fam = "DejaVu Sans Condensed")
{
    cairo_save(cr);
    cairo_select_font_face(cr, fam, CAIRO_FONT_SLANT_NORMAL,
                           bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
    cairo_text_extents_t e;
    cairo_text_extents(cr, s, &e);
    double x0 = x;
    if (al == kCenter) x0 = x - e.x_advance / 2;
    else if (al == kRight) x0 = x - e.x_advance;
    cairo_move_to(cr, x0, y);
    set(cr, c);
    cairo_show_text(cr, s);
    cairo_restore(cr);
    cairo_new_path(cr);
}

inline void spaced(cairo_t* cr, const char* s, double x, double y, double size,
                   double tr, const RGB& c)
{
    cairo_save(cr);
    cairo_select_font_face(cr, "DejaVu Sans", CAIRO_FONT_SLANT_NORMAL,
                           CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, size);
    cairo_text_extents_t e;
    cairo_text_extents(cr, s, &e);
    const double total = e.x_advance + tr * (std::strlen(s) - 1);
    double cx = x - total / 2;
    set(cr, c);
    for (const char* p = s; *p; ++p) {
        char b[2] = { *p, 0 };
        cairo_text_extents(cr, b, &e);
        cairo_move_to(cr, cx, y);
        cairo_show_text(cr, b);
        cx += e.x_advance + tr;
    }
    cairo_restore(cr);
    cairo_new_path(cr);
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

inline void radial(cairo_t* cr, double x, double y, double r0, double r1,
                   const RGB& a, double a0, const RGB& b, double a1)
{
    cairo_pattern_t* g = cairo_pattern_create_radial(x, y, r0, x, y, r1);
    cairo_pattern_add_color_stop_rgba(g, 0, a.r, a.g, a.b, a0);
    cairo_pattern_add_color_stop_rgba(g, 1, b.r, b.g, b.b, a1);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
}

// brushed aluminium on a curvy body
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
    cairo_pattern_add_color_stop_rgb(g, 0, 0.92, 0.77, 0.40);
    cairo_pattern_add_color_stop_rgb(g, 0.45, 0.62, 0.45, 0.18);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.94, 0.80, 0.46);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
}

inline void rivet(cairo_t* cr, double x, double y, double r)
{
    cairo_pattern_t* g = cairo_pattern_create_radial(x - r * 0.35, y - r * 0.35,
                                                     r * 0.1, x, y, r);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.80, 0.80, 0.76);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.28, 0.28, 0.26);
    cairo_new_path(cr);
    cairo_arc(cr, x, y, r, 0, 2 * M_PI);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
    cairo_new_path(cr);
}

// ---- controls --------------------------------------------------------
inline double slider_y(double norm)
{
    return TRACK_BOT - (TRACK_BOT - TRACK_TOP) * norm;
}

inline void sight_tube(cairo_t* cr, double x, double level, int side)
{
    // glass
    rrect(cr, x - 12, TRACK_TOP - 8, 24, TRACK_BOT - TRACK_TOP + 16, 12);
    cairo_pattern_t* g = cairo_pattern_create_linear(x - 12, 0, x + 12, 0);
    cairo_pattern_add_color_stop_rgba(g, 0, 0.70, 0.80, 0.78, 0.55);
    cairo_pattern_add_color_stop_rgba(g, 0.35, 0.98, 0.99, 0.96, 0.55);
    cairo_pattern_add_color_stop_rgba(g, 0.7, 0.70, 0.80, 0.78, 0.35);
    cairo_pattern_add_color_stop_rgba(g, 1, 0.62, 0.72, 0.70, 0.60);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
    // coffee column
    const double top = slider_y(level);
    cairo_save(cr);
    rrect(cr, x - 10, TRACK_TOP - 6, 20, TRACK_BOT - TRACK_TOP + 12, 10);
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
    // glass outline + brass caps
    rrect(cr, x - 12, TRACK_TOP - 8, 24, TRACK_BOT - TRACK_TOP + 16, 12);
    set(cr, { 0.98, 0.98, 0.95 }, 0.45);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    // ticks
    for (int i = 0; i <= 10; ++i) {
        const double y = TRACK_BOT - (TRACK_BOT - TRACK_TOP) * i / 10.0;
        const bool major = (i == 0 || i == 5 || i == 10);
        set(cr, { 0.16, 0.11, 0.07 }, major ? 0.75 : 0.40);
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
    const double w = 34.0, h = 18.0;
    rrect(cr, cx - w / 2 + 1.5, cy - h / 2 + 2.0, w, h, 5);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.38);
    cairo_fill(cr);
    rrect(cr, cx - w / 2, cy - h / 2, w, h, 5);
    cairo_pattern_t* g = cairo_pattern_create_linear(cx, cy - h / 2, cx, cy + h / 2);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.98, 0.96, 0.90);
    cairo_pattern_add_color_stop_rgb(g, 0.45, 0.82, 0.79, 0.70);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.48, 0.45, 0.38);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
    cairo_new_path(cr);
    rrect(cr, cx - w / 2, cy - h / 2, w, h, 5);
    set(cr, { 0.12, 0.10, 0.07 }, 0.85);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    cairo_new_path(cr);
    set(cr, { 0.12, 0.10, 0.07 }, 0.5);
    cairo_set_line_width(cr, 0.9);
    for (int i = -2; i <= 2; ++i) {
        cairo_new_path(cr);
        cairo_move_to(cr, cx - 8, cy + 2 + i * 2.4);
        cairo_line_to(cr, cx + 8, cy + 2 + i * 2.4);
        cairo_stroke(cr);
    }
    set(cr, { 0.70, 0.34, 0.12 }, 0.95);
    cairo_set_line_width(cr, 1.4);
    cairo_new_path(cr);
    cairo_move_to(cr, cx - 9, cy - h / 2 + 1.5);
    cairo_line_to(cr, cx + 9, cy - h / 2 + 1.5);
    cairo_stroke(cr);
    cairo_new_path(cr);
}

inline void slide_switch_moka(cairo_t* cr, double cx, double cy, int n, int pos)
{
    // recessed slot
    rrect(cr, cx - 25, cy - 9, 50, 18, 9);
    cairo_pattern_t* sg = cairo_pattern_create_linear(0, cy - 9, 0, cy + 9);
    cairo_pattern_add_color_stop_rgb(sg, 0, 0.05, 0.05, 0.05);
    cairo_pattern_add_color_stop_rgb(sg, 1, 0.14, 0.14, 0.14);
    cairo_set_source(cr, sg);
    cairo_fill(cr);
    cairo_pattern_destroy(sg);
    cairo_new_path(cr);
    rrect(cr, cx - 25, cy - 9, 50, 18, 9);
    set(cr, { 0.70, 0.70, 0.66 }, 0.55);
    cairo_set_line_width(cr, 0.8);
    cairo_stroke(cr);

    // cream thumb
    const double tx = (n == 2) ? (pos ? cx + 9.0 : cx - 9.0)
                               : (cx + (pos - 1) * 13.0);
    rrect(cr, tx - 8, cy - 7, 16, 14, 3);
    cairo_pattern_t* tg = cairo_pattern_create_linear(tx, cy - 7, tx, cy + 7);
    cairo_pattern_add_color_stop_rgb(tg, 0, 0.98, 0.96, 0.90);
    cairo_pattern_add_color_stop_rgb(tg, 0.5, 0.84, 0.81, 0.72);
    cairo_pattern_add_color_stop_rgb(tg, 1, 0.55, 0.52, 0.44);
    cairo_set_source(cr, tg);
    cairo_fill(cr);
    cairo_pattern_destroy(tg);
    cairo_new_path(cr);
    rrect(cr, tx - 8, cy - 7, 16, 14, 3);
    set(cr, { 0.12, 0.10, 0.07 }, 0.85);
    cairo_set_line_width(cr, 0.7);
    cairo_stroke(cr);
    cairo_new_path(cr);
    set(cr, { 0.12, 0.10, 0.07 }, 0.5);
    cairo_set_line_width(cr, 0.8);
    for (int i = -1; i <= 1; ++i) {
        cairo_new_path(cr);
        cairo_move_to(cr, tx - 4, cy + 1 + i * 2.4);
        cairo_line_to(cr, tx + 4, cy + 1 + i * 2.4);
        cairo_stroke(cr);
    }
    // position notches on the bezel
    for (int i = 0; i < n; ++i) {
        const double x = (n == 2) ? cx + (i ? 1 : -1) * 20.0
                                  : cx + (i - 1) * 20.0;
        cairo_new_path(cr);
        cairo_arc(cr, x, cy, 1.4, 0, 2 * M_PI);
        set(cr, { 0.85, 0.72, 0.42 }, 0.8);
        cairo_fill(cr);
    }
    cairo_new_path(cr);
}

inline void footswitch(cairo_t* cr, double cx, double cy)
{
    radial(cr, cx, cy, 10, 28, { 0, 0, 0 }, 0.4, { 0, 0, 0 }, 0.0);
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

inline void lamp(cairo_t* cr, double cx, double cy)
{
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, 6.5, 0, 2 * M_PI);
    set(cr, { 0.18, 0.16, 0.12 });
    cairo_fill(cr);
    radial(cr, cx, cy, 2, 20, { 1.0, 0.58, 0.18 }, 0.55, { 1.0, 0.58, 0.18 }, 0.0);
    cairo_pattern_t* g = cairo_pattern_create_radial(cx - 1.2, cy - 1.4, 0.5,
                                                     cx, cy, 5.0);
    cairo_pattern_add_color_stop_rgb(g, 0, 1.0, 0.98, 0.86);
    cairo_pattern_add_color_stop_rgb(g, 0.45, 1.0, 0.70, 0.24);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.55, 0.20, 0.02);
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, 5.0, 0, 2 * M_PI);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
    cairo_new_path(cr);
}

// ---- the pot ---------------------------------------------------------
inline void moka(cairo_t* cr)
{
    // shadow on the hob
    ellf(cr, 160, 448, 92, 12, { 0.06, 0.06, 0.06 }, 0.45);

    // boiler: a rounded bulb, soft facets (not the octagon)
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
    // soft facet highlights
    for (int i = 0; i < 3; ++i) {
        const double x = 110 + i * 22;
        cairo_new_path(cr);
        cairo_move_to(cr, x, 330);
        cairo_curve_to(cr, x - 4, 370, x - 6, 405, x - 2, 436);
        set(cr, { 1, 1, 1 }, 0.18);
        cairo_set_line_width(cr, 3.0);
        cairo_stroke(cr);
    }
    // a soft reflection band
    cairo_new_path(cr);
    cairo_move_to(cr, 128, 330);
    cairo_curve_to(cr, 120, 372, 122, 408, 128, 436);
    set(cr, { 1, 1, 1 }, 0.35);
    cairo_set_line_width(cr, 7.0);
    cairo_stroke(cr);

    // safety valve
    cairo_new_path(cr);
    cairo_arc(cr, 206, 366, 7, 0, 2 * M_PI);
    brass_fill(cr, 199, 359, 14, 14);
    cairo_new_path(cr);
    cairo_arc(cr, 206, 366, 3.2, 0, 2 * M_PI);
    set(cr, { 0.16, 0.12, 0.05 });
    cairo_fill(cr);

    // waist band
    cairo_new_path(cr);
    rrect(cr, 100, 306, 120, 18, 7);
    brass_fill(cr, 100, 306, 120, 18);
    cairo_new_path(cr);
    rrect(cr, 100, 306, 120, 18, 7);
    set(cr, { 0.22, 0.14, 0.04 }, 0.75);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    for (int i = 0; i < 6; ++i)
        rivet(cr, 112 + i * 19, 315, 1.8);

    // top chamber: flared, wider at the top than at the waist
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

    // lid: a wide rim and a shallow dome, no knob on top
    cairo_new_path(cr);
    rrect(cr, 92, 192, 136, 14, 6);
    alu(cr, 92, 192, 136, 14);
    cairo_new_path(cr);
    rrect(cr, 92, 192, 136, 14, 6);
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
    // a small steam vent
    cairo_new_path(cr);
    cairo_arc(cr, 160, 184, 3.0, 0, 2 * M_PI);
    set(cr, { 0.16, 0.16, 0.15 });
    cairo_fill(cr);

    // spout (left): small
    cairo_new_path(cr);
    cairo_move_to(cr, 106, 220);
    cairo_curve_to(cr, 98, 217, 92, 210, 89, 203);
    cairo_line_to(cr, 98, 199);
    cairo_curve_to(cr, 101, 206, 106, 211, 114, 213);
    cairo_close_path(cr);
    alu(cr, 89, 199, 25, 21);
    cairo_new_path(cr);
    cairo_move_to(cr, 106, 220);
    cairo_curve_to(cr, 98, 217, 92, 210, 89, 203);
    cairo_line_to(cr, 98, 199);
    cairo_curve_to(cr, 101, 206, 106, 211, 114, 213);
    cairo_close_path(cr);
    set(cr, { 0.20, 0.20, 0.19 }, 0.7);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, 90, 204);
    cairo_line_to(cr, 98, 199);
    set(cr, { 0.10, 0.10, 0.10 }, 0.8);
    cairo_set_line_width(cr, 1.5);
    cairo_stroke(cr);

    // black D-handle (right), merged into the chamber at both mounts
    for (int i = 0; i < 2; ++i) {
        cairo_new_path(cr);
        rrect(cr, 202, i ? 288 : 220, 24, 18, 5);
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
    

    // steam
    for (int i = 0; i < 3; ++i) {
        cairo_new_path(cr);
        cairo_move_to(cr, 100 + i * 8, 186);
        cairo_curve_to(cr, 88 + i * 8, 162, 108 + i * 8, 148, 96 + i * 8, 124);
        set(cr, { 1, 1, 1 }, 0.16);
        cairo_set_line_width(cr, 5.0);
        cairo_stroke(cr);
    }
}

inline void scene(cairo_t* cr)
{
    // warm tiled kitchen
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
    // window light at the top left
    cairo_new_path(cr);
    cairo_rectangle(cr, 0, 0, W, 430);
    radial(cr, 30, 20, 10, 300, { 1.0, 0.95, 0.80 }, 0.30, { 1.0, 0.95, 0.80 }, 0.0);

    // hob surface
    cairo_new_path(cr);
    cairo_rectangle(cr, 0, 430, W, 150);
    vgrad(cr, 430, 580, { { 0, { 0.28, 0.28, 0.28 } },
                          { 0.12, { 0.20, 0.20, 0.20 } },
                          { 1, { 0.09, 0.09, 0.09 } } });
    // cast-iron grate
    cairo_new_path(cr);
    rrect(cr, 78, 436, 164, 14, 5);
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
    // gas flames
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
    set(cr, { 0.02, 0.02, 0.02 }, 0.45);
    text(cr, "OVERBREW", W / 2 + 1.0, 57.0, 34, { 0.02, 0.02, 0.02 }, kCenter,
         true, "DejaVu Serif");
    text(cr, "OVERBREW", W / 2, 56.0, 34, { 0.20, 0.10, 0.05 }, kCenter, true,
         "DejaVu Serif");
    set(cr, { 0.62, 0.28, 0.10 }, 0.9);
    cairo_set_line_width(cr, 1.1);
    cairo_new_path(cr);
    cairo_move_to(cr, 66, 66);
    cairo_line_to(cr, W - 66, 66);
    cairo_stroke(cr);
    spaced(cr, "HYBRID FUZZ / DRIVE", W / 2, 80.0, 8.0, 2.0, { 0.30, 0.16, 0.08 });

    // labels
    text(cr, "HARMONICS", TUBE_X[0], 138.0, 7.5, { 0.20, 0.12, 0.06 });
    text(cr, "BALANCE", TUBE_X[1], 138.0, 7.5, { 0.20, 0.12, 0.06 });
    text(cr, "MODEL", TOG_X[0], 452.0, 7.0, { 0.85, 0.82, 0.74 });
    text(cr, "CLIP", TOG_X[1], 452.0, 7.0, { 0.85, 0.82, 0.74 });

    // controls
    sight_tube(cr, TUBE_X[0], 0.35, -1);
    sight_tube(cr, TUBE_X[1], 0.75, 1);
    slider_handle(cr, TUBE_X[0], slider_y(0.35));
    slider_handle(cr, TUBE_X[1], slider_y(0.75));
    slide_switch_moka(cr, TOG_X[0], TOG_Y, 2, 1);
    slide_switch_moka(cr, TOG_X[1], TOG_Y, 3, 0);
    // switch position labels, tight under the slot ends
    text(cr, "STOCK", TOG_X[0] - 15, 501.0, 6.0, { 0.88, 0.85, 0.76 }, kRight);
    text(cr, "ALBINI", TOG_X[0] + 15, 501.0, 6.0, { 0.88, 0.85, 0.76 }, kLeft);
    text(cr, "GE", TOG_X[1] - 15, 501.0, 6.0, { 0.88, 0.85, 0.76 }, kRight);
    text(cr, "OFF", TOG_X[1], 501.0, 6.0, { 0.88, 0.85, 0.76 }, kCenter);
    text(cr, "SI", TOG_X[1] + 15, 501.0, 6.0, { 0.88, 0.85, 0.76 }, kLeft);
    lamp(cr, LED_X, LED_Y);
    footswitch(cr, FOOT_X, FOOT_Y);

    set(cr, { 0.85, 0.82, 0.74 }, 0.7);
    ob_brand::draw(cr, W / 2, H - 6.0, 9.0);
    cairo_new_path(cr);
}

} // namespace ob_moka

int main(int argc, char** argv)
{
    using namespace ob_moka;
    const std::string dir = argc > 1 ? argv[1] : "design/concepts";
    cairo_surface_t* s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
                                                   (int)(W * 1.8), (int)(H * 1.8));
    cairo_t* cr = cairo_create(s);
    cairo_set_source_rgb(cr, 0.08, 0.08, 0.09);
    cairo_paint(cr);
    cairo_save(cr);
    cairo_scale(cr, 1.8, 1.8);
    rrect(cr, 0, 0, W, H, 12);
    cairo_clip(cr);
    scene(cr);
    cairo_restore(cr);
    cairo_new_path(cr);
    cairo_save(cr);
    cairo_scale(cr, 1.8, 1.8);
    rrect(cr, 1.8, 1.8, W - 3.6, H - 3.6, 10);
    set(cr, { 0.96, 0.93, 0.86 }, 0.30);
    cairo_set_line_width(cr, 0.9);
    cairo_stroke(cr);
    cairo_restore(cr);
    const std::string path = dir + "/moka.png";
    if (cairo_surface_write_to_png(s, path.c_str()) != CAIRO_STATUS_SUCCESS) {
        std::fprintf(stderr, "cannot write %s\n", path.c_str());
        return 1;
    }
    std::printf("wrote %s (%dx%d)\n", path.c_str(),
                cairo_image_surface_get_width(s), cairo_image_surface_get_height(s));
    cairo_destroy(cr);
    cairo_surface_destroy(s);
    return 0;
}
