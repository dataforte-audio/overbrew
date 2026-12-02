/*
 * Overbrew - pedal artwork, drawn with cairo.
 *
 * Shared by the scalable plugin UI (UIOverbrew.cpp) and by the modgui
 * renderer (tools/render_modgui.cpp). Everything is drawn in a fixed
 * design space of W x H units; callers scale the cairo context.
 *
 * The original Interfax HP-1 is a very large, plain beige box with two
 * sliders (HARMONICS and BALANCE). This face recalls that slider layout
 * in a pedalboard-friendly portrait box: a warm hammertone beige body,
 * two long faders, the two extra switches (MODEL, CLIP) and one
 * footswitch. The paint, lettering and the extra switches are ours.
 *
 * Copyright (C) 2026 Dataforte
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <cairo.h>
#include <cmath>
#include <cstdio>

#include "BrandPath.hpp"

namespace ob_art {

constexpr double W = 320.0;
constexpr double H = 580.0;

// ---- palette ---------------------------------------------------------
struct RGB { double r, g, b; };
constexpr RGB kBodyTop    { 0.850, 0.790, 0.655 };
constexpr RGB kBodyBottom { 0.640, 0.575, 0.435 };
constexpr RGB kSeam       { 0.330, 0.290, 0.215 };
constexpr RGB kInk        { 0.115, 0.100, 0.078 };
constexpr RGB kInkSoft    { 0.300, 0.260, 0.195 };
constexpr RGB kCream      { 0.965, 0.945, 0.890 };
constexpr RGB kCopper     { 0.705, 0.345, 0.120 };
constexpr RGB kChrome     { 0.830, 0.830, 0.810 };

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

constexpr double TRACK_TOP = 120.0;
constexpr double TRACK_BOT = 360.0;
constexpr double SLIDER_X[2] = { 100.0, 220.0 };
constexpr double SLIDER_BOX_W = 45.0;
constexpr double SLIDER_BOX_H = 260.0;
constexpr double SLIDER_Y = (TRACK_TOP + TRACK_BOT) / 2.0;   // 240

constexpr double TOG_Y = 442.5;
constexpr double TOG_X[2] = { 92.5, 227.5 };
constexpr double TOG_BOX = 50.0;

constexpr double LED_Y  = 490.0;
constexpr double LED_X  = 160.0;
constexpr double FOOT_Y = 525.0;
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

enum Align { kLeft, kCenter, kRight };

inline void text(cairo_t* cr, const char* s, double x, double y, double size,
                 const RGB& c, Align align = kCenter, bool bold = true,
                 bool italic = false, const char* family = "DejaVu Sans",
                 double maxw = 0.0, double spacing = 0.0)
{
    cairo_save(cr);
    cairo_select_font_face(cr, family,
                           italic ? CAIRO_FONT_SLANT_OBLIQUE : CAIRO_FONT_SLANT_NORMAL,
                           bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
    cairo_text_extents_t e;
    cairo_text_extents(cr, s, &e);
    const double sx = (maxw > 0.0 && e.x_advance > maxw) ? maxw / e.x_advance : 1.0;
    const double w = e.x_advance * sx;
    double x0 = x;
    if (align == kCenter) x0 = x - w / 2;
    else if (align == kRight) x0 = x - w;
    cairo_translate(cr, x0, y);
    cairo_scale(cr, sx, 1.0);
    cairo_move_to(cr, 0, 0);
    set(cr, c);
    if (spacing > 0.0) {
        const double adv = spacing / sx;
        for (const char* p = s; *p; ++p) {
            char b[2] = { *p, 0 };
            cairo_show_text(cr, b);
            cairo_rel_move_to(cr, adv, 0);
        }
    } else {
        cairo_show_text(cr, s);
    }
    cairo_restore(cr);
    cairo_new_path(cr);
}

inline cairo_pattern_t* body_gradient()
{
    cairo_pattern_t* g = cairo_pattern_create_linear(0, 0, 0, H);
    cairo_pattern_add_color_stop_rgb(g, 0, kBodyTop.r, kBodyTop.g, kBodyTop.b);
    cairo_pattern_add_color_stop_rgb(g, 0.55, 0.760, 0.695, 0.560);
    cairo_pattern_add_color_stop_rgb(g, 1, kBodyBottom.r, kBodyBottom.g, kBodyBottom.b);
    return g;
}

// deterministic hammertone speckle, clipped to the case
inline void speckle(cairo_t* cr, double alpha)
{
    cairo_save(cr);
    rounded_rect(cr, 1, 1, W - 2, H - 2, 15);
    cairo_clip(cr);
    unsigned s = 0x0beef00du;
    for (int i = 0; i < 700; ++i) {
        s = s * 1664525u + 1013904223u;
        const double x = ((s >> 8) & 0xffff) / 65535.0 * W;
        s = s * 1664525u + 1013904223u;
        const double y = ((s >> 8) & 0xffff) / 65535.0 * H;
        s = s * 1664525u + 1013904223u;
        const double r = 0.35 + ((s >> 8) & 0xff) / 255.0 * 1.1;
        const bool light = (s & 0x00010000u) != 0;
        cairo_arc(cr, x, y, r, 0, 2 * M_PI);
        if (light)
            cairo_set_source_rgba(cr, 1, 1, 1, alpha);
        else
            cairo_set_source_rgba(cr, 0.15, 0.12, 0.08, alpha * 0.9);
        cairo_fill(cr);
    }
    cairo_restore(cr);
}

// ---- parts -----------------------------------------------------------

// Fader track: a recessed slot with a chrome lip and eleven ticks.
inline void slider_track(cairo_t* cr, double cx, double top, double bottom)
{
    const double w = 11.0;
    cairo_new_path(cr);
    rounded_rect(cr, cx - w / 2, top - 3, w, bottom - top + 6, w / 2);
    cairo_pattern_t* g = cairo_pattern_create_linear(cx - w / 2, 0, cx + w / 2, 0);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.16, 0.14, 0.11);
    cairo_pattern_add_color_stop_rgb(g, 0.45, 0.30, 0.27, 0.21);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.12, 0.10, 0.08);
    cairo_set_source(cr, g);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(g);
    cairo_set_source_rgba(cr, 0.98, 0.95, 0.88, 0.30);
    cairo_set_line_width(cr, 0.7);
    cairo_stroke(cr);

    // ticks
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    for (int i = 0; i <= 10; ++i) {
        const double y = bottom - (bottom - top) * i / 10.0;
        const bool major = (i == 0 || i == 5 || i == 10);
        set(cr, kInkSoft, major ? 0.95 : 0.55);
        cairo_set_line_width(cr, major ? 1.4 : 0.9);
        cairo_move_to(cr, cx - 16.0, y);
        cairo_line_to(cr, cx - 10.5, y);
        cairo_stroke(cr);
    }
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
}

// Fader cap. Called with the origin at the handle centre.
inline void slider_handle(cairo_t* cr, double cx, double cy)
{
    const double w = 34.0, h = 18.0, r = 5.0;

    // drop shadow
    cairo_new_path(cr);
    rounded_rect(cr, cx - w / 2 + 1.5, cy - h / 2 + 2.0, w, h, r);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.38);
    cairo_fill(cr);

    // cap body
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

    // top highlight
    cairo_new_path(cr);
    rounded_rect(cr, cx - w / 2 + 2.0, cy - h / 2 + 1.6, w - 4.0, h * 0.34, 3.0);
    cairo_set_source_rgba(cr, 1, 1, 1, 0.45);
    cairo_fill(cr);

    // grip ridges
    set(cr, kInk, 0.55);
    cairo_set_line_width(cr, 0.9);
    for (int i = -2; i <= 2; ++i) {
        cairo_move_to(cr, cx - 8.0, cy + 2.0 + i * 2.4);
        cairo_line_to(cr, cx + 8.0, cy + 2.0 + i * 2.4);
        cairo_stroke(cr);
    }

    // copper index line
    set(cr, kCopper, 0.95);
    cairo_set_line_width(cr, 1.6);
    cairo_move_to(cr, cx - w / 2 + 3.0, cy);
    cairo_line_to(cr, cx + w / 2 - 3.0, cy);
    cairo_stroke(cr);
}

// Miniature toggle seen from above: chrome bushing, black bat leaning to
// the selected position.
inline void mini_toggle(cairo_t* cr, double cx, double cy, int pos, int npos)
{
    const double rn = 10.0;
    cairo_new_path(cr);
    for (int i = 0; i < 6; ++i) {
        const double t = M_PI / 6 + i * M_PI / 3;
        if (i == 0) cairo_move_to(cr, cx + rn * cos(t), cy + rn * sin(t));
        else        cairo_line_to(cr, cx + rn * cos(t), cy + rn * sin(t));
    }
    cairo_close_path(cr);
    cairo_pattern_t* g = cairo_pattern_create_linear(cx - rn, cy - rn, cx + rn, cy + rn);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.95, 0.95, 0.93);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.38, 0.38, 0.37);
    cairo_set_source(cr, g);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(g);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.65);
    cairo_set_line_width(cr, 0.7);
    cairo_stroke(cr);

    cairo_pattern_t* h = cairo_pattern_create_radial(cx - 1, cy - 1.5, 0.5, cx, cy, 6.0);
    cairo_pattern_add_color_stop_rgb(h, 0, 0.30, 0.31, 0.32);
    cairo_pattern_add_color_stop_rgb(h, 1, 0.05, 0.05, 0.055);
    cairo_arc(cr, cx, cy, 5.8, 0, 2 * M_PI);
    cairo_set_source(cr, h);
    cairo_fill(cr);
    cairo_pattern_destroy(h);

    const double frac = npos > 1 ? (double)pos / (double)(npos - 1) : 0.5;
    const double ang = (frac - 0.5) * 46.0 * M_PI / 180.0;
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_rotate(cr, ang);

    cairo_new_path(cr);
    rounded_rect(cr, -2.2 + 1.2, 1.0 + 1.2, 4.4, 15.5, 2.0);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.45);
    cairo_fill(cr);

    cairo_new_path(cr);
    rounded_rect(cr, -2.2, 1.0, 4.4, 15.5, 2.0);
    cairo_pattern_t* l = cairo_pattern_create_linear(-2.2, 0, 2.2, 0);
    cairo_pattern_add_color_stop_rgb(l, 0, 0.30, 0.31, 0.32);
    cairo_pattern_add_color_stop_rgb(l, 0.42, 0.86, 0.87, 0.88);
    cairo_pattern_add_color_stop_rgb(l, 1, 0.28, 0.29, 0.30);
    cairo_set_source(cr, l);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(l);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.55);
    cairo_set_line_width(cr, 0.5);
    cairo_stroke(cr);

    cairo_new_path(cr);
    cairo_arc(cr, 0, 16.5, 2.3, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, 0.06, 0.06, 0.065);
    cairo_fill(cr);
    cairo_restore(cr);
}

inline void footswitch(cairo_t* cr, double cx, double cy)
{
    const double rn = 21.0;
    cairo_new_path(cr);
    for (int i = 0; i < 6; ++i) {
        const double t = M_PI / 6 + i * M_PI / 3;
        if (i == 0) cairo_move_to(cr, cx + rn * cos(t), cy + rn * sin(t));
        else        cairo_line_to(cr, cx + rn * cos(t), cy + rn * sin(t));
    }
    cairo_close_path(cr);
    cairo_pattern_t* g = cairo_pattern_create_linear(cx - rn, cy - rn, cx + rn, cy + rn);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.94, 0.94, 0.92);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.40, 0.40, 0.39);
    cairo_set_source(cr, g);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(g);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.6);
    cairo_set_line_width(cr, 0.8);
    cairo_stroke(cr);

    cairo_arc(cr, cx, cy, 15.0, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, 0.56, 0.56, 0.55);
    cairo_fill(cr);
    cairo_pattern_t* p = cairo_pattern_create_radial(cx - 3, cy - 4, 1, cx, cy, 11);
    cairo_pattern_add_color_stop_rgb(p, 0, 1.0, 1.0, 1.0);
    cairo_pattern_add_color_stop_rgb(p, 0.5, 0.80, 0.80, 0.79);
    cairo_pattern_add_color_stop_rgb(p, 1, 0.45, 0.45, 0.44);
    cairo_arc(cr, cx, cy, 10.5, 0, 2 * M_PI);
    cairo_set_source(cr, p);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(p);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.5);
    cairo_stroke(cr);
}

inline void led(cairo_t* cr, double cx, double cy, bool lit)
{
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, 5.5, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, 0.22, 0.22, 0.22);
    cairo_fill(cr);
    if (lit) {
        cairo_pattern_t* glow = cairo_pattern_create_radial(cx, cy, 2, cx, cy, 15);
        cairo_pattern_add_color_stop_rgba(glow, 0, 1.0, 0.20, 0.08, 0.62);
        cairo_pattern_add_color_stop_rgba(glow, 1, 1.0, 0.20, 0.08, 0.0);
        cairo_arc(cr, cx, cy, 15, 0, 2 * M_PI);
        cairo_set_source(cr, glow);
        cairo_fill(cr);
    }
    cairo_pattern_t* g = cairo_pattern_create_radial(cx - 1.2, cy - 1.4, 0.5, cx, cy, 4.4);
    if (lit) {
        cairo_pattern_add_color_stop_rgb(g, 0, 1.0, 0.88, 0.80);
        cairo_pattern_add_color_stop_rgb(g, 0.4, 1.0, 0.22, 0.09);
        cairo_pattern_add_color_stop_rgb(g, 1, 0.62, 0.03, 0.02);
    } else {
        cairo_pattern_add_color_stop_rgb(g, 0, 0.50, 0.24, 0.21);
        cairo_pattern_add_color_stop_rgb(g, 1, 0.20, 0.03, 0.02);
    }
    cairo_arc(cr, cx, cy, 4.4, 0, 2 * M_PI);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
}

inline void screw(cairo_t* cr, double x, double y)
{
    cairo_pattern_t* g = cairo_pattern_create_radial(x - 1, y - 1, 0.5, x, y, 4.2);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.82, 0.82, 0.80);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.32, 0.32, 0.31);
    cairo_new_path(cr);
    cairo_arc(cr, x, y, 4.0, 0, 2 * M_PI);
    cairo_set_source(cr, g);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(g);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.6);
    cairo_set_line_width(cr, 0.6);
    cairo_stroke(cr);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 0.10, 0.10, 0.10, 0.85);
    cairo_move_to(cr, x - 2.4, y - 0.8);
    cairo_line_to(cr, x + 2.4, y + 0.8);
    cairo_stroke(cr);
}

// ---- printing --------------------------------------------------------

inline void logo(cairo_t* cr)
{
    // name in the dark ink, a copper rule, the function line
    text(cr, "OVERBREW", W / 2, 47, 31, kInk, kCenter, true, false,
         "DejaVu Serif", W - 60);
    set(cr, kCopper, 0.85);
    cairo_set_line_width(cr, 1.2);
    cairo_move_to(cr, 58, 57);
    cairo_line_to(cr, W - 58, 57);
    cairo_stroke(cr);
    text(cr, "HYBRID FUZZ / DRIVE", W / 2, 72, 8.5, kInkSoft, kCenter, false,
         false, "DejaVu Sans", W - 100, 2.2);
}

constexpr const char* kSliderNames[2] = { "HARMONICS", "BALANCE" };
constexpr const char* kSliderFns[2]   = { "INPUT GAIN", "OUTPUT" };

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
        // hammertone case
        cairo_new_path(cr);
        cairo_pattern_t* g = body_gradient();
        rounded_rect(cr, 1, 1, W - 2, H - 2, 15);
        cairo_set_source(cr, g);
        cairo_fill_preserve(cr);
        cairo_pattern_destroy(g);
        cairo_set_source_rgba(cr, 0, 0, 0, 0.72);
        cairo_set_line_width(cr, 1.6);
        cairo_stroke(cr);

        speckle(cr, 0.055);

        // top highlight and folded lip
        cairo_pattern_t* hl = cairo_pattern_create_linear(0, 0, 0, 90);
        cairo_pattern_add_color_stop_rgba(hl, 0, 1, 1, 1, 0.16);
        cairo_pattern_add_color_stop_rgba(hl, 1, 1, 1, 1, 0.0);
        rounded_rect(cr, 2, 2, W - 4, 90, 14);
        cairo_set_source(cr, hl);
        cairo_fill(cr);
        cairo_pattern_destroy(hl);

        rounded_rect(cr, 9.5, 9.5, W - 19, H - 19, 10);
        set(cr, kSeam, 0.75);
        cairo_set_line_width(cr, 1.4);
        cairo_stroke(cr);

        cairo_pattern_t* lip = cairo_pattern_create_linear(0, H - 52, 0, H);
        cairo_pattern_add_color_stop_rgba(lip, 0, 0, 0, 0, 0.0);
        cairo_pattern_add_color_stop_rgba(lip, 1, 0, 0, 0, 0.30);
        rounded_rect(cr, 1, H - 54, W - 2, 53, 14);
        cairo_set_source(cr, lip);
        cairo_fill(cr);
        cairo_pattern_destroy(lip);

        logo(cr);

        // slider legends
        for (int i = 0; i < 2; ++i) {
            text(cr, kSliderNames[i], SLIDER_X[i], 384, 11.0, kInk, kCenter,
                 true, false, "DejaVu Sans", 88, 1.2);
            text(cr, kSliderFns[i], SLIDER_X[i], 397, 7.2, kInkSoft, kCenter,
                 false, false, "DejaVu Sans", 88, 1.0);
            // 0 / 5 / 10 marks beside the track
            text(cr, "10", SLIDER_X[i] - 27, TRACK_TOP + 4, 7.0, kInkSoft, kRight,
                 false, false, "DejaVu Sans", 0, 0.0);
            text(cr, "5",  SLIDER_X[i] - 27, (TRACK_TOP + TRACK_BOT) / 2 + 3, 7.0,
                 kInkSoft, kRight, false, false, "DejaVu Sans", 0, 0.0);
            text(cr, "0",  SLIDER_X[i] - 27, TRACK_BOT + 4, 7.0, kInkSoft, kRight,
                 false, false, "DejaVu Sans", 0, 0.0);
            slider_track(cr, SLIDER_X[i], TRACK_TOP, TRACK_BOT);
        }

        // toggle legends
        for (int t = 0; t < 2; ++t) {
            const TogglePrint& tp = kToggles[t];
            text(cr, tp.name, TOG_X[t], 420, 9.0, kInk, kCenter, true, false,
                 "DejaVu Sans", 0, 1.6);
            for (int i = 0; i < tp.npos; ++i) {
                const double lx = TOG_X[t] + (tp.npos == 2 ? (i ? 22.0 : -22.0)
                                                           : (i - 1) * 22.0);
                text(cr, tp.labels[i], lx, 470, 6.8, kInkSoft, kCenter, false,
                     false, "DejaVu Sans", 30, 0.4);
            }
        }

        // LED well
        cairo_arc(cr, LED_X, LED_Y, 7.5, 0, 2 * M_PI);
        cairo_set_source_rgba(cr, 0.10, 0.09, 0.07, 0.75);
        cairo_fill(cr);
        cairo_arc(cr, LED_X, LED_Y, 7.5, 0, 2 * M_PI);
        cairo_set_source_rgba(cr, 0.98, 0.95, 0.88, 0.30);
        cairo_set_line_width(cr, 0.9);
        cairo_stroke(cr);

        footswitch(cr, FOOT_X, FOOT_Y);
        text(cr, "ON / OFF", FOOT_X, FOOT_Y + 30, 8.0, kInk, kCenter, false,
             false, "DejaVu Sans", 0, 1.0);

        screw(cr, 15, 15);
        screw(cr, W - 15, 15);
        screw(cr, 15, H - 15);
        screw(cr, W - 15, H - 15);

        set(cr, kInk, 0.92);
        ob_brand::draw(cr, W / 2, H - 9, 10.5);
    }

    if (layers & kLayerHandles) {
        for (int i = 0; i < 2; ++i)
            slider_handle(cr, SLIDER_X[i], handleY(norm(s, i == 0 ? P_HARMONICS : P_BALANCE)));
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
