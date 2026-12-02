/*
 * Overbrew - scalable cairo UI (DPF).
 *
 * The pedal is drawn by Artwork.hpp in a fixed design space and scaled
 * to the window, keeping the aspect ratio. Interaction:
 *   sliders  click/drag to the fader position, wheel, double-click
 *            resets to the default
 *   switches click steps to the next position (MODEL, CLIP)
 *   foot     click toggles bypass
 *
 * Copyright (C) 2026 Dataforte
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "DistrhoUI.hpp"
#include "Artwork.hpp"
#include "Presets.hpp"

#include <algorithm>
#include <cmath>

START_NAMESPACE_DISTRHO

using DGL_NAMESPACE::CairoGraphicsContext;

static_assert(static_cast<int>(ob_art::P_COUNT) == static_cast<int>(kParamCount),
              "artwork and plugin parameter lists differ");

class UIOverbrew : public UI
{
public:
    UIOverbrew()
        : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT)
    {
        const double s = getScaleFactor();
        if (s != 1.0)
            setSize(static_cast<uint>(ob_art::W * s), static_cast<uint>(ob_art::H * s));
        setGeometryConstraints(static_cast<uint>(ob_art::W * 0.5 * s),
                               static_cast<uint>(ob_art::H * 0.5 * s), true, false);

        for (int i = 0; i < ob_art::P_COUNT; ++i)
            fDefaults[i] = fState.value[i];
    }

protected:
    // ---- host -> UI ------------------------------------------------
    void parameterChanged(const uint32_t index, const float value) override
    {
        if (index < static_cast<uint32_t>(ob_art::P_COUNT)) {
            fState.value[index] = value;
            repaint();
        }
    }

    // LV2 UI programs extension (and the equivalent VST3/CLAP callbacks):
    // the host has already loaded the program on the plugin side, so mirror
    // the values in the face without writing them back.
    void programLoaded(const uint32_t index) override
    {
        if (index >= preset_data::kCount)
            return;
        for (uint32_t i = 0; i < static_cast<uint32_t>(ob_art::P_COUNT); ++i)
            fState.value[i] = preset_data::kEntries[index].value[i];
        repaint();
    }

    // ---- drawing ---------------------------------------------------
    void onCairoDisplay(const CairoGraphicsContext& context) override
    {
        cairo_t* const cr = context.handle;
        updateTransform();

        cairo_set_source_rgb(cr, 0.16, 0.16, 0.17);
        cairo_paint(cr);

        cairo_save(cr);
        cairo_translate(cr, fOffX, fOffY);
        cairo_scale(cr, fScale, fScale);
        ob_art::draw(cr, fState);
        cairo_restore(cr);
    }

    // ---- interaction -----------------------------------------------
    bool onMouse(const MouseEvent& ev) override
    {
        if (ev.button != 1)
            return false;

        if (!ev.press) {
            if (fDragging >= 0) {
                editParameter(fDragging, false);
                fDragging = -1;
                return true;
            }
            return false;
        }

        const ob_art::Control* c = hit(ev.pos.getX(), ev.pos.getY());
        if (c == nullptr)
            return false;

        if (c->kind == ob_art::kSlider) {
            const bool dbl = c->param == fLastClickParam && ev.time - fLastClickTime < 350;
            fLastClickParam = c->param;
            fLastClickTime = ev.time;
            if (dbl) {
                setValue(c->param, fDefaults[c->param], true);
                return true;
            }
            fDragging = c->param;
            editParameter(c->param, true);
            setValue(c->param, sliderValue(c->param, ev.pos.getY()), false);
            return true;
        }

        // toggles step to the next position; the footswitch flips
        const float maxv = paramMax(c->param);
        float v = fState.value[c->param] + 1.0f;
        if (v > maxv + 0.5f)
            v = 0.0f;
        setValue(c->param, v, true);
        return true;
    }

    bool onMotion(const MotionEvent& ev) override
    {
        if (fDragging < 0)
            return false;
        const ob_art::Control* c = control(fDragging);
        if (c == nullptr || c->kind != ob_art::kSlider)
            return false;
        setValue(fDragging, sliderValue(fDragging, ev.pos.getY()), false);
        return true;
    }

    bool onScroll(const ScrollEvent& ev) override
    {
        const ob_art::Control* c = hit(ev.pos.getX(), ev.pos.getY());
        if (c == nullptr || c->kind != ob_art::kSlider)
            return false;
        const double step = (paramMax(c->param) - paramMin(c->param)) /
                            ((ev.mod & kModifierShift) ? 500.0 : 50.0);
        setValue(c->param, static_cast<float>(fState.value[c->param] + ev.delta.getY() * step), true);
        return true;
    }

private:
    ob_art::State fState;
    float fDefaults[ob_art::P_COUNT];
    double fScale = 1.0, fOffX = 0.0, fOffY = 0.0;
    int fDragging = -1;
    int fLastClickParam = -1;
    uint fLastClickTime = 0;

    void updateTransform()
    {
        const double w = getWidth(), h = getHeight();
        fScale = std::min(w / ob_art::W, h / ob_art::H);
        fOffX = (w - ob_art::W * fScale) / 2.0;
        fOffY = (h - ob_art::H * fScale) / 2.0;
    }

    // screen y -> fader value (the track runs TRACK_TOP..TRACK_BOT)
    float sliderValue(const int param, const double py)
    {
        updateTransform();
        const double y = (py - fOffY) / fScale;
        const double n = (ob_art::TRACK_BOT - y) / (ob_art::TRACK_BOT - ob_art::TRACK_TOP);
        return static_cast<float>(std::max(0.0, std::min(1.0, n)) * 10.0);
    }

    static const ob_art::Control* control(const int param)
    {
        for (const ob_art::Control& c : ob_art::kControls)
            if (c.param == param)
                return &c;
        return nullptr;
    }

    const ob_art::Control* hit(const double px, const double py)
    {
        updateTransform();
        const double x = (px - fOffX) / fScale;
        const double y = (py - fOffY) / fScale;
        for (const ob_art::Control& c : ob_art::kControls) {
            if (c.kind == ob_art::kFoot) {
                const double dx = x - c.x, dy = y - c.y;
                if (dx * dx + dy * dy <= c.r * c.r)
                    return &c;
            } else {
                if (std::abs(x - c.x) <= c.w / 2 && std::abs(y - c.y) <= c.h / 2)
                    return &c;
            }
        }
        return nullptr;
    }

    static float paramMin(const int) { return 0.0f; }

    static float paramMax(const int param)
    {
        if (param == ob_art::P_CLIP) return 2.0f;
        if (param == ob_art::P_MODEL || param == ob_art::P_BYPASS) return 1.0f;
        return 10.0f;
    }

    // set locally, notify the host (wrapping in a gesture when needed)
    void setValue(const int param, float value, const bool gesture)
    {
        const ob_art::Control* c = control(param);
        value = std::max(paramMin(param), std::min(paramMax(param), value));
        if (c->kind != ob_art::kSlider)
            value = std::round(value);
        if (gesture)
            editParameter(param, true);
        fState.value[param] = value;
        setParameterValue(param, value);
        if (gesture)
            editParameter(param, false);
        repaint();
    }

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UIOverbrew)
};

UI* createUI()
{
    return new UIOverbrew();
}

END_NAMESPACE_DISTRHO
