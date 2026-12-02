/*
 * Overbrew - a Harmonic Percolator style hybrid fuzz/drive.
 *
 * The circuit (Aion FX "Particle" trace of the Interfax HP-1):
 *
 *   IN -- HARMONICS 100kA -- C2 47n -- B Q1 (2N404A PNP Ge)
 *                                      C Q1 -- R1 -- B Q1   (local feedback)
 *                                      C Q1 -- R2 -- gnd
 *                                      C Q1 -- C4 -- B Q2   (2N3565 NPN Si)
 *                                      C Q1 -- C5 -- gnd
 *   Q1 E -------------------------+--- Q2 E
 *                                 C3 47u -- gnd
 *   Q2 C -- R4 91k -- +9V
 *   Q2 C -- R3 -- B Q2             (local feedback)
 *   Q2 C -- C6 100n -- D3 1N695 -- gnd        (asymmetric Ge clipper)
 *                   -- R5 4k7 + D2 1N695 -- gnd
 *                   -- BALANCE 50kA -- OUT
 *
 * Q1 and Q2 are a DC series stack through the shared emitter node; C3
 * makes that node an AC ground, so at audio frequencies both are plain
 * common-emitter stages with local shunt feedback.  Q1 sits near
 * saturation, which is where the even-order character starts.
 *
 * Device model: Ebers-Moll, both junctions, per sample Newton.  The
 * linear input network (source / pot / C1 / C2) is eliminated
 * analytically; the six unknowns are Q1 base/collector, Q2
 * base/collector, the output node and the R5/D2 mid node.
 *
 * Copyright (C) 2026 Dataforte
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "OverbrewEngine.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace overbrew {

namespace {

constexpr double kVT   = 0.02585;   // thermal voltage, 300 K
constexpr double kVCC  = 9.0;       // battery / supply rail

// Q1: 2N404A germanium PNP.  Is and the effective forward beta are
// calibrated to the published DC readings of a stock unit (Q1
// E 2.01 V / B 1.89 V / C 1.37 V, Veb = 0.12 V).  The 2N404 is a low
// gain part in this circuit (hFE 30..70); the reverse beta is small.
constexpr double kQ1Is = 2.4e-7;
constexpr double kQ1BF = 35.0;
constexpr double kQ1BR = 2.0;

// Q2: 2N3565 silicon NPN (2N3904 equivalent), hFE ~200.
constexpr double kQ2Is = 4.5e-15;
constexpr double kQ2BF = 200.0;
constexpr double kQ2BR = 3.0;

// Passive parts shared by both versions (Aion Particle trace values)
constexpr double kR5     = 4.7e3;    // series resistor in one Ge diode leg
constexpr double kPotH   = 100e3;    // HARMONICS 100kA, input attenuator
constexpr double kPotB   = 50e3;     // BALANCE 50kA, output attenuator
constexpr double kC1     = 100e-12;  // wiper RF shunt
constexpr double kC2     = 47e-9;    // input coupling
constexpr double kC6     = 100e-9;   // output coupling

// Germanium 1N695: Vf ~ 0.26 V at 1 mA (Madbean measurement)
constexpr double kNGe  = 1.5;
constexpr double kIsGe = 1.23e-6;
// 1N914 silicon: Vf ~ 0.6 V at 1 mA.  Each "diode" of the Aion
// symmetric pair is two 1N914 in series, modelled with 2*Vt.
constexpr double kNSi  = 1.0;
constexpr double kIsSi = 8.0e-15;

constexpr double kModelStock[5]  = {220e3, 20e3, 750e3, 91e3, 0.0};
constexpr double kModelAlbini[5] = {51e3,  91e3, 3.9e6, 91e3, 0.0};

inline double clampd(double x, double lo, double hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

// exp with a linear extension above 40 (keeps Newton finite)
inline double sexp(double x)
{
    if (x > 40.0)
        return std::exp(40.0) * (1.0 + (x - 40.0));
    return std::exp(x);
}

inline double alpha(double beta) { return beta / (beta + 1.0); }

inline double taperA(double p)   // A (log) taper approximation, 0..10
{
    const double q = clampd(p, 0.0, 10.0) / 10.0;
    return std::pow(q, 2.5);
}

} // namespace

// --------------------------------------------------------------------

Engine::Engine()
    : fSampleRate(48000.0)
    , fModel(1)               // Albini is the default voicing
    , fClip(0)                // original germanium clipper
    , fNeedsReset(true)
    , fHarmTarget(6.5), fBalTarget(7.0)
    , fHarm(6.5), fBal(7.0)
    , fPendingModel(1), fPendingClip(0)
    , fFadeState(0), fFadePos(0), fFadeLen(0), fFadeGain(1.0)
    , gR1(0), gR2(0), gR3(0), gR4(0), gR5(1.0 / kR5), gPot(1.0 / kPotB)
    , gc1(0), gc2(0), gc4(0), gc5(0), gc6(0)
    , fIsGe(kIsGe), fIsSi(0.0)
    , vC1(0), vC2(0), vC4(0), vC5(0), vC6(0)
    , iC1(0), iC2(0), iC4(0), iC5(0), iC6(0)
    , x0(0), x1(0), x2(0), x3(0), x4(0), x5(0)
{
}

void Engine::prepare(double sampleRate, uint32_t)
{
    fSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    gc1 = 2.0 * kC1 * fSampleRate;
    gc2 = 2.0 * kC2 * fSampleRate;
    gc6 = 2.0 * kC6 * fSampleRate;
    fFadeLen = std::max(1, int(0.004 * fSampleRate));   // 4 ms per half

    fModel = 1;
    fClip = 0;
    fPendingModel = 1;
    fPendingClip = 0;
    updateDiscrete(fModel, fClip);
    fNeedsReset = false;
}

void Engine::setParams(const float* values)
{
    fHarmTarget = clampd(values[kParamHarmonics], 0.0, 10.0);
    fBalTarget  = clampd(values[kParamBalance],   0.0, 10.0);

    const int model = int(values[kParamModel] + 0.5f);
    const int clip  = int(values[kParamClip] + 0.5f);

    if (model != fPendingModel || clip != fPendingClip)
    {
        fPendingModel = clampd(model, 0, 1);
        fPendingClip  = clampd(clip, 0, 2);
        if (fFadeState == 0)
        {
            fFadeState = 1;
            fFadePos = 0;
        }
    }
}

void Engine::reset()
{
    updateDiscrete(fModel, fClip);
}

// --------------------------------------------------------------------
// Ebers-Moll devices.  Derivative vectors are wrt (base, collector,
// emitter).  Q1 is PNP: IE flows into the emitter, IC out of the
// collector, IB out of the base.
// --------------------------------------------------------------------

void Engine::q1(double vb, double vc, double ve,
                double& IE, double& IC, double& IB,
                double dIE[3], double dIC[3], double dIB[3]) const
{
    const double aF = alpha(kQ1BF);
    const double aR = alpha(kQ1BR);
    const double IES = kQ1Is / (1.0 - aF * aR);

    const double e_eb = sexp((ve - vb) / kVT);
    const double e_cb = sexp((vc - vb) / kVT);
    const double IF = IES * (e_eb - 1.0);
    const double IR = IES * (e_cb - 1.0);

    IE = IF - aR * IR;
    IC = aF * IF - IR;
    IB = (1.0 - aF) * IF + (1.0 - aR) * IR;

    const double dIF[3] = {-IES * e_eb / kVT, 0.0,  IES * e_eb / kVT};
    const double dIR[3] = {-IES * e_cb / kVT, IES * e_cb / kVT, 0.0};
    for (int i = 0; i < 3; ++i)
    {
        dIE[i] = dIF[i] - aR * dIR[i];
        dIC[i] = aF * dIF[i] - dIR[i];
        dIB[i] = (1.0 - aF) * dIF[i] + (1.0 - aR) * dIR[i];
    }
}

void Engine::q2(double vb, double vc, double ve,
                double& IE, double& IC, double& IB,
                double dIE[3], double dIC[3], double dIB[3]) const
{
    const double aF = alpha(kQ2BF);
    const double aR = alpha(kQ2BR);
    const double IES = kQ2Is / (1.0 - aF * aR);

    const double e_be = sexp((vb - ve) / kVT);
    const double e_bc = sexp((vb - vc) / kVT);
    const double IF = IES * (e_be - 1.0);
    const double IR = IES * (e_bc - 1.0);

    IC = aF * IF - IR;
    IB = (1.0 - aF) * IF + (1.0 - aR) * IR;
    IE = IF - aR * IR;

    const double dIF[3] = {IES * e_be / kVT, 0.0, -IES * e_be / kVT};
    const double dIR[3] = {IES * e_bc / kVT, -IES * e_bc / kVT, 0.0};
    for (int i = 0; i < 3; ++i)
    {
        dIC[i] = aF * dIF[i] - dIR[i];
        dIB[i] = (1.0 - aF) * dIF[i] + (1.0 - aR) * dIR[i];
        dIE[i] = dIF[i] - aR * dIR[i];
    }
}

// --------------------------------------------------------------------
// DC operating point (both emitters tied, C3 open).  Solved once per
// model with a supply homotopy; the published stock voltages are the
// calibration target (see the README).
// --------------------------------------------------------------------

void Engine::solveDc(Model& m)
{
    const double g1 = 1.0 / m.R1, g2 = 1.0 / m.R2;
    const double g3 = 1.0 / m.R3, g4 = 1.0 / m.R4;

    auto eval = [&](const double* x, double vcc, double* F)
    {
        double IE1, IC1, IB1, IE2, IC2, IB2;
        double a[3], b[3], c[3], d[3], e[3], f[3];
        q1(x[0], x[1], x[4], IE1, IC1, IB1, a, b, c);
        q2(x[2], x[3], x[4], IE2, IC2, IB2, d, e, f);
        F[0] = (x[0] - x[1]) * g1 - IB1;
        F[1] = (x[1] - x[0]) * g1 + x[1] * g2 - IC1;
        F[2] = (x[2] - x[3]) * g3 + IB2;
        F[3] = (x[3] - vcc) * g4 + (x[3] - x[2]) * g3 + IC2;
        F[4] = IE1 - IE2;
    };

    auto jac = [&](const double* x, double* J)
    {
        double IE1, IC1, IB1, IE2, IC2, IB2;
        double dIE1[3], dIC1[3], dIB1[3], dIE2[3], dIC2[3], dIB2[3];
        q1(x[0], x[1], x[4], IE1, IC1, IB1, dIE1, dIC1, dIB1);
        q2(x[2], x[3], x[4], IE2, IC2, IB2, dIE2, dIC2, dIB2);
        std::memset(J, 0, 25 * sizeof(double));
        J[0 * 5 + 0] =  g1 - dIB1[0];
        J[0 * 5 + 1] = -g1 - dIB1[1];
        J[0 * 5 + 4] =      - dIB1[2];
        J[1 * 5 + 0] = -g1 - dIC1[0];
        J[1 * 5 + 1] =  g1 + g2 - dIC1[1];
        J[1 * 5 + 4] =      - dIC1[2];
        J[2 * 5 + 2] =  g3 + dIB2[0];
        J[2 * 5 + 3] = -g3 + dIB2[1];
        J[2 * 5 + 4] =      + dIB2[2];
        J[3 * 5 + 2] = -g3 + dIC2[0];
        J[3 * 5 + 3] =  g3 + g4 + dIC2[1];
        J[3 * 5 + 4] =      + dIC2[2];
        J[4 * 5 + 0] =  dIE1[0];
        J[4 * 5 + 1] =  dIE1[1];
        J[4 * 5 + 2] = -dIE2[0];
        J[4 * 5 + 3] = -dIE2[1];
        J[4 * 5 + 4] =  dIE1[2] - dIE2[2];
    };

    double x[5] = {2.0, 1.5, 2.6, 3.0, 2.0};
    for (int step = 0; step <= 50; ++step)
    {
        const double vcc = 0.1 + (kVCC - 0.1) * double(step) / 50.0;
        for (int it = 0; it < 60; ++it)
        {
            double F[5], J[25], dx[5];
            eval(x, vcc, F);
            double nrm = 0.0;
            for (int i = 0; i < 5; ++i) nrm += F[i] * F[i];
            if (nrm < 1e-26) break;
            jac(x, J);
            for (int i = 0; i < 5; ++i) dx[i] = -F[i];
            if (!solveLinear(J, dx, dx, 5)) break;
            double stepf = 1.0;
            bool accepted = false;
            for (int ls = 0; ls < 30; ++ls)
            {
                double xt[5], Ft[5];
                for (int i = 0; i < 5; ++i) xt[i] = x[i] + stepf * dx[i];
                eval(xt, vcc, Ft);
                double nt = 0.0;
                for (int i = 0; i < 5; ++i) nt += Ft[i] * Ft[i];
                if (nt < nrm)
                {
                    for (int i = 0; i < 5; ++i) x[i] = xt[i];
                    accepted = true;
                    break;
                }
                stepf *= 0.5;
            }
            if (!accepted)
                break;
        }
    }

    m.Vb1 = x[0]; m.Vc1 = x[1]; m.Vb2 = x[2]; m.Vc2 = x[3]; m.Ve = x[4];
}

// --------------------------------------------------------------------

void Engine::selectModel(int model)
{
    fModel = clampd(model, 0, 1);
    if (fModel == 0)
    {
        fM.R1 = kModelStock[0]; fM.R2 = kModelStock[1];
        fM.R3 = kModelStock[2]; fM.R4 = kModelStock[3];
        fM.C4 = 1.0e-6;  fM.C5 = 1.0e-9;
    }
    else
    {
        fM.R1 = kModelAlbini[0]; fM.R2 = kModelAlbini[1];
        fM.R3 = kModelAlbini[2]; fM.R4 = kModelAlbini[3];
        fM.C4 = 2.2e-6;  fM.C5 = 1.5e-9;
    }

    gR1 = 1.0 / fM.R1; gR2 = 1.0 / fM.R2;
    gR3 = 1.0 / fM.R3; gR4 = 1.0 / fM.R4;
    gPot = 1.0 / kPotB;

    gc4 = 2.0 * fM.C4 * fSampleRate;
    gc5 = 2.0 * fM.C5 * fSampleRate;

    solveDc(fM);
}

void Engine::updateDiscrete(int model, int clip)
{
    selectModel(model);
    fModel = model;
    fClip = clampd(clip, 0, 2);
    fIsGe = (fClip == 0) ? kIsGe : 0.0;
    fIsSi = (fClip == 2) ? kIsSi : 0.0;

    // start from the DC equilibrium: no thump, exact dry at bypass
    vC1 = 0.0;
    vC2 = fM.Vb1 * -1.0;          // wiper (0 V) - base
    vC4 = fM.Vc1 - fM.Vb2;
    vC5 = fM.Vc1;
    vC6 = fM.Vc2;
    iC1 = iC2 = iC4 = iC5 = iC6 = 0.0;

    x0 = fM.Vb1; x1 = fM.Vc1; x2 = fM.Vb2; x3 = fM.Vc2;
    x4 = 0.0; x5 = 0.0;
}

// --------------------------------------------------------------------

bool Engine::solveLinear(double* A, const double* b, double* x, int n)
{
    double m[36];
    double rhs[6];
    std::memcpy(m, A, size_t(n) * size_t(n) * sizeof(double));
    std::memcpy(rhs, b, size_t(n) * sizeof(double));

    for (int col = 0; col < n; ++col)
    {
        int piv = col;
        double best = std::fabs(m[col * n + col]);
        for (int r = col + 1; r < n; ++r)
        {
            const double v = std::fabs(m[r * n + col]);
            if (v > best) { best = v; piv = r; }
        }
        if (best < 1e-300) return false;
        if (piv != col)
        {
            for (int c = 0; c < n; ++c)
                std::swap(m[col * n + c], m[piv * n + c]);
            std::swap(rhs[col], rhs[piv]);
        }
        const double d = m[col * n + col];
        for (int r = col + 1; r < n; ++r)
        {
            const double f = m[r * n + col] / d;
            if (f == 0.0) continue;
            for (int c = col; c < n; ++c)
                m[r * n + c] -= f * m[col * n + c];
            rhs[r] -= f * rhs[col];
        }
    }
    for (int r = n - 1; r >= 0; --r)
    {
        double s = rhs[r];
        for (int c = r + 1; c < n; ++c)
            s -= m[r * n + c] * x[c];
        x[r] = s / m[r * n + r];
    }
    return true;
}

// --------------------------------------------------------------------

void Engine::sampleNode(double vin, double& out)
{
    const double k   = taperA(fHarm);
    const double vs  = vin * k;
    const double Rth = std::max(50.0, kPotH * k * (1.0 - k));
    const double gs  = 1.0 / Rth;

    const double c1 = gc1 * vC1 + iC1;
    const double c2 = gc2 * vC2 + iC2;
    const double c4 = gc4 * vC4 + iC4;
    const double c5 = gc5 * vC5 + iC5;
    const double c6 = gc6 * vC6 + iC6;

    const double g0 = gs + gc1 + gc2;
    const double Gb = gc2 * (1.0 - gc2 / g0);
    const double srcb = c2 * (1.0 - gc2 / g0) - (gc2 / g0) * (gs * vs + c1);

    auto eval = [&](const double* x, double* F)
    {
        double IE1, IC1, IB1, IE2, IC2, IB2;
        double a[3], b[3], c[3], d[3], e[3], f[3];
        q1(x[0], x[1], fM.Ve, IE1, IC1, IB1, a, b, c);
        q2(x[2], x[3], fM.Ve, IE2, IC2, IB2, d, e, f);
        const double vo = x[4], vd = x[5];
        const double Id3 = fIsGe * (sexp(-vo / (kNGe * kVT)) - 1.0);
        const double Id2 = fIsGe * (sexp( vd / (kNGe * kVT)) - 1.0);
        const double Isi = fIsSi * ((sexp( vo / (2.0 * kNSi * kVT)) - 1.0)
                                  - (sexp(-vo / (2.0 * kNSi * kVT)) - 1.0));
        F[0] = (Gb + gR1) * x[0] - gR1 * x[1] - IB1 + srcb;
        F[1] = (gR1 + gR2 + gc4 + gc5) * x[1] - gR1 * x[0]
             - gc4 * x[2] - IC1 - c4 - c5;
        F[2] = (gR3 + gc4) * x[2] - gR3 * x[3] - gc4 * x[1] + IB2 + c4;
        F[3] = (gR4 + gR3 + gc6) * x[3] - gR3 * x[2] - gc6 * vo
             + IC2 - kVCC * gR4 - c6;
        F[4] = (gc6 + gPot) * vo - gc6 * x[3] + c6
             + (vo - vd) * gR5 - Id3 + Isi;
        F[5] = (vd - vo) * gR5 + Id2;
    };

    double x[6] = {x0, x1, x2, x3, x4, x5};
    double F[6];
    eval(x, F);
    double nrm = 0.0;
    for (int i = 0; i < 6; ++i) nrm += F[i] * F[i];

    for (int it = 0; it < 24 && nrm > 1e-24; ++it)
    {
        double IE1, IC1, IB1, IE2, IC2, IB2;
        double dIE1[3], dIC1[3], dIB1[3], dIE2[3], dIC2[3], dIB2[3];
        q1(x[0], x[1], fM.Ve, IE1, IC1, IB1, dIE1, dIC1, dIB1);
        q2(x[2], x[3], fM.Ve, IE2, IC2, IB2, dIE2, dIC2, dIB2);

        const double vo = x[4], vd = x[5];
        const double eD3 = sexp(-vo / (kNGe * kVT));
        const double eD2 = sexp( vd / (kNGe * kVT));
        const double eSiP = sexp( vo / (2.0 * kNSi * kVT));
        const double eSiN = sexp(-vo / (2.0 * kNSi * kVT));

        double J[36];
        std::memset(J, 0, sizeof(J));
        J[0 * 6 + 0] = (Gb + gR1) - dIB1[0];
        J[0 * 6 + 1] = -gR1 - dIB1[1];
        J[1 * 6 + 0] = -gR1 - dIC1[0];
        J[1 * 6 + 1] = (gR1 + gR2 + gc4 + gc5) - dIC1[1];
        J[1 * 6 + 2] = -gc4;
        J[2 * 6 + 1] = -gc4;
        J[2 * 6 + 2] = (gR3 + gc4) + dIB2[0];
        J[2 * 6 + 3] = -gR3 + dIB2[1];
        J[3 * 6 + 2] = -gR3 + dIC2[0];
        J[3 * 6 + 3] = (gR4 + gR3 + gc6) + dIC2[1];
        J[3 * 6 + 4] = -gc6;
        J[4 * 6 + 3] = -gc6;
        J[4 * 6 + 4] = (gc6 + gPot) + gR5
                     + fIsGe / (kNGe * kVT) * eD3
                     + fIsSi / (2.0 * kNSi * kVT) * (eSiP + eSiN);
        J[4 * 6 + 5] = -gR5;
        J[5 * 6 + 4] = -gR5;
        J[5 * 6 + 5] = gR5 + fIsGe / (kNGe * kVT) * eD2;

        double dx[6];
        for (int i = 0; i < 6; ++i) dx[i] = -F[i];
        if (!solveLinear(J, dx, dx, 6)) break;

        double step = 1.0;
        double xt[6], Ft[6], nt = 0.0;
        bool accepted = false;
        for (int ls = 0; ls < 24; ++ls)
        {
            for (int i = 0; i < 6; ++i)
                xt[i] = clampd(x[i] + step * dx[i], -200.0, 200.0);
            eval(xt, Ft);
            nt = 0.0;
            for (int i = 0; i < 6; ++i) nt += Ft[i] * Ft[i];
            if (nt < nrm) { accepted = true; break; }
            step *= 0.5;
        }
        if (!accepted)
            break;
        for (int i = 0; i < 6; ++i) x[i] = xt[i];
        nrm = nt;
        std::memcpy(F, Ft, sizeof(F));
    }

    const double vb1 = x[0], vc1 = x[1], vb2 = x[2], vc2 = x[3], vo = x[4];
    x0 = vb1; x1 = vc1; x2 = vb2; x3 = vc2; x4 = vo; x5 = x[5];

    const double w = (gs * vs + c1 + c2 + gc2 * vb1) / g0;
    const double nvC1 = w;
    const double nvC2 = w - vb1;
    const double nvC4 = vc1 - vb2;
    const double nvC5 = vc1;
    const double nvC6 = vc2 - vo;

    iC1 = gc1 * (nvC1 - vC1) - iC1;
    iC2 = gc2 * (nvC2 - vC2) - iC2;
    iC4 = gc4 * (nvC4 - vC4) - iC4;
    iC5 = gc5 * (nvC5 - vC5) - iC5;
    iC6 = gc6 * (nvC6 - vC6) - iC6;
    vC1 = nvC1; vC2 = nvC2; vC4 = nvC4; vC5 = nvC5; vC6 = nvC6;

    out = taperA(fBal) * vo;
}

// --------------------------------------------------------------------

void Engine::process(const float* in, float* out, uint32_t frames)
{
    const double smooth = 1.0 - std::exp(-1.0 / (0.02 * fSampleRate));

    for (uint32_t i = 0; i < frames; ++i)
    {
        fHarm += (fHarmTarget - fHarm) * smooth;
        fBal  += (fBalTarget  - fBal)  * smooth;

        if (fFadeState == 1)
        {
            ++fFadePos;
            fFadeGain = 1.0 - double(fFadePos) / double(fFadeLen);
            if (fFadePos >= fFadeLen)
            {
                updateDiscrete(fPendingModel, fPendingClip);
                fFadeState = 2;
                fFadePos = 0;
            }
        }
        else if (fFadeState == 2)
        {
            ++fFadePos;
            fFadeGain = double(fFadePos) / double(fFadeLen);
            if (fFadePos >= fFadeLen)
            {
                fFadeState = 0;
                fFadeGain = 1.0;
            }
        }

        double y = 0.0;
        sampleNode(double(in[i]), y);
        out[i] = float(y * fFadeGain);
    }
}

} // namespace overbrew
