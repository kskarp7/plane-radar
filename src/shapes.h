// Top-down aircraft silhouettes drawn from simple polygons, rotated to the plane's heading.
// Coordinates: nose at y=-1, tail at y=+1, wingtips near x=+/-1. Right side only; left is mirrored.
#pragma once
#include <TFT_eSPI.h>
#include "aircraft.h"

struct ShapeCtx { TFT_eSPI* g; int cx, cy; float s, c, sn; };

static void polyFill(const ShapeCtx& k, const float* p, int n, bool mirror, uint16_t col) {
  int16_t X[10], Y[10];
  for (int i = 0; i < n; i++) {
    float x = mirror ? -p[2 * i] : p[2 * i], y = p[2 * i + 1];
    X[i] = k.cx + lroundf(k.s * (x * k.c - y * k.sn));
    Y[i] = k.cy + lroundf(k.s * (x * k.sn + y * k.c));
  }
  for (int i = 1; i < n - 1; i++) k.g->fillTriangle(X[0], Y[0], X[i], Y[i], X[i + 1], Y[i + 1], col);
}
static void pair(const ShapeCtx& k, const float* p, int n, uint16_t col) {
  polyFill(k, p, n, false, col);
  polyFill(k, p, n, true, col);
}

// --- shape parts ---
static const float FUS_N[] = {0,-1, 0.08,-0.82, 0.08,0.78, 0.03,1.0, -0.03,1.0, -0.08,0.78, -0.08,-0.82};
static const float FUS_W[] = {0,-1, 0.11,-0.8, 0.11,0.76, 0.04,1.0, -0.04,1.0, -0.11,0.76, -0.11,-0.8};
static const float FUS_S[] = {0,-1, 0.07,-0.84, 0.07,0.8, 0.03,1.0, -0.03,1.0, -0.07,0.8, -0.07,-0.84};
static const float WING_SW[] = {0.07,-0.18, 0.95,0.22, 0.95,0.31, 0.07,0.16};
static const float WING_WIDE[] = {0.09,-0.22, 1.0,0.24, 1.0,0.33, 0.09,0.16};
static const float TAIL_SW[] = {0.03,0.70, 0.36,0.90, 0.36,0.98, 0.03,0.90};
static const float ENG_N[] = {0.27,-0.14, 0.37,-0.14, 0.37,0.06, 0.27,0.06};
static const float ENG_W[] = {0.26,-0.17, 0.40,-0.17, 0.40,0.07, 0.26,0.07};
static const float ENG_Q1[] = {0.25,-0.15, 0.34,-0.15, 0.34,0.04, 0.25,0.04};
static const float ENG_Q2[] = {0.56,0.0, 0.65,0.0, 0.65,0.18, 0.56,0.18};
static const float WING_RJ[] = {0.06,-0.06, 0.86,0.18, 0.86,0.26, 0.06,0.17};
static const float ENG_RJ[] = {0.08,0.42, 0.18,0.42, 0.18,0.66, 0.08,0.66};
static const float TAIL_T[] = {0.02,0.80, 0.34,0.91, 0.34,0.99, 0.02,0.95};
static const float WING_ST[] = {0.07,-0.12, 0.98,-0.08, 0.98,0.05, 0.07,0.08};
static const float NAC_TP[] = {0.27,-0.38, 0.37,-0.38, 0.37,0.14, 0.27,0.14};
static const float PROP_TP[] = {0.12,-0.43, 0.52,-0.43, 0.52,-0.39, 0.12,-0.39};
static const float TAIL_ST[] = {0.03,0.78, 0.38,0.82, 0.38,0.94, 0.03,0.96};
static const float FUS_P[] = {0,-0.9, 0.1,-0.8, 0.09,0.2, 0.04,1.0, -0.04,1.0, -0.09,0.2, -0.1,-0.8};
static const float WING_P[] = {0.08,-0.45, 1.0,-0.43, 1.0,-0.26, 0.08,-0.24};
static const float PROP_P[] = {-0.34,-0.98, 0.34,-0.98, 0.34,-0.93, -0.34,-0.93};
static const float HELI_BODY[] = {0,-0.55, 0.16,-0.42, 0.18,-0.05, 0.1,0.2, -0.1,0.2, -0.18,-0.05, -0.16,-0.42};
static const float HELI_BOOM[] = {0.03,0.15, 0.03,0.95, -0.03,0.95, -0.03,0.15};
static const float HELI_TR[] = {0.03,0.80, 0.16,0.80, 0.16,0.97, 0.03,0.97};
static const float BLADE_A[] = {-0.62,-0.62, -0.58,-0.66, 0.62,0.58, 0.58,0.62};
static const float BLADE_B[] = {0.62,-0.62, 0.58,-0.66, -0.62,0.58, -0.58,0.62};
static const float FUS_F[] = {0,-1, 0.07,-0.7, 0.08,0.9, -0.08,0.9, -0.07,-0.7};
static const float WING_F[] = {0.06,-0.2, 0.7,0.42, 0.7,0.55, 0.06,0.55};
static const float TAIL_F[] = {0.05,0.65, 0.33,0.9, 0.33,1.0, 0.05,1.0};

