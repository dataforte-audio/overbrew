/*
 * Overbrew - LV2 test harness
 *
 * Loads the plugin with the raw LV2 C API and checks the DSP against the
 * circuit: the input attenuator, the asymmetric germanium clipper, the
 * symmetric silicon pair, the lifted clipper, the Stock/Albini bias
 * difference, bypass and sample rates 44.1-192 kHz.
 *
 * Usage: ./ob_test /path/to/overbrew.lv2/overbrew_dsp.so
 *
 * Port layout (DPF): 0 in, 1 out, 2 harmonics, 3 balance, 4 model,
 * 5 clip, 6 lv2:enabled (1 = effect on).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <dlfcn.h>

#include "lv2host.h"

typedef struct _LV2_Descriptor LV2_Descriptor;
typedef void *LV2_Handle;

struct _LV2_Descriptor {
  const char *plugin_uri;
  LV2_Handle (*instantiate)(const LV2_Descriptor *, double, const char *,
                            const void *const *);
  void (*connect_port)(LV2_Handle, unsigned int, void *);
  void (*activate)(LV2_Handle);
  void (*run)(LV2_Handle, unsigned int);
  void (*deactivate)(LV2_Handle);
  void (*cleanup)(LV2_Handle);
  void *reserved;
};

enum { HARMONICS, BALANCE, MODEL, CLIP, NCTRL };
enum { STOCK = 0, ALBINI = 1 };
enum { GE = 0, OFF = 1, SI = 2 };
#define P_IN      0
#define P_OUT     1
#define P_CTRL0   2
#define P_ENABLED 6

#define BLOCK 1024

static int failures = 0;
static const LV2_Descriptor *desc;
static float ctrl[NCTRL];
static float enabled = 1.0f;
static float in[BLOCK], out[BLOCK];

static void
check(int ok, const char *msg)
{
  printf("%s: %s\n", ok ? "PASS" : "FAIL", msg);
  if (!ok)
    ++failures;
}

static void
defaults(void)
{
  ctrl[HARMONICS] = 6.5f;
  ctrl[BALANCE] = 9.0f;
  ctrl[MODEL] = ALBINI;
  ctrl[CLIP] = GE;
}

static LV2_Handle
open_plugin(double sr)
{
  LV2_Handle h = desc->instantiate(desc, sr, NULL,
                                   (const void *const *)host_get_features(BLOCK));
  if (!h)
    return NULL;
  for (int i = 0; i < NCTRL; ++i)
    desc->connect_port(h, P_CTRL0 + i, &ctrl[i]);
  enabled = 1.0f;
  desc->connect_port(h, P_ENABLED, &enabled);
  desc->connect_port(h, P_OUT, out);
  desc->connect_port(h, P_IN, in);
  desc->activate(h);
  return h;
}

static void
close_plugin(LV2_Handle h)
{
  desc->deactivate(h);
  desc->cleanup(h);
}

/* Render `total` samples of `sig` through `h` in fixed BLOCK chunks
   (pat == NULL) or in the repeating block-size pattern `pat`. A host may
   run in freewheeling/offline mode and pick any block size, so the output
   must not depend on the chunking. */
static void
render_blockpattern(LV2_Handle h, const float *sig, float *dst, int total,
                    const int *pat, int npat)
{
  int pos = 0, k = 0;
  while (pos < total) {
    int n = pat ? pat[k++ % npat] : BLOCK;
    if (n > total - pos)
      n = total - pos;
    memcpy(in, sig + pos, (size_t)n * sizeof(float));
    desc->run(h, (uint32_t)n);
    memcpy(dst + pos, out, (size_t)n * sizeof(float));
    pos += n;
  }
}

/* Run a sine of the given frequency and peak amplitude for ~0.6 s,
   return the output rms over the last block; *finite reports NaN/Inf,
   *peak / *neg are the largest positive / negative sample. */
