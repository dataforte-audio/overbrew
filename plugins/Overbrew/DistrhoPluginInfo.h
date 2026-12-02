/*
 * Overbrew - a Harmonic Percolator style hybrid fuzz/drive.
 *
 * Copyright (C) 2026 Dataforte
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef DISTRHO_PLUGIN_INFO_H_INCLUDED
#define DISTRHO_PLUGIN_INFO_H_INCLUDED

#define DISTRHO_PLUGIN_BRAND   "Dataforte"
#define DISTRHO_PLUGIN_NAME    "Overbrew"
#define DISTRHO_PLUGIN_URI     "http://dataforte.net/plugins/overbrew"
#define DISTRHO_PLUGIN_CLAP_ID "net.dataforte.overbrew"

#define DISTRHO_PLUGIN_BRAND_ID  Dfte
#define DISTRHO_PLUGIN_UNIQUE_ID Ovrw

#define DISTRHO_PLUGIN_HAS_UI          1
#define DISTRHO_PLUGIN_IS_RT_SAFE      1
#define DISTRHO_PLUGIN_NUM_INPUTS      1
#define DISTRHO_PLUGIN_NUM_OUTPUTS     1
#define DISTRHO_PLUGIN_WANT_PROGRAMS   1
/* static modgui shipped in modgui/ (rendered from Artwork.hpp) */
#define DISTRHO_PLUGIN_USES_MODGUI        1
#define DISTRHO_PLUGIN_USES_CUSTOM_MODGUI 1

#define DISTRHO_PLUGIN_LV2_CATEGORY    "lv2:DistortionPlugin"
#define DISTRHO_PLUGIN_VST3_CATEGORIES "Fx"
#define DISTRHO_PLUGIN_CLAP_FEATURES   "audio-effect"

#define DISTRHO_UI_USE_CAIRO       1
#define DISTRHO_UI_USER_RESIZABLE  1
#define DISTRHO_UI_DEFAULT_WIDTH   320
#define DISTRHO_UI_DEFAULT_HEIGHT  580

// Parameter order matches the engine and presets/overbrew.json.
// Bypass is always last (DPF convention; the preset table excludes it).
enum Parameters {
    kParamHarmonics = 0,  // 0..10 pot position, input attenuator
    kParamBalance,        // 0..10 pot position, output attenuator
    kParamModel,          // 0 = Stock, 1 = Albini
    kParamClip,           // 0 = Germanium, 1 = Off, 2 = Silicon
    kParamBypass,
    kParamCount
};

#endif