#define N(a) (int)(sizeof(a) / sizeof(float) / 2)

// Draw a silhouette centered at (cx,cy), size s pixels (half-length), heading in degrees (0 = north/up).
static void drawShape(TFT_eSPI& g, int cx, int cy, float s, Shape sh, float headingDeg, uint16_t body, uint16_t detail) {
  float a = headingDeg * DEG_TO_RAD;
  ShapeCtx k{&g, cx, cy, s, cosf(a), sinf(a)};
  switch (sh) {
    case SH_WIDE:
      pair(k, WING_WIDE, N(WING_WIDE), body); pair(k, TAIL_SW, N(TAIL_SW), body);
      polyFill(k, FUS_W, N(FUS_W), false, body); pair(k, ENG_W, N(ENG_W), detail); break;
    case SH_QUAD:
      pair(k, WING_WIDE, N(WING_WIDE), body); pair(k, TAIL_SW, N(TAIL_SW), body);
      polyFill(k, FUS_W, N(FUS_W), false, body); pair(k, ENG_Q1, N(ENG_Q1), detail); pair(k, ENG_Q2, N(ENG_Q2), detail); break;
    case SH_REARJET:
      pair(k, WING_RJ, N(WING_RJ), body); pair(k, TAIL_T, N(TAIL_T), body);
      polyFill(k, FUS_S, N(FUS_S), false, body); pair(k, ENG_RJ, N(ENG_RJ), detail); break;
    case SH_TPROP:
      pair(k, WING_ST, N(WING_ST), body); pair(k, TAIL_ST, N(TAIL_ST), body);
      polyFill(k, FUS_N, N(FUS_N), false, body); pair(k, NAC_TP, N(NAC_TP), detail); pair(k, PROP_TP, N(PROP_TP), body); break;
    case SH_PISTON:
      pair(k, WING_P, N(WING_P), body); pair(k, TAIL_ST, N(TAIL_ST), body);
      polyFill(k, FUS_P, N(FUS_P), false, body); polyFill(k, PROP_P, N(PROP_P), false, detail); break;
    case SH_HELI:
      g.drawCircle(cx, cy, lroundf(s * 0.86f), detail);
      polyFill(k, HELI_BOOM, N(HELI_BOOM), false, body); polyFill(k, HELI_TR, N(HELI_TR), false, body);
      polyFill(k, HELI_BODY, N(HELI_BODY), false, body);
      polyFill(k, BLADE_A, N(BLADE_A), false, detail); polyFill(k, BLADE_B, N(BLADE_B), false, detail); break;
    case SH_FIGHTER:
      pair(k, WING_F, N(WING_F), body); pair(k, TAIL_F, N(TAIL_F), body);
      polyFill(k, FUS_F, N(FUS_F), false, body); break;
    default:  // SH_NARROW
      pair(k, WING_SW, N(WING_SW), body); pair(k, TAIL_SW, N(TAIL_SW), body);
      polyFill(k, FUS_N, N(FUS_N), false, body); pair(k, ENG_N, N(ENG_N), detail); break;
  }
}
#undef N