static double
sine_rms(LV2_Handle h, double sr, double freq, double amp, int *finite,
         double *peak, double *neg)
{
  static long phase = 0;
  int nblocks = (int)(0.6 * sr / BLOCK) + 1;
  double acc = 0, mx = 0, mn = 0;
  *finite = 1;
  for (int b = 0; b < nblocks; ++b) {
    for (int i = 0; i < BLOCK; ++i, ++phase)
      in[i] = (float)(amp * sin(2.0 * M_PI * freq * phase / sr));
    desc->run(h, BLOCK);
    for (int i = 0; i < BLOCK; ++i) {
      if (!isfinite(out[i]))
        *finite = 0;
      if (out[i] > mx) mx = out[i];
      if (out[i] < mn) mn = out[i];
    }
  }
  for (int i = 0; i < BLOCK; ++i)
    acc += (double)out[i] * out[i];
  if (peak) *peak = mx;
  if (neg) *neg = mn;
  return sqrt(acc / BLOCK);
}

static double
db(double x)
{
  return 20.0 * log10(x + 1e-30);
}

/* 2nd harmonic level relative to the fundamental (dB) for a steady sine. */
static double
h2_ratio(LV2_Handle h, double sr, double f, double amp)
{
  static long phase = 0;
  const int per = (int)lround(sr / f), n = 20 * per;
  static double y[8192];
  double re1 = 0, im1 = 0, re2 = 0, im2 = 0;
  int k = 0;
  for (int b = 0; b < 64 && k < n; ++b) {
    for (int i = 0; i < BLOCK; ++i, ++phase)
      in[i] = (float)(amp * sin(2.0 * M_PI * f * phase / sr));
    desc->run(h, BLOCK);
    for (int i = 0; i < BLOCK && k < n; ++i, ++k)
      y[k] = out[i];
  }
  for (int i = 0; i < n; ++i) {
    const double p1 = 2.0 * M_PI * f * i / sr;
    re1 += y[i] * cos(p1); im1 += y[i] * sin(p1);
    re2 += y[i] * cos(2 * p1); im2 += y[i] * sin(2 * p1);
  }
  return db(hypot(re2, im2) / (hypot(re1, im1) + 1e-30));
}

