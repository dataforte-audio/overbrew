/*
 * Renders the modgui for Overbrew from the same cairo artwork as the
 * plugin UI (plugins/Overbrew/Artwork.hpp).
 *
 *   render_modgui <outdir>            modgui images, icon.html, stylesheet.css
 *                                     and modgui.ttl (positions come from the
 *                                     artwork's control layout)
 *   render_modgui --preview <file> [scale [v0 v1 ...]]
 *                                     full pedal; optional parameter values
 *                                     in parameter order (default: defaults)
 *
 * Copyright (C) 2026 Dataforte
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "../plugins/Overbrew/Artwork.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

using namespace ob_art;

// modgui CSS size of the pedal = design size * CSS_SCALE; images are
// rendered at IMG_SCALE times that for high-DPI screens.
static constexpr double CSS_SCALE = 0.8;
static constexpr double IMG_SCALE = 2.0;
static constexpr int FADER_FRAMES = 61;

static constexpr double FADER_BOX_W = SLIDER_BOX_W;
static constexpr double FADER_BOX_H = SLIDER_BOX_H;
static constexpr double LED_BOX = 30.0;
static constexpr double BYPASS_BOX = 50.0;

static bool g_fractional = false;

static std::string px(double design)
{
    const double v = design * CSS_SCALE;
    if (std::fabs(v - std::round(v)) > 1e-6) {
        std::fprintf(stderr, "error: CSS value %g px is not a whole pixel\n", v);
        g_fractional = true;
    }
    char b[32];
    std::snprintf(b, sizeof b, "%gpx", v);
    return b;
}

// absolutely positioned rectangle of w x h design units centred on (x, y)
static std::string place(double x, double y, double w, double h)
{
    return "left: " + px(x - w / 2) + "; top: " + px(y - h / 2) +
           "; width: " + px(w) + "; height: " + px(h) + ";";
}

static std::string film(const char* img, int frames, double w, double h)
{
    return std::string("background-image: url(/resources/") + img +
           "{{{ns}}}); background-repeat: no-repeat; background-size: " +
           px(w * frames) + " " + px(h) + ";";
}

static bool save(cairo_surface_t* s, const std::string& path)
{
    if (cairo_surface_write_to_png(s, path.c_str()) != CAIRO_STATUS_SUCCESS) {
        std::fprintf(stderr, "cannot write %s\n", path.c_str());
        return false;
    }
    std::printf("wrote %s (%dx%d)\n", path.c_str(),
                cairo_image_surface_get_width(s), cairo_image_surface_get_height(s));
    return true;
}

static bool write_text(const std::string& path, const std::string& body)
{
    std::ofstream f(path);
    f << body;
    std::printf("wrote %s\n", path.c_str());
    return bool(f);
}

static cairo_surface_t* surface(double w, double h, double scale, cairo_t** cr)
{
    cairo_surface_t* s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
                                                    (int)std::lround(w * scale),
                                                    (int)std::lround(h * scale));
    *cr = cairo_create(s);
    cairo_scale(*cr, scale, scale);
    return s;
}

static bool pedal(const std::string& path, unsigned layers, double scale, const State& st = State())
{
    cairo_t* cr;
    cairo_surface_t* s = surface(W, H, scale, &cr);
    draw(cr, st, layers);
    cairo_destroy(cr);
    const bool ok = save(s, path);
    cairo_surface_destroy(s);
    return ok;
}

// Vertical film strip: frame i draws `fn(cr, i)` with the cairo origin at
// the centre of the frame.
template <typename F>
static bool vstrip(const std::string& path, int frames, double w, double h,
                   double scale, F fn)
{
    cairo_t* cr;
    cairo_surface_t* s = surface(w * frames, h, scale, &cr);
    for (int i = 0; i < frames; ++i) {
        cairo_save(cr);
        cairo_translate(cr, i * w + w / 2, h / 2);
        fn(cr, i);
        cairo_restore(cr);
    }
    cairo_destroy(cr);
    const bool ok = save(s, path);
    cairo_surface_destroy(s);
    return ok;
}

static const char* kJacks = R"(    <div class="mod-pedal-input">
        {{#effect.ports.audio.input}}
        <div class="mod-input mod-input-disconnected" title="{{name}}" mod-role="input-audio-port" mod-port-symbol="{{symbol}}">
            <div class="mod-pedal-input-image"></div>
        </div>
        {{/effect.ports.audio.input}}
    </div>
    <div class="mod-pedal-output">
        {{#effect.ports.audio.output}}
        <div class="mod-output mod-output-disconnected" title="{{name}}" mod-role="output-audio-port" mod-port-symbol="{{symbol}}">
            <div class="mod-pedal-output-image"></div>
        </div>
        {{/effect.ports.audio.output}}
    </div>
)";

static bool write_modgui_text(const std::string& dir)
{
    std::string html =
        "<div class=\"mod-pedal ob-pedal\">\n"
        "    <div mod-role=\"drag-handle\" class=\"mod-drag-handle\"></div>\n"
        "    <div class=\"ob-fader ob-harmonics\" mod-role=\"input-control-port\" mod-port-symbol=\"harmonics\" mod-widget=\"film\"></div>\n"
        "    <div class=\"ob-fader ob-balance\" mod-role=\"input-control-port\" mod-port-symbol=\"balance\" mod-widget=\"film\"></div>\n"
        "    <div class=\"ob-tog ob-model\" mod-role=\"input-control-port\" mod-port-symbol=\"model\" mod-widget=\"film\"></div>\n"
        "    <div class=\"ob-tog ob-clip\" mod-role=\"input-control-port\" mod-port-symbol=\"clip\" mod-widget=\"film\"></div>\n"
        "    <div class=\"ob-led\" mod-role=\"bypass-light\"></div>\n"
        "    <div class=\"ob-bypass\" mod-role=\"bypass\"></div>\n";
    html += kJacks;
    html += "</div>\n";

    std::string css = "/* generated by tools/render_modgui.cpp from Artwork.hpp -- do not edit */\n";
    css += ".ob-pedal { position: relative; width: " + px(W) + "; height: " + px(H) +
           "; background-image: url(/resources/pedal.png{{{ns}}}); background-size: " +
           px(W) + " " + px(H) + "; background-repeat: no-repeat; }\n";
    // z-index: mod-ui lays an invisible .mod-drag-handle over the whole pedal
    // with z-index 20 (html/css/pedals.css), so a control without a z-index
    // never receives clicks or wheel events.
    css += ".ob-pedal .ob-fader, .ob-pedal .ob-tog, .ob-pedal .ob-led, "
           ".ob-pedal .ob-bypass { position: absolute; cursor: pointer; z-index: 30; }\n";
    css += ".ob-pedal .ob-harmonics { " + place(SLIDER_X[0], SLIDER_Y, FADER_BOX_W, FADER_BOX_H) +
           " " + film("fader.png", FADER_FRAMES, FADER_BOX_W, FADER_BOX_H) + " }\n";
    css += ".ob-pedal .ob-balance { " + place(SLIDER_X[1], SLIDER_Y, FADER_BOX_W, FADER_BOX_H) +
           " " + film("fader.png", FADER_FRAMES, FADER_BOX_W, FADER_BOX_H) + " }\n";
    css += ".ob-pedal .ob-model { " + place(TOG_X[0], TOG_Y, TOG_BOX, TOG_BOX) +
           " " + film("toggle2.png", 2, TOG_BOX, TOG_BOX) + " }\n";
    css += ".ob-pedal .ob-clip { " + place(TOG_X[1], TOG_Y, TOG_BOX, TOG_BOX) +
           " " + film("toggle3.png", 3, TOG_BOX, TOG_BOX) + " }\n";
    css += ".mod-pedal.ob-pedal .ob-led { " + place(LED_X, LED_Y, LED_BOX, LED_BOX) +
           " " + film("led.png", 2, LED_BOX, LED_BOX) + " background-position: 0px 0px; }\n";
    // the bypass light: mod-ui styles every .mod-light.on/.off with its own
    // 32x32 red-light images (.mod-pedal .mod-light.on/.off in pedals.css),
    // which would replace our 2-frame strip and stretch/crop it. Out-specify it.
    css += ".mod-pedal.ob-pedal .ob-led.off { background-position: 0px 0px; }\n";
    css += ".mod-pedal.ob-pedal .ob-led.on { background-position: -" + px(LED_BOX) + " 0px; }\n";
    css += ".ob-pedal .ob-bypass { " + place(FOOT_X, FOOT_Y, BYPASS_BOX, BYPASS_BOX) +
           " border-radius: 50%; cursor: pointer; }\n";
    css += ".ob-pedal .mod-pedal-input, .ob-pedal .mod-pedal-output { top: " + px(285.0) + "; }\n";

    const std::string ttl =
        "@prefix modgui: <http://moddevices.com/ns/modgui#> .\n"
        "@prefix lv2:    <http://lv2plug.in/ns/lv2core#> .\n\n"
        "<http://dataforte.net/plugins/overbrew>\n"
        "    modgui:gui [\n"
        "        modgui:resourcesDirectory <modgui> ;\n"
        "        modgui:iconTemplate <modgui/icon.html> ;\n"
        "        modgui:stylesheet <modgui/stylesheet.css> ;\n"
        "        modgui:screenshot <modgui/screenshot.png> ;\n"
        "        modgui:thumbnail <modgui/thumbnail.png> ;\n"
        "        modgui:brand \"Dataforte\" ;\n"
        "        modgui:label \"Overbrew\" ;\n"
        "    ] .\n";

    return write_text(dir + "/icon.html", html) &&
           write_text(dir + "/stylesheet.css", css) &&
           write_text(dir + "/modgui.ttl", ttl);
}

