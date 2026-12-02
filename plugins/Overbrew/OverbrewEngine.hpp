/*
 * Overbrew - a Harmonic Percolator style hybrid fuzz/drive.
 *
 * Circuit solver: two stacked Ebers-Moll transistors (PNP germanium Q1,
 * NPN silicon Q2), the shared AC-grounded emitter node, the local
 * collector-base feedback resistors, the coupling capacitors and the
 * asymmetric 1N695 / 4k7 clipper are all solved per sample with a small
 * Newton iteration.  The linear input network is reduced analytically.
 *
 * Copyright (C) 2026 Dataforte
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef OVERBREW_ENGINE_HPP_INCLUDED
#define OVERBREW_ENGINE_HPP_INCLUDED

#include <cstdint>

namespace overbrew {

// Parameter indices, matching DistrhoPluginInfo.h and presets/overbrew.json.
enum Param {
    kParamHarmonics = 0,
    kParamBalance,
    kParamModel,   // 0 = Stock, 1 = Albini
    kParamClip,    // 0 = Ge, 1 = Off, 2 = Si
    kParamCount
};

class Engine
{
public:
    Engine();

    void prepare(double sampleRate, uint32_t maxBlock);
    void reset();

    // Push the current parameter values (same order as Param).
    void setParams(const float* values);

    void process(const float* in, float* out, uint32_t frames);

private:
    struct Model
    {
        double R1, R2, R3, R4;
        double C4, C5;
        double Vb1, Vc1, Vb2, Vc2, Ve;
    };

    void selectModel(int model);
    void solveDc(Model& m);
    void updateDiscrete(int model, int clip);

    // circuit evaluation
    void q1(double vb, double vc, double ve,
            double& IE, double& IC, double& IB,
            double dIE[3], double dIC[3], double dIB[3]) const;
    void q2(double vb, double vc, double ve,
            double& IE, double& IC, double& IB,
            double dIE[3], double dIC[3], double dIB[3]) const;

    // Newton helpers
    static bool solveLinear(double* A, const double* b, double* x, int n);
    void sampleNode(double vin, double& out);

    double fSampleRate;
    int    fModel;
    int    fClip;
    bool   fNeedsReset;

    // smoothed controls
    double fHarmTarget, fBalTarget;
    double fHarm, fBal;

    // discrete switching (short mute so toggling does not click)
    int    fPendingModel, fPendingClip;
    int    fFadeState;      // 0 normal, 1 fade out, 2 fade in
    int    fFadePos;
    int    fFadeLen;
    double fFadeGain;

    // active model / conductances
    Model  fM;
    double gR1, gR2, gR3, gR4, gR5, gPot;
    double gc1, gc2, gc4, gc5, gc6;
    double fIsGe, fIsSi;    // 0 when the corresponding clipper is off

    // capacitor states (voltage across, companion current)
    double vC1, vC2, vC4, vC5, vC6;
    double iC1, iC2, iC4, iC5, iC6;

    // previous node solution (warm start)
    double x0, x1, x2, x3, x4, x5;
};

} // namespace overbrew

#endif