int
main(int argc, char **argv)
{
  if (argc < 2) {
    fprintf(stderr, "usage: %s plugin.so\n", argv[0]);
    return 1;
  }
  void *lib = dlopen(argv[1], RTLD_NOW);
  if (!lib) {
    fprintf(stderr, "cannot dlopen %s: %s\n", argv[1], dlerror());
    return 1;
  }
  const LV2_Descriptor *(*desc_fn)(unsigned int) =
    (const LV2_Descriptor * (*)(unsigned int)) dlsym(lib, "lv2_descriptor");
  desc = desc_fn ? desc_fn(0) : NULL;
  check(desc != NULL && desc->plugin_uri != NULL, "lv2_descriptor(0)");
  if (!desc)
    return 1;
  check(desc_fn(1) == NULL, "single plugin in the library");

  const double SR = 48000;
  int fin;
  double r, r1, r2, peak, neg;

  defaults();
  LV2_Handle h = open_plugin(SR);
  check(h != NULL, "instantiate @48k");
  if (!h)
    return 1;

  /* --- startup: no thump --------------------------------------------- */
  {
    memset(in, 0, sizeof in);
    desc->run(h, BLOCK);
    double mx = 0;
    for (int i = 0; i < BLOCK; ++i)
      mx = fmax(mx, fabs(out[i]));
    check(mx < 1e-5, "startup: no thump");
  }

  /* --- silence in -> silence out ------------------------------------- */
  r = sine_rms(h, SR, 220, 0.0, &fin, NULL, NULL);
  check(fin && r < 1e-6, "silent input gives silent output");

  /* --- HARMONICS is the input attenuator ------------------------------ */
  ctrl[HARMONICS] = 0.0f;
  r = sine_rms(h, SR, 220, 0.2, &fin, NULL, NULL);
  check(fin && r < 1e-6, "HARMONICS 0 mutes (input attenuator at ground)");
  ctrl[HARMONICS] = 3.0f;
  r1 = h2_ratio(h, SR, 220, 0.2);
  ctrl[HARMONICS] = 10.0f;
  r2 = h2_ratio(h, SR, 220, 0.2);
  printf("      HARMONICS 3 -> 10: h2 %+.1f -> %+.1f dB\n", r1, r2);
  check(fin && r2 > r1 + 6.0, "HARMONICS increases the harmonic content");

  /* --- BALANCE is the output attenuator ------------------------------- */
  defaults();
  ctrl[BALANCE] = 0.0f;
  r = sine_rms(h, SR, 220, 0.2, &fin, NULL, NULL);
  check(fin && r < 1e-6, "BALANCE 0 mutes");
  ctrl[BALANCE] = 5.0f;
  r1 = sine_rms(h, SR, 220, 0.2, &fin, NULL, NULL);
  ctrl[BALANCE] = 10.0f;
  r2 = sine_rms(h, SR, 220, 0.2, &fin, NULL, NULL);
  printf("      BALANCE 10 vs 5 rms: %.4f vs %.4f\n", r2, r1);
  check(fin && r2 > 1.5 * r1, "BALANCE 10 is louder than 5");

  /* --- germanium clipper: asymmetric, strong even harmonics ----------- */
  defaults();
  ctrl[HARMONICS] = 10.0f; ctrl[BALANCE] = 10.0f;
  double r_ge = sine_rms(h, SR, 220, 0.15, &fin, &peak, &neg);
  double pk_ge = peak, mn_ge = neg;
  double h2_ge = h2_ratio(h, SR, 220, 0.15);
  printf("      Ge  rms %.3f peak %+.3f neg %+.3f h2 %+.1f dB\n",
         r_ge, pk_ge, mn_ge, h2_ge);
  check(fin && r_ge > 0.05, "germanium clipper produces signal");
  check(fin && pk_ge > 1.4 * fabs(mn_ge),
        "germanium clipper is asymmetric (one side clamps early)");
  check(fin && h2_ge > -14.0, "germanium clipper has strong even harmonics");

  /* --- silicon clipper: symmetric, harder ---------------------------- */
  ctrl[CLIP] = SI;
  double r_si = sine_rms(h, SR, 220, 0.15, &fin, &peak, &neg);
  double pk_si = peak, mn_si = neg;
  double h2_si = h2_ratio(h, SR, 220, 0.15);
  printf("      Si  rms %.3f peak %+.3f neg %+.3f h2 %+.1f dB\n",
         r_si, pk_si, mn_si, h2_si);
  check(fin && r_si > 1.5 * r_ge, "silicon pair is louder (higher clamp)");
  {
    const double asym_ge = fabs(pk_ge) / (fabs(mn_ge) + 1e-9);
    const double asym_si = fabs(pk_si) / (fabs(mn_si) + 1e-9);
    printf("      asymmetry peak/|neg|: Ge %.2f, Si %.2f\n", asym_ge, asym_si);
    check(fin && asym_ge > 1.4, "germanium peak/|neg| is strongly asymmetric");
    check(fin && asym_si < 1.25, "silicon clamps both sides more evenly");
  }
  check(fin && h2_si < h2_ge + 3.0,
        "silicon does not add dramatically more even harmonics");

  /* --- lifted clipper: much louder ----------------------------------- */
  ctrl[CLIP] = OFF;
  double r_off = sine_rms(h, SR, 220, 0.15, &fin, &peak, &neg);
  printf("      Off rms %.3f\n", r_off);
  check(fin && r_off > 1.5 * r_ge, "lifted clipper is louder than germanium");

  /* --- Stock vs Albini ------------------------------------------------ */
  defaults();
  ctrl[HARMONICS] = 8.0f; ctrl[BALANCE] = 10.0f;
  double r_alb = sine_rms(h, SR, 220, 0.15, &fin, NULL, NULL);
  double h3a = 0.0;
  ctrl[MODEL] = STOCK;
  double r_stk = sine_rms(h, SR, 220, 0.15, &fin, NULL, NULL);
  printf("      Albini rms %.4f vs Stock rms %.4f\n", r_alb, r_stk);
  check(fin && fabs(r_alb - r_stk) > 0.01 * fmax(r_alb, r_stk),
        "Stock and Albini component sets sound different");
  (void)h3a;

  /* --- bypass (lv2:enabled): click-free crossfade to exact dry -------- */
  {
    char msg[200];
    long ph = 0;
    double wetstep = 0, drystep = 0, fadestep = 0, maxdiff = 0, prev = 0;
    defaults();
    enabled = 1.0f;
    for (int b = 0; b < 48; ++b) {
      for (int i = 0; i < BLOCK; ++i, ++ph)
        in[i] = (float)(0.05 * sin(2.0 * M_PI * 220.0 * ph / SR));
      desc->run(h, BLOCK);
      for (int i = 1; i < BLOCK; ++i) {
        if (b == 47)
          wetstep = fmax(wetstep, fabs(out[i] - out[i - 1]));
        drystep = fmax(drystep, fabs(in[i] - in[i - 1]));
      }
      prev = out[BLOCK - 1];
    }
    enabled = 0.0f;
    for (int b = 0; b < 4; ++b) {
      for (int i = 0; i < BLOCK; ++i, ++ph)
        in[i] = (float)(0.05 * sin(2.0 * M_PI * 220.0 * ph / SR));
      desc->run(h, BLOCK);
      for (int i = 0; i < BLOCK; ++i) {
        if (b < 2)
          fadestep = fmax(fadestep, fabs(out[i] - prev));
        prev = out[i];
        if (b >= 2)
          maxdiff = fmax(maxdiff, fabs((double)out[i] - in[i]));
      }
    }
    snprintf(msg, sizeof msg,
             "bypass fade: max step %.5f (wet %.5f, dry %.5f): no click",
             fadestep, wetstep, drystep);
    check(fadestep <= 1.2 * fmax(wetstep, drystep), msg);
    check(maxdiff < 1e-6, "bypassed: output == input after the 10 ms fade");
    enabled = 1.0f;
    r = sine_rms(h, SR, 220, 0.05, &fin, NULL, NULL);
    check(fin && r > 0.03, "re-enabled: effect back");
  }

  /* --- long run with random control changes --------------------------- */
  {
    int stable = 1;
    srand(1);
    for (int b = 0; b < 1024 && stable; ++b) {
      if (b % 8 == 0) {
        ctrl[HARMONICS] = rand() % 1001 / 100.0f;
        ctrl[BALANCE] = rand() % 1001 / 100.0f;
        ctrl[MODEL] = rand() % 2;
        ctrl[CLIP] = rand() % 3;
      }
      for (int i = 0; i < BLOCK; ++i)
        in[i] = (rand() % 2001 / 1000.0f - 1.0f) * 0.8f;
      desc->run(h, BLOCK);
      for (int i = 0; i < BLOCK; ++i)
        if (!isfinite(out[i]) || fabsf(out[i]) > 20.0f)
          stable = 0;
    }
    check(stable, "1024 blocks noise + random controls: finite, bounded");
  }
  close_plugin(h);

  /* --- other sample rates -------------------------------------------- */
  {
    const double rates[] = { 44100, 88200, 96000, 192000 };
    for (int i = 0; i < 4; ++i) {
      char msg[160];
      defaults();
      LV2_Handle h2 = open_plugin(rates[i]);
      double pk, mn;
      r = h2 ? sine_rms(h2, rates[i], 220, 0.15, &fin, &pk, &mn) : -99;
      snprintf(msg, sizeof msg, "@%.0f Hz: finite, signal present (rms %.3f)",
               rates[i], r);
      check(h2 && fin && r > 0.02 && r < 5.0, msg);
      if (h2)
        close_plugin(h2);
    }
  }

  /* ---- freewheeling: block size must not change the output ----------- */
  {
    static float sig[4096], fixed[4096], patched[4096];
    const int pat[] = { 1, 3, 7, 33, 2, BLOCK - 1, 5, BLOCK / 2 };
    char msg[160];
    for (int i = 0; i < 4096; ++i)
      sig[i] = (i == 0) ? 0.5f : (i == 700) ? -0.25f : 0.0f;
    defaults();
    LV2_Handle ha = open_plugin(48000.0);
    render_blockpattern(ha, sig, fixed, 4096, NULL, 0);
    close_plugin(ha);
    defaults();
    LV2_Handle hb = open_plugin(48000.0);
    render_blockpattern(hb, sig, patched, 4096, pat,
                        (int)(sizeof pat / sizeof pat[0]));
    close_plugin(hb);
    double maxdiff = 0.0;
    for (int i = 0; i < 4096; ++i) {
      double d = fabs(fixed[i] - patched[i]);
      if (d > maxdiff)
        maxdiff = d;
    }
    snprintf(msg, sizeof msg,
             "block size 1..%d does not change the output (maxdiff %.1e)",
             BLOCK, maxdiff);
    check(ha && hb && maxdiff < 1e-6, msg);
  }

  dlclose(lib);
  printf("\n%s (%d failure%s)\n", failures ? "TESTS FAILED" : "ALL TESTS PASSED",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