int main(int argc, char** argv)
{
    if (argc >= 3 && std::string(argv[1]) == "--preview") {
        const double scale = argc >= 4 ? std::atof(argv[3]) : 1.0;
        State st;
        for (int i = 4; i < argc && i - 4 < P_COUNT; ++i)
            st.value[i - 4] = static_cast<float>(std::atof(argv[i]));
        return pedal(argv[2], kLayerAll, scale, st) ? 0 : 1;
    }
    if (argc != 2) {
        std::fprintf(stderr, "usage: %s <outdir> | --preview <file.png> [scale [values...]]\n", argv[0]);
        return 1;
    }
    const std::string dir = argv[1];
    const double sc = CSS_SCALE * IMG_SCALE;   // design units -> image pixels
    bool ok = true;

    ok &= pedal(dir + "/pedal.png", kLayerBody, sc);
    ok &= vstrip(dir + "/fader.png", FADER_FRAMES, FADER_BOX_W, FADER_BOX_H, sc,
                 [](cairo_t* cr, int i) {
                     const double n = i / double(FADER_FRAMES - 1);
                     slider_handle(cr, 0, (0.5 - n) * (TRACK_BOT - TRACK_TOP));
                 });
    ok &= vstrip(dir + "/led.png", 2, LED_BOX, LED_BOX, sc, [](cairo_t* cr, int i) {
        led(cr, 0, 0, i == 1);
    });
    ok &= vstrip(dir + "/toggle2.png", 2, TOG_BOX, TOG_BOX, sc, [](cairo_t* cr, int i) {
        mini_toggle(cr, 0, 0, i, 2);
    });
    ok &= vstrip(dir + "/toggle3.png", 3, TOG_BOX, TOG_BOX, sc, [](cairo_t* cr, int i) {
        mini_toggle(cr, 0, 0, i, 3);
    });
    ok &= pedal(dir + "/screenshot.png", kLayerAll, CSS_SCALE);
    ok &= pedal(dir + "/thumbnail.png", kLayerAll, CSS_SCALE * 0.3);

    ok &= write_modgui_text(dir);
    if (g_fractional) {
        std::fprintf(stderr, "error: fix the layout in Artwork.hpp (positions must snap to "
                             "1.25 design units)\n");
        return 1;
    }
    return ok ? 0 : 1;
}
