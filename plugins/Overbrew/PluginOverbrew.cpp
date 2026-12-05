/*
 * Overbrew - a Harmonic Percolator style hybrid fuzz/drive.
 *
 * DPF wrapper around the circuit-solver engine.  Mono in/out, the two
 * original controls (HARMONICS, BALANCE), a Stock/Albini model switch
 * and a Germanium/Off/Silicon clipper switch.
 *
 * Copyright (C) 2026 Dataforte
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "DistrhoPlugin.hpp"

#include <algorithm>
#include <cstring>
#include <vector>

#include "OverbrewEngine.hpp"
#include "Presets.hpp"

START_NAMESPACE_DISTRHO

// Presets come from presets/overbrew.json via Presets.hpp (make presets).
static_assert(preset_data::kParamCount == static_cast<unsigned>(kParamBypass),
              "presets/overbrew.json parameter list does not match DistrhoPluginInfo.h");

namespace {

void setEnum(Parameter& p, std::initializer_list<const char*> labels)
{
    const uint32_t n = static_cast<uint32_t>(labels.size());
    ParameterEnumerationValue* const values = new ParameterEnumerationValue[n];
    uint32_t i = 0;
    for (const char* label : labels)
    {
        values[i].label = label;
        values[i].value = static_cast<float>(i);
        ++i;
    }
    p.enumValues.count = n;
    p.enumValues.restrictedMode = true;
    p.enumValues.values = values;
}

} // namespace

// --------------------------------------------------------------------

class PluginOverbrew : public Plugin
{
public:
    PluginOverbrew()
        : Plugin(kParamCount, preset_data::kCount, 0)
    {
        for (uint32_t i = 0; i < kParamBypass; ++i)
            fParams[i] = preset_data::kDefaults.value[i];
        fParams[kParamBypass] = 0.0f;

        fEngine.prepare(getSampleRate(), std::max<uint32_t>(512, getBufferSize()));
        fEngine.setParams(fParams);
        fDry.resize(std::max<uint32_t>(512, getBufferSize()));
        fFadeStep = 1.0f / (0.010f * static_cast<float>(getSampleRate()));
        fWet = fParams[kParamBypass] > 0.5f ? 0.0f : 1.0f;
    }

    ~PluginOverbrew() override = default;

protected:
    const char* getLabel() const override { return "overbrew"; }
    const char* getDescription() const override
    {
        return "Overbrew: a hybrid germanium/silicon fuzz-drive modelled on the "
               "Interfax Harmonic Percolator. Two stacked common-emitter stages "
               "(PNP germanium + NPN silicon) with local feedback, an asymmetric "
               "1N695/4k7 clipper, the stock and Albini component sets, and a "
               "Germanium/Off/Silicon clipper switch.";
    }
    const char* getMaker() const override { return "Dataforte"; }
    const char* getHomePage() const override { return "https://github.com/dataforte-audio/overbrew"; }
    const char* getLicense() const override { return "GPL-2.0-or-later"; }
    uint32_t getVersion() const override { return d_version(0, 9, 1); }
    int64_t getUniqueId() const override { return d_cconst('D', 'o', 'v', 'w'); }

    void initAudioPort(const bool input, const uint32_t index, AudioPort& port) override
    {
        port.groupId = kPortGroupMono;
        Plugin::initAudioPort(input, index, port);
        // keep the symbols of the pre-DPF plugin: pedalboards store them
        port.symbol = input ? "in" : "out";
        port.name   = input ? "In" : "Out";
    }

    void initParameter(const uint32_t index, Parameter& p) override
    {
        p.hints = kParameterIsAutomatable;
        p.ranges.min = 0.0f;
        p.ranges.max = 10.0f;
        p.ranges.def = 5.0f;

        switch (index)
        {
        case kParamHarmonics:
            p.name = "HARMONICS";
            p.symbol = "harmonics";
            p.description = "Input attenuator: how hard the first stage is driven "
                            "(the original's 'Harmonics' slider).";
            break;
        case kParamBalance:
            p.name = "BALANCE";
            p.symbol = "balance";
            p.description = "Output level (the original's 'Balance' slider).";
            break;
        case kParamModel:
            p.hints |= kParameterIsInteger;
            p.name = "MODEL";
            p.symbol = "model";
            p.ranges.max = 1.0f;
            p.ranges.def = 1.0f;
            p.description = "Circuit values: the stock 1970s Interfax set or the "
                            "Steve Albini modified set.";
            setEnum(p, { "Stock", "Albini" });
            break;
        case kParamClip:
            p.hints |= kParameterIsInteger;
            p.name = "CLIP";
            p.symbol = "clip";
            p.ranges.max = 2.0f;
            p.ranges.def = 0.0f;
            p.description = "Clipper: the original asymmetric germanium pair, "
                            "lifted, or the symmetric silicon pair.";
            setEnum(p, { "Germanium", "Off", "Silicon" });
            break;
        case kParamBypass:
            p.initDesignation(kParameterDesignationBypass);
            break;
        }

        if (index < kParamBypass)
            p.ranges.def = preset_data::kDefaults.value[index];
    }

    void initProgramName(const uint32_t index, String& name) override
    {
        if (index < preset_data::kCount)
            name = preset_data::kEntries[index].name;
    }

    void loadProgram(const uint32_t index) override
    {
        if (index >= preset_data::kCount)
            return;
        for (uint32_t i = 0; i < kParamBypass; ++i)
            fParams[i] = preset_data::kEntries[index].value[i];
    }

    float getParameterValue(const uint32_t index) const override
    {
        return index < kParamCount ? fParams[index] : 0.0f;
    }

    void setParameterValue(const uint32_t index, const float value) override
    {
        if (index < kParamCount)
            fParams[index] = value;
    }

    void activate() override
    {
        fEngine.reset();
        fWet = fParams[kParamBypass] > 0.5f ? 0.0f : 1.0f;
    }

    void bufferSizeChanged(const uint32_t newBufferSize) override
    {
        fDry.resize(newBufferSize);
    }

    void sampleRateChanged(const double newSampleRate) override
    {
        fEngine.prepare(newSampleRate, std::max<uint32_t>(512, getBufferSize()));
        fFadeStep = 1.0f / (0.010f * static_cast<float>(newSampleRate));
    }

    void run(const float** inputs, float** outputs, const uint32_t frames) override
    {

        const float* const in = inputs[0];
        float* const out = outputs[0];
        if (frames == 0)
            return;

        const float target = fParams[kParamBypass] > 0.5f ? 0.0f : 1.0f;
        const bool fading = fWet != target;

        // keep the DSP running while bypassed so that re-engaging is seamless
        if (fading || target == 0.0f)
            std::memcpy(fDry.data(), in, sizeof(float) * frames);

        fEngine.setParams(fParams);
        fEngine.process(in, out, frames);

        if (!fading && target == 1.0f)
            return;
        if (!fading)
        {
            std::memcpy(out, fDry.data(), sizeof(float) * frames);
            return;
        }
        for (uint32_t i = 0; i < frames; ++i)
        {
            if (fWet < target)
                fWet = std::min(target, fWet + fFadeStep);
            else if (fWet > target)
                fWet = std::max(target, fWet - fFadeStep);
            out[i] = fDry[i] + fWet * (out[i] - fDry[i]);
        }
    }

private:
    overbrew::Engine fEngine;
    float fParams[kParamCount];
    std::vector<float> fDry;
    float fWet = 1.0f;
    float fFadeStep = 0.002f;

    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginOverbrew)
};

Plugin* createPlugin()
{
    return new PluginOverbrew();
}

END_NAMESPACE_DISTRHO
