// More calm effects: gentle nature scenes, slow patterns, and a breathing guide.
// Included from MatrixPanel.ino after stories.h.

// Gamma-corrects the whole frame, for deeper, richer colours on the LEDs.
void gammaAll() {
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) fb[y][x] = Adafruit_NeoPixel::gamma32(fb[y][x]);
}
inline float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
inline float smooth01(float v) {
  v = clamp01(v);
  return v * v * (3 - 2 * v);
}

// ============================================================================
// Nature scenes
// ============================================================================

inline float sqf(float v) { return v * v; }
// Blends colour c over the pixel by amount a (0..1).
inline void blendPx(int x, int y, uint32_t c, float a) {
  if (x >= 0 && y >= 0 && x < W && y < H && a > 0) fb[y][x] = lerpColor(fb[y][x], c, a);
}
inline void blendPxU(int x, int y, uint32_t c, float a) {
  int n = S;
  for (int j = 0; j < n; j++)
    for (int i = 0; i < n; i++) blendPx(x * n + i, y * n + j, c, a);
}
// Adds a soft round glow of colour c that fades out at radius r (in 16ths).
void softGlow(float gx, float gy, float r, uint32_t c, float k = 1) {
  for (int y = floorf(nx(gy - r)); y <= ceilf(nx(gy + r)); y++)
    for (int x = floorf(nx(gx - r)); x <= ceilf(nx(gx + r)); x++) {
      float e = clamp01(1 - sqrtf(sqf(cx(x) - gx) + sqf(cx(y) - gy)) / r);
      e = clamp01(e * e * k);
      if (e > 0.004f) fbAdd(x, y, scale(c, 255 * e, 255 * e, 255 * e));
    }
}
// A tapered stroke from (ax, ay) to (bx, by), radius ra..rb, in 16ths,
// with soft edges; for branches, limbs and other drawn lines.
void capsule(float ax, float ay, float bx, float by, float ra, float rb, uint32_t c, float a = 1) {
  float r = max(ra, rb);
  int x0 = floorf((min(ax, bx) - r) * S), x1 = ceilf((max(ax, bx) + r) * S);
  int y0 = floorf((min(ay, by) - r) * S), y1 = ceilf((max(ay, by) + r) * S);
  float dx = bx - ax, dy = by - ay, L = dx * dx + dy * dy + 1e-6f;
  for (int y = max(0, y0); y <= min(H - 1, y1); y++)
    for (int x = max(0, x0); x <= min(W - 1, x1); x++) {
      float px = (x + 0.5f) * SK - ax, py = (y + 0.5f) * SK - ay;
      float h = clamp01((px * dx + py * dy) / L);
      float d = sqrtf(sqf(px - dx * h) + sqf(py - dy * h)) - lerpf(ra, rb, h);
      float cov = clamp01(0.5f - d * S);
      if (cov > 0) blendPx(x, y, c, cov * a);
    }
}
// A candle flame: a teardrop with a round bottom and a pointed, swaying tip,
// a blue base, an orange skin and a white-hot heart. In 16ths (index
// coords, like cx()); base is the bottom, hgt the height, rad the widest
// half-width, sway how far the tip leans, k the brightness.
void drawFlame(float fx, float base, float hgt, float rad, float sway, float k, float t) {
  int x0 = max(0, (int)floorf(nx(fx - rad - fabsf(sway) - 0.5f))), x1 = min(W - 1, (int)ceilf(nx(fx + rad + fabsf(sway) + 0.5f)));
  int y0 = max(0, (int)floorf(nx(base - hgt - 0.3f))), y1 = min(H - 1, (int)ceilf(nx(base + 0.3f)));
  const float o[2] = {-0.25f, 0.25f};
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      float cov = 0, r = 0, g = 0, b = 0;
      for (int j = 0; j < 2; j++)
        for (int i = 0; i < 2; i++) {
          float u = cx(x) + o[i] * SK, v = cx(y) + o[j] * SK, h = (base - v) / hgt;
          if (h < 0 || h > 1) continue;
          float mid = fx + sway * h * h + 0.12f * rad * h * fsin(t * 11 + h * 5);
          float w = h < 0.28f ? rad * sqrtf(clamp01(1 - sqf((0.28f - h) / 0.28f)))
                              : rad * (1 - sqf((h - 0.28f) / 0.72f) * (3 - 2 * (h - 0.28f) / 0.72f));
          float n = fabsf(u - mid) / max(w, 0.01f);
          if (n >= 1) continue;
          float heat = (1 - n * n) * (1 - 0.75f * h);
          uint32_t c = heat < 0.3f ? lerpColor(0xB01400, 0xFF5A08, heat / 0.3f)
                       : heat < 0.6f ? lerpColor(0xFF5A08, 0xFFB030, (heat - 0.3f) / 0.3f)
                                     : lerpColor(0xFFB030, 0xFFF6D8, (heat - 0.6f) / 0.4f);
          if (h < 0.2f && n > 0.5f) c = lerpColor(c, 0x1830C0, clamp01((0.2f - h) / 0.12f) * clamp01((n - 0.5f) * 3) * 0.8f);
          cov += 0.25f, r += (c >> 16 & 255) * 0.25f, g += (c >> 8 & 255) * 0.25f, b += (c & 255) * 0.25f;
        }
      if (cov > 0) blendPx(x, y, rgb(r / cov, g / cov, b / cov), cov * k);
    }
}
inline float triSide(float px, float py, float ax, float ay, float bx, float by) {
  return (px - bx) * (ay - by) - (ax - bx) * (py - by);
}
inline bool inTri(float px, float py, float ax, float ay, float bx, float by, float cx_, float cy_) {
  float d1 = triSide(px, py, ax, ay, bx, by), d2 = triSide(px, py, bx, by, cx_, cy_), d3 = triSide(px, py, cx_, cy_, ax, ay);
  return !((d1 < 0 || d2 < 0 || d3 < 0) && (d1 > 0 || d2 > 0 || d3 > 0));
}
// Smooth value noise, roughly 0..1.
float vnoise(float x, float y) {
  int ix = floorf(x), iy = floorf(y);
  float fx = x - ix, fy = y - iy;
  fx = fx * fx * (3 - 2 * fx), fy = fy * fy * (3 - 2 * fy);
  auto h = [](int a, int b) { return fwHash((uint32_t)(a * 7919 + b * 104729 + 1013)); };
  return lerpf(lerpf(h(ix, iy), h(ix + 1, iy), fx), lerpf(h(ix, iy + 1), h(ix + 1, iy + 1), fx), fy);
}

// ---- Fireflies: soft lights drifting and blinking over a meadow at dusk ---
void fxFireflies() {
  float t = tsec;
  // Deep blue dusk sky, a few stars and a low moon.
  skyGradient(0x0A1448, 0x2A4C8C, 11);
  for (int i = 0; i < 7; i++) {
    int sx = fwHash(i * 5 + 600) * 16, sy = fwHash(i * 5 + 601) * 5;
    float tw = 0.5f + 0.5f * fsin(t * (0.8f + fwHash(i + 610)) + i * 2);
    fbAdd(sx * S, sy * S, scale(0x9098C0, 150 * tw, 150 * tw, 150 * tw));
  }
  softGlow(12.5f, 2.5f, 3.5f, 0x403C30);
  if (S > 1) {
    // A round moon: soft-edged disc about 7 px across, measured with 4x4
    // samples per pixel, a little darker toward the lower left.
    const float moonX = 12.5f * 2, moonY = 2.6f * 2, moonR = 3.4f;
    for (int y = (int)(moonY - moonR) - 1; y <= (int)(moonY + moonR) + 1; y++)
      for (int x = (int)(moonX - moonR) - 1; x <= (int)(moonX + moonR) + 1; x++) {
        if (x < 0 || y < 0 || x >= W || y >= H) continue;
        int in = 0;
        for (int j = 0; j < 4; j++)
          for (int i = 0; i < 4; i++) {
            float dx = x + (i + 0.5f) / 4 - moonX, dy = y + (j + 0.5f) / 4 - moonY;
            in += dx * dx + dy * dy < moonR * moonR;
          }
        if (!in) continue;
        float sx = x + 0.5f - moonX, sy = y + 0.5f - moonY;
        float shade = clamp01((sy - sx) / (moonR * 2.2f) + 0.25f);
        uint32_t c = lerpColor(0xFFF6D8, 0xC8BC98, shade);
        if (fwHash(x * 37 + y * 11 + 660) > 0.82f) c = lerpColor(c, 0xA8A080, 0.5f);  // faint seas
        blendPx(x, y, c, in / 16.0f);
      }
  } else {
    disc(12.5f, 2.5f, 1.2f, 0xF0E8C0);
  }
  // Tree line: pines and rounded trees, black against the sky.
  static const float PINE[][3] = {{1, 3, 2.2f}, {4.5f, 5, 1.8f}, {9, 4, 2.4f}, {14.5f, 2.5f, 2.2f}};
  for (int x = 0; x < W; x++) {
    float X = cx(x), top = 8 + (int)(fwHash((int)(x * SK) + 640) * 1.6f);
    for (auto &p : PINE) {
      float w = fabsf(X - p[0]);
      if (w < p[2]) top = min(top, S > 1 ? p[1] + w / p[2] * (8 - p[1]) : ceilf(p[1] + w / p[2] * (8 - p[1])));
    }
    for (int y = 0; y < 12 * S; y++) blendPx(x, y, 0x020604, covAt(y, top));
  }
  // The meadow, with grass tips swaying against the trees.
  for (int y = 11 * S; y < H; y++)
    for (int x = 0; x < W; x++) fb[y][x] = lerpColor(0x184620, 0x22582A, (cx(y) - 11) / 4.0f);
  int n = S;
  for (int x = 0; x < W; x++) {
    float sw = fsin(t * 0.9f + cx(x) * 0.7f);
    for (int j = 0; j < n; j++) {
      if (fwHash(x * 3 + 650) > 0.35f && j < n - (x & 1) * (n > 1)) setPx(x + (sw > 0.6f), 11 * n - 1 - j, 0x164020);
      if (fwHash(x * 3 + 651) > 0.65f) setPx(x, 10 * n - 1 - j, 0x12381A);
    }
  }
  // Every half minute a wave of light ripples through them all together.
  float wave = pmod(t, 32);
  for (int i = 0; i < 18; i++) {
    float a = fwHash(i * 11 + 1), b = fwHash(i * 11 + 2), c = fwHash(i * 11 + 3);
    bool far = i >= 13;  // a few far off, among the trees
    float x = 8 + 7 * fsin(t * (0.05f + 0.05f * a) + a * 20) + 1.2f * fsin(t * 0.37f + b * 9);
    float y = far ? 7.5f + 1.5f * fsin(t * 0.08f + b * 20)
                  : 10 + 3.5f * fsin(t * (0.04f + 0.05f * b) + b * 20) + 0.9f * fsin(t * 0.29f + c * 9);
    // A quick brightening, a slow fade, then a rest, each on its own rhythm.
    float period = 3.5f + 4 * c, ph = pmod(t + a * 17, period);
    float glow = ph < 0.25f ? smooth01(ph / 0.25f) : 1 - smooth01((ph - 0.25f) / 1.35f);
    if (wave < 4) glow = max(glow, expf(-sqf((wave * 5.5f - 1 - x) / 1.8f)));
    if (glow <= 0.02f) continue;
    if (far) glow *= 0.5f;
    softGlow(x, y, far ? 1.6f : 2.6f, 0xD03800, glow * 1.5f);
    addAAU(x, y, scale(0xFF9A38, 255 * glow, 255 * glow, 255 * glow));
    if (!far && y > 10) softGlow(x, y + 1.5f, 2.2f, 0x581800, glow);  // lighting the grass below
  }
  gammaAll();
}

// ---- Koi Pond: koi gliding under lily pads, with the odd ripple ----------
// Distance from (px, py) to a fish's spine, and how far along it (0 head, 1 tail).
void nearSeg(const float *X, const float *Y, int n, float px, float py, float &d, float &s) {
  d = 99, s = 0;
  for (int i = 0; i < n - 1; i++) {
    float ex = X[i + 1] - X[i], ey = Y[i + 1] - Y[i], l2 = ex * ex + ey * ey + 1e-4f;
    float u = clamp01(((px - X[i]) * ex + (py - Y[i]) * ey) / l2);
    float dd = sqrtf(sqf(px - X[i] - ex * u) + sqf(py - Y[i] - ey * u));
    if (dd < d) d = dd, s = (i + u) / (n - 1);
  }
}
void fxKoi() {
  float t = tsec;
  // Green-blue water, darker at the edges, with slow light patterns.
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float X = cx(x), Y = cx(y);
      float s = fsin(X * 0.5f + t * 0.4f + fsin(Y * 0.4f + t * 0.3f)) * fsin(Y * 0.45f - t * 0.35f);
      float edge = clamp01((fabsf(X - 7.5f) + fabsf(Y - 7.5f) - 6) / 7);
      fb[y][x] = lerpColor(lerpColor(0x146A74, 0x208A90, 0.5f + 0.45f * s), 0x0C4654, edge);
    }
  // Three koi on slow looping paths. Each spine is traced back along the
  // path, one point every 0.8 pixels, with a swish towards the tail.
  const int N = 6;
  float SX[3][N], SY[3][N];
  for (int f = 0; f < 3; f++) {
    float w1 = 0.11f + f * 0.025f, w2 = 0.16f + f * 0.02f, p = f * 2.1f;
    auto pos = [&](float tt, float &x, float &y) {
      x = 8 + 6.5f * fsin(tt * w1 + p) + 0.6f * fsin(tt * 0.5f + f), y = 8 + 6.5f * fsin(tt * w2 + p * 1.7f);
    };
    float tt = t, px = 0, py = 0;
    pos(t, SX[f][0], SY[f][0]);
    for (int k = 1; k < N; k++) {
      for (int i = 0; i < 60; i++) {
        tt -= 0.05f;
        pos(tt, px, py);
        if (sqf(px - SX[f][k - 1]) + sqf(py - SY[f][k - 1]) >= 0.56f) break;
      }
      SX[f][k] = px, SY[f][k] = py;
    }
    for (int k = 1; k < N; k++) {
      float ex = SX[f][k] - SX[f][k - 1], ey = SY[f][k] - SY[f][k - 1], l = sqrtf(ex * ex + ey * ey) + 1e-3f;
      float sw = fsin(t * 4.5f + f * 2 - k * 0.9f) * 0.09f * k;
      SX[f][k] += -ey / l * sw, SY[f][k] += ex / l * sw;
    }
  }
  auto halfW = [](float s) { return s < 0.2f ? 0.95f + s * 1.75f : max(0.2f, 1.3f - (s - 0.2f) * 1.4f); };
  // Their shadows on the pond floor first.
  for (int f = 0; f < 3; f++) {
    float lx = 99, hx = -99, ly = 99, hy = -99;  // only look near the fish
    for (int k = 0; k < N; k++) lx = min(lx, SX[f][k]), hx = max(hx, SX[f][k]), ly = min(ly, SY[f][k]), hy = max(hy, SY[f][k]);
    for (int y = max(0, (int)nx(ly - 1)); y <= min(H - 1, (int)nx(hy + 4)); y++)
      for (int x = max(0, (int)nx(lx - 1)); x <= min(W - 1, (int)nx(hx + 3.5f)); x++) {
        float d, s;
        nearSeg(SX[f], SY[f], N, cx(x) - 1, cx(y) - 1.4f, d, s);
        blendPx(x, y, 0x06303C, clamp01((halfW(s) - d) * S + 0.5f) * 0.4f);
      }
  }
  static const uint32_t BODY[3] = {0xFFF4EC, 0xFF6A10, 0xFFD848};
  static const uint32_t MARK[3] = {0xF02010, 0xFFB050, 0xFFF4C0};
  for (int f = 0; f < 3; f++) {
    float ex = SX[f][N - 1] - SX[f][N - 2], ey = SY[f][N - 1] - SY[f][N - 2], l = sqrtf(ex * ex + ey * ey) + 1e-3f;
    ex /= l, ey /= l;
    // The tail fin fans out behind, flicking from side to side.
    float flick = fsin(t * 4.5f + f * 2 - 6.5f) * 0.5f;
    for (int side = -1; side <= 1; side += 2) {
      float tx = SX[f][N - 1] + ex * 1.3f - ey * (side * 0.9f + flick), ty = SY[f][N - 1] + ey * 1.3f + ex * (side * 0.9f + flick);
      for (float q = 0.3f; q <= 1; q += 0.35f * SK)
        blendPx(roundf(nx(lerpf(SX[f][N - 1], tx, q))), roundf(nx(lerpf(SY[f][N - 1], ty, q))), scale(BODY[f], 200, 200, 200), 0.55f);
    }
    // Little side fins near the head.
    float hx = SX[f][1] - SX[f][0], hy = SY[f][1] - SY[f][0], hl = sqrtf(hx * hx + hy * hy) + 1e-3f;
    float fin = 1.5f + 0.25f * fsin(t * 3 + f);
    for (int side = -1; side <= 1; side += 2)
      for (float q = 1 - 0.5f * (S - 1); q <= 1; q += 0.5f)  // a longer fin on the big canvas
        blendPx(roundf(nx(SX[f][1] - hy / hl * fin * side * q)), roundf(nx(SY[f][1] + hx / hl * fin * side * q)), BODY[f], 0.45f);
    // The body: rounded, widest behind the head, tapering to the tail.
    int x0 = 99, x1 = -99, y0 = 99, y1 = -99;
    for (int k = 0; k < N; k++)
      x0 = min(x0, (int)SX[f][k] - 2), x1 = max(x1, (int)SX[f][k] + 2), y0 = min(y0, (int)SY[f][k] - 2), y1 = max(y1, (int)SY[f][k] + 2);
    for (int y = max(0, (int)(y0 * S)); y <= min(H - 1, (int)((y1 + 1) * S)); y++)
      for (int x = max(0, (int)(x0 * S)); x <= min(W - 1, (int)((x1 + 1) * S)); x++) {
        float d, s;
        nearSeg(SX[f], SY[f], N, cx(x), cx(y), d, s);
        float w = halfW(s), a = clamp01((w - d) * S + 0.5f);
        if (a <= 0) continue;
        uint32_t c = BODY[f];
        if (f == 0 && (s < 0.12f || fsin(s * 12 + 1.3f) > 0.35f)) c = MARK[0];  // red patches
        if (f == 1 && d < 0.45f) c = MARK[1];                                        // a pale stripe
        if (f == 2) c = lerpColor(c, MARK[2], 0.5f + 0.5f * fsin(t * 2 + s * 7));    // a golden sheen
        c = lerpColor(c, scale(c, 175, 175, 185), clamp01(d / max(0.3f, w)) * 0.6f);
        blendPx(x, y, c, a * 0.95f);
      }
  }
  // Lily pads, each with its notch, and a pink flower.
  static const float PAD[3][4] = {{3, 3, 2.3f, 0.3f}, {12.5f, 11.5f, 2.7f, 2.4f}, {13, 3.5f, 1.7f, 4}};
  for (int i = 0; i < 3; i++) {
    float px = PAD[i][0] + 0.25f * fsin(t * 0.2f + i), py = PAD[i][1] + 0.25f * fcos(t * 0.17f + i * 2), R = PAD[i][2];
    for (int y = floorf(nx(py - R - 1)); y <= ceilf(nx(py + R + 1)); y++)
      for (int x = floorf(nx(px - R - 1)); x <= ceilf(nx(px + R + 1)); x++) {
        float dx = cx(x) - px, dy = cx(y) - py, d = sqrtf(dx * dx + dy * dy);
        float da = fabsf(pmod(atan2f(dy, dx) - PAD[i][3] + PI, 2 * PI) - PI);
        float a = clamp01((R - d) * S + 0.5f) * clamp01((da - 0.3f) * 4 * S + (d < 0.6f));
        if (a <= 0) continue;
        uint32_t c = lerpColor(0x3A9A2C, 0x206A1C, d / R);
        if (fabsf(fmodf(atan2f(dy, dx) + 7, 1.2f) - 0.6f) < 0.12f && d > 0.8f) c = lerpColor(c, 0x58B040, 0.5f);  // veins
        blendPx(x, y, c, a);
      }
  }
  if (S > 1) {  // the big canvas gets a proper flower: pointed petals round a gold heart
    for (int k = 0; k < 8; k++) {
      float a = k * PI / 4 + 0.3f, L = k & 1 ? 1.6f : 2.1f;
      for (float q = 0.3f; q <= L; q += 0.25f)
        blendPx(roundf(nx(12.6f + fcos(a) * q)), roundf(nx(11.6f + fsin(a) * q)), lerpColor(0xFFC8E0, 0xFF5098, q / L), 0.9f);
    }
    softGlow(12.6f, 11.6f, 0.9f, 0xFFD040, 1.5f);
  } else {
    setPx(12, 11, 0xFF88B8), setPx(13, 11, 0xFFB0D0), setPx(12, 12, 0xFF70A8), setPx(13, 12, 0xFF88B8);
    setPx(12, 10, 0xFFC0DC), setPx(11, 11, 0xFFA0C8), setPx(14, 12, 0xFF90C0), setPx(13, 13, 0xFF80B0);
    blendPx(12, 11, 0xFFE060, 0.6f), blendPx(13, 12, 0xFFE060, 0.3f);
  }
  // Now and then a koi noses the surface and sends out a ring.
  float rp = pmod(t, 7) / 7;
  int n = (int)(t / 7), rf = n % 3;
  float rr = rp * 4.5f, rk = (1 - rp) * (1 - rp);
  static float rx, ry;
  static int lastN = -1;
  if (n != lastN) lastN = n, rx = SX[rf][0], ry = SY[rf][0];
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float d = sqrtf(sqf(cx(x) - rx) + sqf(cx(y) - ry));
      float e = clamp01(1 - fabsf(d - rr) * 1.4f) + 0.5f * clamp01(1 - fabsf(d - rr * 0.6f) * 1.6f);
      if (e > 0) fbAdd(x, y, scale(0x507070, 255 * e * rk, 255 * e * rk, 255 * e * rk));
    }
  // A few glints of sky on the water.
  for (int i = 0; i < 3; i++) {
    float g = fsin(t * (0.9f + i * 0.3f) + i * 2);
    if (g > 0.85f) fbAdd(fwHash(i + (int)(t / 7) * 3 + 900) * W, fwHash(i + 950 + (int)(t / 7)) * H, scale(0xFFFFFF, (g - 0.85f) * 900, (g - 0.85f) * 900, (g - 0.85f) * 900));
  }
  gammaAll();
}

// ---- Falling Leaves: leaves (or spring blossom) drifting down -------------
struct Leaf { float x, y, v, ph, sw; uint8_t c; };
Leaf leaves[12];
void fxLeaves() {
  float dt = sdt(), t = tsec;
  // Autumn for a while, then spring blossom, and round again.
  float season = pmod(t / 40, 2), spring = smooth01((season > 1 ? 2 - season : season) * 4 - 1.5f);
  static const uint32_t AUT[4] = {0xD02010, 0xF06010, 0xF0B020, 0xA03008};
  static const uint32_t SPR[4] = {0xFFA0C0, 0xFFD0E0, 0xFF80A8, 0xFFFFFF};
  skyGradient(lerpColor(0x182040, 0x2060B0, spring), lerpColor(0x804838, 0x90C8F0, spring), 15);
  if (fxFresh)
    for (auto &l : leaves) l = {rnd(0, PW), rnd(-16, 15), rnd(1.2f, 2.2f), rnd(0, 6.28f), rnd(1, 2.2f), (uint8_t)random(4)};
  // A branch across the top.
  if (S > 1) {  // a smooth, tapering branch with twigs and little leaves
    for (int x = 0; x < 11 * S; x++) {
      float X = cx(x), by = 1.4f + X / 4, th = 0.55f - X * 0.03f;
      for (int y = 0; y < 6 * S; y++) blendPx(x, y, 0x2A1808, clamp01((th - fabsf(cx(y) - by)) * S + 0.5f));
    }
    for (int k = 0; k < 5; k++) {
      float bx = 1 + k * 2, by = 1.4f + bx / 4;
      uint32_t lc = lerpColor(AUT[(k * 2) % 4], SPR[(k * 2) % 4], spring);
      softGlow(bx + 0.4f, by + 0.9f, 0.9f, lc, 2.2f);
      addAAU(bx + 0.4f, by + 0.9f, lc);
    }
  } else {
    for (int x = 0; x < 11; x++) setPx(x, 1 + x / 4, 0x2A1808);
    for (int x = 0; x < 10; x += 2) setPx(x + 1, 2 + x / 4, lerpColor(AUT[x % 4], SPR[x % 4], spring));
  }
  for (int x = 0; x < W; x++) setPxU(x * SK, 15, lerpColor(0x3A2010, 0x2A6020, spring));
  for (auto &l : leaves) {
    l.y += l.v * dt, l.ph += dt * 1.6f;
    if (l.y > 16) l = {rnd(-2, 12), rnd(-4, 0), rnd(1.2f, 2.2f), rnd(0, 6.28f), rnd(1, 2.2f), (uint8_t)random(4)};
    float x = l.x + l.sw * fsin(l.ph), tilt = fcos(l.ph);
    uint32_t c = lerpColor(AUT[l.c], SPR[l.c], spring);
    // A leaf is two pixels, tipping as it swings; blossom is a single petal.
    addAAU(x, l.y, c);
    if (S > 1) addAAU(x + tilt * 0.45f, l.y + 0.3f, c);  // a fuller leaf on the big canvas
    if (spring < 0.5f) addAAU(x + (tilt > 0 ? 0.8f : -0.8f), l.y - 0.5f * fabsf(tilt), scale(c, 170, 170, 170));
  }
  gammaAll();
}

// ---- Candle: a single flame flickering, its glow warming the room -------
void fxCandle() {
  float t = tsec;
  // Now and then a draught makes the flame dance for a moment; afterwards a
  // thin curl of smoke drifts up.
  int gn = (int)(t / 14);
  float gp = pmod(t, 14);
  bool gusty = fwHash(gn + 700) > 0.35f;
  float gust = gusty ? fsin(PI * clamp01((gp - 6) / 2.5f)) : 0;
  float fl = 0.9f + 0.05f * fsin(t * 7.3f) + 0.03f * fsin(t * 13.1f) + 0.03f * fsin(t * 3.1f) - gust * 0.18f * (0.5f + 0.5f * fsin(t * 23));
  float sway = 0.22f * fsin(t * 1.3f) + 0.1f * fsin(t * 3.7f) + gust * 1.0f * fsin(t * 5.3f);
  float fx = 7.5f, base = 9.6f, hgt = 6.4f * fl;
  // A dark room, warmed by the glow.
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float d = sqrtf(sqf(cx(x) - fx - sway * 0.4f) + sqf((cx(y) - 7) * 1.1f)), k = clamp01(1 - d / 10);
      fb[y][x] = lerpColor(0x100500, 0x8A4010, k * k * fl);
    }
  // The table, lit beneath the candle.
  int n = S;
  for (int y = 15 * n; y < H; y++)
    for (int x = 0; x < W; x++) fb[y][x] = lerpColor(0x1A0C04, 0x6A3A18, clamp01(1 - fabsf(cx(x) - 7.5f) / 8) * fl);
  // A brass dish.
  for (int y = 15 * n; y < H; y++)
    for (int x = 3 * n; x < 13 * n; x++) fb[y][x] = lerpColor(0x7A5018, 0xC89038, clamp01(1 - fabsf(cx(x) - 6.5f) / 6) * fl);
  setPxU(4, 14, 0xA07028), setPxU(11, 14, 0x805820);
  // A wide pillar candle: translucent wax glowing near the top, shaded at the sides.
  for (int y = 10 * n; y < 15 * n; y++)
    for (int x = 5 * n; x < 11 * n; x++) {
      int xi = x / n;
      uint32_t c = lerpColor(0xF0D8B0, 0x907458, (cx(y) - 10) / 4.5f);
      if (x == 5 * n) c = lerpColor(c, 0xFFF0D0, 0.25f);
      if (n > 1) c = scale(c, 255 - 105 * sqf(clamp01((cx(x) - 7.2f) / 2.8f)), 255 - 115 * sqf(clamp01((cx(x) - 7.2f) / 2.8f)), 255 - 125 * sqf(clamp01((cx(x) - 7.2f) / 2.8f)));
      else if (xi >= 9) c = scale(c, xi == 10 ? 150 : 205, xi == 10 ? 140 : 200, xi == 10 ? 130 : 195);
      fb[y][x] = c;
    }
  // The melted pool on top glows from the flame, and a drip runs down one side.
  for (int x = 6; x <= 9; x++) setPxU(x, 10, lerpColor(0xFFC060, 0xFFE8A0, 0.5f + 0.5f * fl - 0.4f));
  setPxU(5, 10, 0xFFF4D8), setPxU(10, 10, 0xE8D0A8);
  setPxU(10, 11, 0xF0DCB4), setPxU(10, 12, 0xE0C8A0), setPxU(10, 13, 0xC8B090);
  // The flame: a teardrop with a hot core and a blue base, leaning and stretching.
  softGlow(fx + sway * 0.5f, base - hgt * 0.45f, 3.4f, 0x3A1800, fl);
  if (n > 1) {
    blendPx(15, 19, 0x201008, 0.8f), blendPx(16, 19, 0x201008, 0.8f);  // the wick
    drawFlame(fx, base + 0.1f, hgt, 1.45f, sway, 1, t);
  } else
  for (int y = 0; y < 11 * n; y++)
    for (int x = 3 * n; x < 13 * n; x++) {
      float v = (base - cx(y)) / hgt;
      if (v < -0.15f || v > 1.05f) continue;
      float mid = fx + sway * v * v, w = 1.7f * powf(clamp01(1 - v), 0.75f) * clamp01(v * 2.2f + 0.45f);
      float dx = fabsf(cx(x) - mid), a = clamp01((w - dx) * S + 0.55f) * clamp01((1.05f - v) * hgt * 0.6f * S);
      if (a <= 0) continue;
      float in = clamp01(1.25f - dx / max(0.35f, w)), heat = in * (1 - v * 0.6f);
      uint32_t c = heat < 0.35f ? lerpColor(0xA81800, 0xFF6A10, heat / 0.35f)
                   : heat < 0.65f ? lerpColor(0xFF6A10, 0xFFC040, (heat - 0.35f) / 0.3f)
                                  : lerpColor(0xFFC040, 0xFFF8E0, (heat - 0.65f) / 0.35f);
      blendPx(x, y, c, a);
    }
  // Smoke after the draught.
  float sm = gusty ? clamp01((gp - 8.4f) * 2) * clamp01(1 - (gp - 8.4f) / 4.5f) : 0;
  for (int s = 0; s < 7 && sm > 0; s++) {
    float yy = base - hgt - 0.5f - s * 0.9f, xx = fx + fsin(s * 0.9f - t * 1.8f) * s * 0.22f + s * 0.1f;
    float g = 110 * sm * (1 - s / 7.0f);
    addAAU(xx, yy, rgb(g, g * 0.95f, g * 0.9f));
  }
  gammaAll();
}

// ---- Campfire: lively flames, glowing logs and drifting sparks ----------
struct Ember { float x, y, vx, vy, life; };
Ember campSparks[14];
float fireHeat[MAXN][MAXN];
void fxCampfire() {
  float t = tsec, dt = min(0.1f, sdt());
  static float acc = 0;
  if (fxFresh) {
    memset(fireHeat, 0, sizeof(fireHeat)), acc = 0;
    for (auto &s : campSparks) s.life = 0;
  }
  // Step the flames 30 times a second: heat rises from the logs, drifting
  // with the breeze and cooling as it goes.
  float wind = 0.6f * fsin(t * 0.35f) + 0.3f * fsin(t * 1.1f);
  acc += dt;
  while (acc > 1 / 30.0f) {
    acc -= 1 / 30.0f;
    for (int x = 3; x <= 12; x++) {
      float c = clamp01(1 - fabsf(x - 7.5f) / 4.8f);
      fireHeat[14][x] = c * rnd(0.6f, 1.2f);
      fireHeat[13][x] = max(fireHeat[13][x] * 0.6f, c * rnd(0.3f, 1.15f));
    }
    for (int y = 1; y <= 12; y++)
      for (int x = 1; x < W - 1; x++) {
        int sx = x;
        if (wind > 0.3f && random(3) == 0) sx--;
        if (wind < -0.3f && random(3) == 0) sx++;
        sx = constrain(sx, 1, W - 2);
        float h = fireHeat[y + 1][sx] * 0.52f + (fireHeat[y + 1][sx - 1] + fireHeat[y + 1][sx + 1]) * 0.19f + fireHeat[min(y + 2, 14)][sx] * 0.1f;
        fireHeat[y][x] = max(0.0f, h - rnd(0.02f, 0.13f));
      }
  }
  float glow = 0;
  for (int x = 4; x <= 11; x++) glow += fireHeat[11][x];
  glow = 0.6f + 0.4f * clamp01(glow / 3.5f);
  // Night sky, stars, and dark trees lit faintly by the fire.
  skyGradient(0x060A2A, 0x141838, 11);
  for (int i = 0; i < 9; i++) {
    int sx = fwHash(i * 7 + 400) * 16, sy = fwHash(i * 7 + 401) * 6;
    float tw = 0.6f + 0.4f * fsin(t * (0.7f + fwHash(i + 410)) + i);
    fbAdd(sx * S, sy * S, scale(0x9098C0, 170 * tw, 170 * tw, 170 * tw));
  }
  for (int x = 0; x < W; x++) {
    int xi = x * SK;
    int top = 7 + (int)(fwHash(xi / 2 + 420) * 2.5f) + (xi > 4 && xi < 11 ? 2 : 0);
    if (S > 1) top = 7 + (int)(fwHash(x / 3 + 420) * 2.5f * S) * SK * 2 + (xi > 4 && xi < 11 ? 2 : 0);  // a finer, more ragged treeline
    for (int y = top * S; y < 12 * S; y++)
      fb[y][x] = lerpColor(0x040604, 0x2A1004, clamp01((cx(y) - top) / 4.0f) * glow * clamp01(1 - fabsf(cx(x) - 7.5f) / 9));
  }
  // The ground, warm in the firelight.
  for (int y = 12 * S; y < H; y++)
    for (int x = 0; x < W; x++) {
      float d = sqrtf(sqf(cx(x) - 7.5f) + sqf((cx(y) - 13) * 1.6f)), k = clamp01(1 - d / 8.5f);
      fb[y][x] = lerpColor(0x140A04, 0x7A3810, k * k * glow);
    }
  // The flames (the heat grid is 16x16; a bigger canvas reads it smoothly).
  auto heatAt = [&](int x, int y) -> float {
    if (S == 1) return fireHeat[y][x];
    float u = constrain(cx(x), 0.0f, 14.999f), v = constrain(cx(y), 0.0f, 13.999f);
    int i = u, j = v;
    float fu = u - i, fv = v - j;
    return lerpf(lerpf(fireHeat[j][i], fireHeat[j][i + 1], fu), lerpf(fireHeat[j + 1][i], fireHeat[j + 1][i + 1], fu), fv);
  };
  for (int y = S; y < 14 * S; y++)
    for (int x = 0; x < W; x++) {
      float h = heatAt(x, y);
      if (h < 0.06f) continue;
      uint32_t c = h < 0.3f ? lerpColor(0x500800, 0xC82800, h / 0.3f)
                   : h < 0.55f ? lerpColor(0xC82800, 0xFF7010, (h - 0.3f) / 0.25f)
                   : h < 0.8f  ? lerpColor(0xFF7010, 0xFFC040, (h - 0.55f) / 0.25f)
                               : lerpColor(0xFFC040, 0xFFF0C0, (h - 0.8f) / 0.4f);
      blendPx(x, y, c, clamp01(h * 3));
    }
  // Logs: two angled behind, one across the front, with glowing cracks.
  static const int8_t LOGS[][2] = {{3, 13}, {4, 13}, {5, 12}, {12, 13}, {11, 13}, {10, 12}};
  for (int i = 0; i < 6; i++) setPxU(LOGS[i][0], LOGS[i][1], i % 3 == 0 ? 0x5A3418 : 0x3A200C);
  if (S > 1) {  // the front log: round, with bark, rings at the ends and glowing cracks
    for (int y = 14 * S; y < 15 * S; y++)
      for (int x = 4 * S; x < 12 * S; x++) {
        float e = 0.5f + 0.5f * fsin(t * 2.3f + cx(x) * 1.9f), u = (y - 14 * S + 0.5f) / S;
        uint32_t c = lerpColor(0x5A3418, 0x3A200C, u);
        if (fwHash(x + 430) > 0.72f && u > 0.3f) c = lerpColor(0x802000, 0xFF7010, e);
        if (x < 5 * S || x >= 11 * S) c = lerpColor(x < 5 * S ? 0xD06020 : 0xB04818, 0x6A4020, fabsf(u - 0.5f) * 2);
        fb[y][x] = c;
      }
  } else {
    for (int x = 4; x <= 11; x++) {
      bool crack = fwHash(x + 430) > 0.6f;
      float e = 0.5f + 0.5f * fsin(t * 2.3f + x * 1.9f);
      setPx(x, 14, crack ? lerpColor(0x802000, 0xFF7010, e) : (x == 4 || x == 11 ? 0x6A4020 : 0x4A2C10));
    }
    setPx(4, 14, 0xD06020), setPx(11, 14, 0xB04818);  // glowing log ends
  }
  for (int x = 5 * S; x < 11 * S; x++)
    for (int y = 15 * S; y < H; y++) fb[y][x] = lerpColor(0x601000, 0xFF5008, 0.5f + 0.5f * fsin(t * 3.1f + x * SK * 2.7f + (S > 1) * y));
  // A ring of stones, lit on the side facing the fire.
  static const int8_t STONES[][2] = {{1, 14}, {2, 15}, {3, 15}, {12, 15}, {13, 15}, {14, 14}};
  for (auto &st : STONES) {
    uint32_t sc = lerpColor(0x302C2C, 0xA06040, glow * (st[0] == 3 || st[0] == 12 ? 0.8f : 0.5f));
    if (S > 1) disc(st[0] + 0.25f, st[1] + 0.25f, 0.75f, sc);  // rounded stones
    else setPx(st[0], st[1], sc);
  }
  // Sparks float up, wobbling and fading; now and then a log pops.
  bool pop = random(1000) < 6;
  for (auto &s : campSparks) {
    if (s.life <= 0) {
      if (random(100) < 5 || pop) s = {rnd(5.5f, 9.5f), rnd(8, 10), rnd(-0.6f, 0.6f) + wind * 0.4f, rnd(-4.5f, -2.5f), rnd(1.2f, 2.6f)}, pop = false;
      continue;
    }
    s.life -= dt, s.vy *= 1 - 0.5f * dt;
    s.y += s.vy * dt, s.x += (s.vx + 0.6f * fsin(t * 4 + s.y * 1.3f)) * dt;
    float k = clamp01(s.life / 1.2f);
    addAAU(s.x, s.y, lerpColor(0x601000, s.life > 1.4f ? 0xFFE080 : 0xFF8020, k));
  }
  gammaAll();
}

// ---- Rainy Window: drops sliding down misted glass, city lights blurred behind
struct PaneDrop { float x, y, v, hold; };
PaneDrop raindrops[8];
uint8_t dew[MAXN][MAXN];  // little beads stuck to the glass
float fog[MAXN][MAXN];    // mist on the glass: 1 = misted, 0 = wiped clear
void fxRainyWindow() {
  float t = tsec, dt = min(0.1f, sdt());
  // The city at night behind the glass, all out of focus: soft discs of light,
  // and every so often a car's lights gliding past.
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) fb[y][x] = lerpColor(0x101640, 0x201C40, cx(y) / 15.0f);
  static const uint32_t BOKEH[] = {0xFF9020, 0xFFD060, 0x40A0FF, 0xFF4060, 0xFFF0D0, 0x60FFA0};
  auto bokeh = [&](float bx, float by, float r, uint32_t c, float k) {
    for (int y = floorf(nx(by - r - 1)); y <= ceilf(nx(by + r + 1)); y++)
      for (int x = floorf(nx(bx - r - 1)); x <= ceilf(nx(bx + r + 1)); x++) {
        float d = sqrtf(sqf(cx(x) - bx) + sqf(cx(y) - by)), e = clamp01((r + 0.5f - d) / 1.3f) * k;
        if (e > 0) fbAdd(x, y, scale(c, 255 * e, 255 * e, 255 * e));
      }
  };
  for (int i = 0; i < 10; i++)
    bokeh(fwHash(i * 7 + 1) * 16, 1 + fwHash(i * 7 + 2) * 11, 1.4f + fwHash(i * 7 + 3) * 1.4f, BOKEH[i % 6],
          0.45f + 0.12f * fsin(t * (0.4f + fwHash(i + 30)) + i));
  float cp = pmod(t, 11) / 4;
  if (cp < 1) {
    bool right = (int)(t / 11) % 2;
    float cx = right ? lerpf(-4, 20, cp) : lerpf(20, -4, cp);
    uint32_t c = right ? 0xFFF0C0 : 0xFF2010;
    bokeh(cx, 13, 1.8f, c, 0.7f), bokeh(cx + 3.5f, 13, 1.8f, c, 0.7f);
  }
  if (fxFresh) {
    memset(dew, 0, sizeof(dew));
    for (auto &row : fog)
      for (auto &v : row) v = 1;
    for (auto &d : raindrops) d = {rnd(0, 15), rnd(-12, 12), 0, rnd(0, 3)};
  }
  // The mist creeps back over the cleared trails, and new beads land on it.
  for (auto &row : fog)
    for (auto &v : row) v = min(1.0f, v + dt * 0.05f);
  if (random(100) < 10 * S * S) {
    int x = random(W), y = random(H);
    if (fog[y][x] > 0.4f) dew[y][x] = random(140, 255);
  }
  // Drops cling, then slip and slide, wiping the mist and swallowing beads.
  for (auto &d : raindrops) {
    if (d.hold > 0) d.hold -= dt, d.v = 0;
    else {
      d.v = min(7.0f, d.v + 8 * dt);
      float oy = d.y;
      d.y += d.v * dt;
      if (random(100) < 2) d.hold = rnd(0.4f, 2);
      if (random(100) < 4) d.x = constrain(d.x + (random(2) ? 0.5f : -0.5f), 0.0f, 15.0f);
      int ix = roundf(nx(d.x));
      for (int y = max(0, (int)nx(oy) - 1); y <= min(H - 1, (int)nx(d.y)); y++) {
        fog[y][ix] = 0;
        if (ix > 0) fog[y][ix - 1] = min(fog[y][ix - 1], S > 1 ? 0.2f : 0.5f);
        if (S > 1 && ix < W - 1) fog[y][ix + 1] = min(fog[y][ix + 1], 0.5f);
        if (dew[y][ix]) dew[y][ix] = 0, d.v += 1.5f / S;
      }
      if (random(100) < 6 && d.y > 2 && d.y < PW + 1) dew[min(H - 1, (int)(nx(d.y) - 2 * S))][ix] = 120;  // a bead left behind
    }
    if (d.y > 18) d = {rnd(0, 15), rnd(-8, -1), 0, rnd(0, 1.5f)};
  }
  // Seen through mist the lights soften and grey; through cleared trails they're sharp.
  static uint32_t sharp[MAXN][MAXN];
  memcpy(sharp, fb, sizeof(sharp));
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      int r = 0, g = 0, b = 0, n = 0, br = S;
      for (int yy = max(0, y - br); yy <= min(H - 1, y + br); yy++)
        for (int xx = max(0, x - br); xx <= min(W - 1, x + br); xx++) {
          uint32_t c = sharp[yy][xx];
          r += c >> 16 & 255, g += c >> 8 & 255, b += c & 255, n++;
        }
      uint32_t misty = lerpColor(rgb(r / n, g / n, b / n), 0x4A5874, 0.25f);
      fb[y][x] = lerpColor(sharp[y][x], misty, fog[y][x] * 0.75f);
      if (dew[y][x]) fb[y][x] = lerpColor(fb[y][x], 0xB8CCE4, dew[y][x] / 255.0f * 0.5f);
    }
  for (auto &d : raindrops) {
    int ix = roundf(nx(d.x)), iy = nx(d.y);
    if (S > 1) {  // a rounder drop: a bright glint over a lit body with a dark rim below
      blendPx(ix, iy, 0xC0D8F0, 0.8f), blendPx(ix + 1, iy, 0x90A8C8, 0.55f);
      blendPx(ix, iy - 1, 0xF0F8FF, 0.9f), blendPx(ix + 1, iy - 1, 0xC0D8F0, 0.4f);
      blendPx(ix, iy + 1, 0x000000, 0.35f), blendPx(ix + 1, iy + 1, 0x000000, 0.25f);
      blendPx(ix, iy - 2, 0xA0B8D8, 0.3f);
    } else {
      blendPx(ix, iy, 0xE0F0FF, 0.85f);
      blendPx(ix, iy + 1, 0x000000, 0.3f);  // the darker underside of the drop
      blendPx(ix, iy - 1, 0xA0B8D8, 0.3f);
    }
  }
  gammaAll();
}

// ---- Moonrise: a big moon rising over still water, its path shimmering ---
void fxMoonrise() {
  float t = tsec;
  // Slowly up, a long hold, then back down, over about a minute and a half.
  float cyc = pmod(t / 90, 1), up = smooth01(cyc * 3) * (1 - smooth01((cyc - 0.75f) * 4));
  float my = lerpf(11.5f, 3.5f, up), mx = 9.5f;
  float glow = up;
  skyGradient(lerpColor(0x000208, 0x020820, glow), lerpColor(0x100818, 0x182848, glow), 10);
  for (int y = 0; y < 9 * S; y++)
    for (int x = 0; x < W; x++)
      if (fwHash(x * 53 + y * 17) > 1 - 0.1f * SK * SK) fbAdd(x, y, scale(0x606070, 150 + 100 * fsin(t * 1.3f + x * 3 + y), 150, 150));
  uint32_t moonC = lerpColor(0xFF9040, 0xF0F0D8, up);
  // The moon, with soft darker patches, and a halo.
  for (int y = 0; y < 11 * S; y++)
    for (int x = 4 * S; x < W; x++) {
      float X = cx(x), Y = cx(y), d = sqrtf((X - mx) * (X - mx) + (Y - my) * (Y - my));
      if (d < 2.6f + SK) {
        // Soft grey "seas" on the moon's face (blotchy noise on a big canvas).
        bool sea = S > 1 ? vnoise((X - mx) * 1.6f + 3, (Y - my) * 1.6f + 5) > 0.6f : fwHash(x * 5 + y * 3 + 900) > 0.75f;
        uint32_t c = sea ? scale(moonC, 200, 200, 200) : moonC;
        fb[y][x] = lerpColor(fb[y][x], c, clamp01((2.6f - d) * S));
      }
      if (d >= 2.6f && d < 5.5f) fbAdd(x, y, scale(moonC, 30 * (5.5f - d), 30 * (5.5f - d), 30 * (5.5f - d)));
    }
  // Hills on the far shore hide the moon until it rises.
  for (int x = 0; x < W; x++) {
    float X = cx(x);
    float top = S > 1 ? 9.2f - 1.0f * expf(-sqf((X - 1.5f) / 2.2f)) + 0.9f * clamp01((X - 5) / 2) * clamp01((12.5f - X) / 1.5f) + 0.2f * fsin(X * 1.7f)
                      : 9 + (x < 6 ? (x < 3 ? -1 : 0) : 1) - (x > 12);
    for (int y = 0; y < 11 * S; y++) blendPx(x, y, 0x020406, covAt(y, top));
  }
  // Water, and the moon's shimmering path across it.
  for (int y = 11 * S; y < H; y++)
    for (int x = 0; x < W; x++) {
      float X = cx(x), Y = cx(y);
      fb[y][x] = lerpColor(0x02060E, 0x061020, (Y - 11) / 4.0f);
      float wob = 0.6f * fsin(t * 2 + Y * 2.3f) + 0.4f * fsin(t * 3.3f + Y * 1.1f + X);
      float w = 0.8f + (Y - 11) * 0.45f;
      float k = clamp01((w - fabsf(X - mx - wob)) * S) * (0.4f + 0.6f * (fsin(t * 4 + X * 2 + Y * 3) > 0)) * up;
      fb[y][x] = lerpColor(fb[y][x], moonC, k * 0.8f);
    }
  gammaAll();
}

// ---- Jellyfish: glowing jellies pulsing slowly up through deep water -----
void fxJellyfish() {
  float t = tsec;
  // Deep water, faint light shafts from far above, and drifting specks.
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float X = cx(x), Y = cx(y);
      float ray = powf(clamp01(0.5f + 0.6f * fsin(X * 0.6f + Y * 0.3f + t * 0.25f) * fsin(X * 0.27f - t * 0.17f)), 3) * clamp01(1 - Y / 14.0f);
      fb[y][x] = lerpColor(lerpColor(0x0C2A5A, 0x04102A, Y / 15.0f), 0x285A90, ray * 0.6f);
    }
  for (int i = 0; i < 12; i++) {
    float sx = pmod(fwHash(i) * 16 + t * 0.15f + fsin(t * 0.3f + i), 16), sy = pmod(fwHash(i + 50) * 16 + t * 0.25f, 16);
    addAAU(sx, sy, 0x405868);
  }
  static const uint32_t JC[3] = {0xFF60C8, 0x50D8FF, 0xB878FF};
  static const float SIZE[3] = {1.0f, 0.72f, 0.88f}, XS[3] = {4.5f, 12, 9.5f};
  for (int j = 2; j >= 0; j--) {  // the furthest (smallest) first
    float sc = SIZE[j], P = 2.6f + j * 0.5f;
    float u = t / P + j * 0.37f, ph = u - floorf(u);
    // Each beat: a quick squeeze that pushes it up, then a slow relax.
    float squeeze = ph < 0.3f ? smooth01(ph / 0.3f) : 1 - smooth01((ph - 0.3f) / 0.7f);
    float prog = floorf(u) + smooth01(ph / 0.55f);
    float y = 23 - pmod(prog * 1.4f * sc + j * 11, 34);
    float x = XS[j] + 1.5f * fsin(t * 0.13f + j * 2.4f);
    float a = (2.7f - 0.75f * squeeze) * sc, b = (2.2f + 0.7f * squeeze) * sc;
    uint32_t c = JC[j];
    // Tentacles stream out behind, bunching on the squeeze; the middle arms are frillier.
    for (int k = 0; k < 5; k++) {
      bool oral = k == 2;
      float tx0 = x + (k - 2) * a * 0.38f;
      int len = (oral ? 5 : 8) * S;
      for (int s0 = 1; s0 <= len; s0++) {
        float s = s0 * SK;  // tentacle segments: twice as many, half as long, on a big canvas
        float yy = y + 0.2f + s * (0.7f + 0.3f * (1 - squeeze)) * sc;
        float xx = tx0 + fsin(t * 1.6f - s * 0.7f + k * 1.3f) * 0.22f * s * sc + (k - 2) * s * 0.04f;
        float g = (oral ? 255 : 200) * (1 - s0 / (len + 1.0f)) * sc;
        blendPx(roundf(nx(xx)), roundf(nx(yy)), c, g / 255);
        if (oral) blendPx(roundf(nx(xx + 0.7f * fsin(t * 3 + s))), roundf(nx(yy)), c, g / 510);
      }
    }
    // The bell: see-through, with a glowing rim, a bright frilled edge and a lit crown.
    softGlow(x, y - b * 0.5f, a + 2.2f, c, 0.25f * sc);
    for (int yy = floorf(nx(y - b - 1)); yy <= ceilf(nx(y + 1)); yy++)
      for (int xx = floorf(nx(x - a - 1)); xx <= ceilf(nx(x + a + 1)); xx++) {
        float dx = (cx(xx) - x) / a, dy = (cx(yy) - y) / b;
        if (dy > 0.3f) continue;
        float r = sqrtf(dx * dx + dy * dy), edge = (1 - r) * min(a, b);
        float cov = clamp01(edge * S + 0.5f) * clamp01((0.3f - dy) * b * 2 * S);
        if (cov <= 0) continue;
        float rim = clamp01(1 - fabsf(edge - 0.25f) * 1.3f * S);
        bool margin = dy > -0.05f;
        float g = 0.18f + 0.75f * rim + 0.3f * clamp01(-dy - 0.6f);
        if (S > 1) g += 0.25f * powf(fabsf(fsin(atan2f(dy, dx) * 6)), 6) * clamp01(1 - r);  // ribs down the bell
        if (margin) g = ((xx + (int)(t * 4)) % 2) ? 1 : 0.7f;  // the frilled edge shimmers
        uint32_t col = lerpColor(c, 0xFFFFFF, rim * 0.3f + (margin ? 0.3f : 0));
        blendPx(xx, yy, col, cov * min(1.0f, g) * (0.55f + 0.45f * sc));
      }
    if (S > 1) softGlow(x - 0.5f, y - b * 0.45f, 1.1f, lerpColor(c, 0xFFFFFF, 0.5f), 1.2f);  // the glowing heart
    else blendPx(roundf(x - 0.5f), roundf(y - b * 0.45f), lerpColor(c, 0xFFFFFF, 0.5f), 0.6f);
  }
  gammaAll();
}

// ============================================================================
// Slow patterns
// ============================================================================


// ---- Tide Pool: sunlight rippling over a rock pool full of little life ---
void fxTidePool() {
  float t = tsec * 0.8f;
  // Sandy shallows deepening to blue-green, seen through the water.
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float X = cx(x), Y = cx(y);
      float depth = clamp01((X * 0.5f + Y * 0.8f) / 17 + (vnoise(X * 0.35f, Y * 0.35f) - 0.5f) * 0.6f);
      uint32_t sand = lerpColor(0xE8C890, 0xC8A870, fwHash(x * 13 + y * 7 + 500));
      fb[y][x] = lerpColor(sand, 0x1A7888, 0.12f + depth * 0.7f);
    }
  // Rocks, shaded and patched with green weed, casting a little shadow.
  static const float ROCK[2][3] = {{2.2f, 12.8f, 2.8f}, {13.8f, 2, 2}};
  for (auto &r : ROCK)
    for (int y = floorf(nx(r[1] - r[2] - 1)); y <= ceilf(nx(r[1] + r[2] + 2)); y++)
      for (int x = floorf(nx(r[0] - r[2] - 1)); x <= ceilf(nx(r[0] + r[2] + 2)); x++) {
        float X = cx(x), Y = cx(y);
        float dx = X - r[0], dy = Y - r[1], rr = r[2] * (0.85f + 0.3f * vnoise(X * 0.9f + r[0], Y * 0.9f));
        float d = sqrtf(dx * dx + dy * dy);
        blendPx(x, y, 0x0A3038, clamp01((rr - sqrtf(sqf(dx - 1) + sqf(dy - 1))) * S + 0.5f) * 0.5f);
        float a = clamp01((rr - d) * S + 0.5f);
        if (a <= 0) continue;
        uint32_t c = lerpColor(0x8A8070, 0x3A3630, clamp01(0.5f + (dx + dy) / (2 * r[2])));
        if (S > 1) c = scale(c, 225 + 30 * vnoise(X * 3, Y * 3), 225 + 30 * vnoise(X * 3, Y * 3), 225 + 30 * vnoise(X * 3, Y * 3));  // rough stone
        if (vnoise(X * 1.3f, Y * 1.3f + 40) > 0.62f) c = lerpColor(c, 0x3A8A30, 0.7f);
        blendPx(x, y, c, a);
      }
  // Seaweed swaying from the big rock.
  for (int k = 0; k < 2; k++)
    for (int s0 = 0; s0 < 6 * S; s0++) {
      float s = s0 * SK, xx = 3.5f + k * 1.5f + s * 0.25f + fsin(t * 1.2f - s * 0.6f + k) * 0.3f * s, yy = 10.5f - k * 0.5f - s;
      blendPx(roundf(nx(xx)), roundf(nx(yy)), lerpColor(0x2A8030, 0x80D050, s / 6.0f), 0.85f);
    }
  // A pink anemone, its tentacles waving.
  for (int i = 0; i < 7; i++) {
    float a = i * 0.9f + 0.3f * fsin(t * 1.5f + i), l = 1.5f + 0.4f * fsin(t * 2 + i * 1.7f);
    addAAU(12.5f + fcos(a) * l, 12.5f + fsin(a) * l, 0x803050);
    if (S > 1) addAAU(12.5f + fcos(a) * l * 0.6f, 12.5f + fsin(a) * l * 0.6f, 0x803050);  // fuller tentacles
  }
  disc(12.5f, 12.5f, 0.9f, 0xFF6A98);
  if (S > 1) softGlow(12.2f, 12.2f, 0.8f, 0x603040, 2);
  else setPx(12, 12, 0xFFA0C0);
  // A five-armed starfish, turning very slowly, with a speckled back.
  float rot = t * 0.03f;
  for (int y = 2 * S; y < 13 * S; y++)
    for (int x = 4 * S; x < 14 * S; x++) {
      float dx = cx(x) - 8.5f, dy = cx(y) - 7, d = sqrtf(dx * dx + dy * dy), th = atan2f(dy, dx) - rot;
      float arm = 0.9f + 2.5f * powf(fabsf(fcos(2.5f * th)), 2.5f);
      float a = clamp01((arm - d) * S + 0.5f);
      if (a <= 0) continue;
      uint32_t c = d < 1 ? 0xFF8040 : fwHash(x * 31 + y * 17 + 520) > 0.7f ? 0xFFB070 : 0xF05A20;
      blendPx(x, y, c, a);
    }
  // Sunlight rippling through the surface onto everything below.
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float X = cx(x), Y = cx(y);
      float n1 = vnoise(X * 0.22f + t * 0.25f, Y * 0.22f + t * 0.08f), n2 = vnoise(X * 0.22f - t * 0.18f + 7, Y * 0.22f + t * 0.2f + 3);
      float c = powf(clamp01(1 - fabsf(n1 - n2) * 5), 2);
      fb[y][x] = scale(fb[y][x], 215 + 40 * c, 215 + 40 * c, 215 + 40 * c);
      fbAdd(x, y, scale(0xA0FFF0, 150 * c, 150 * c, 150 * c));
    }
  // Now and then a little fish darts across in short bursts, its shadow below.
  float cyc = pmod(t, 11);
  if (cyc < 4.5f) {
    bool right = (int)(t / 11) % 2;
    float q = cyc * 2, prog = (floorf(q) + smooth01(clamp01((q - floorf(q)) * 2.5f))) / 9;
    float fx = right ? lerpf(-2, 18, prog) : lerpf(18, -2, prog), fy = 4 + fwHash((int)(t / 11) + 530) * 6 + fsin(prog * 9);
    int dir = right ? -1 : 1;
    blendPxU(roundf(fx + 1), roundf(fy + 2), 0x0A3038, 0.5f), blendPxU(roundf(fx + 1 + dir), roundf(fy + 2), 0x0A3038, 0.4f);
    blendPxU(roundf(fx), roundf(fy), 0xD8E8E8, 0.95f), blendPxU(roundf(fx + dir), roundf(fy), 0x90A8B0, 0.9f);
    blendPxU(roundf(fx + 2 * dir), roundf(fy), 0x607880, 0.6f);
  }
  gammaAll();
}

// ---- Kaleidoscope: soft eight-way symmetric shapes turning slowly --------
void fxKaleido() {
  float t = tsec * 0.35f;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float dx = cx(x) - 7.5f, dy = cx(y) - 7.5f, r = sqrtf(dx * dx + dy * dy);
      float a = atan2f(dy, dx) + t * 0.3f;
      a = pmod(a, PI / 4);
      if (a > PI / 8) a = PI / 4 - a;  // mirror inside each wedge
      float u = r * fcos(a), v = r * fsin(a);
      float s = fsin(u * 0.7f - t * 1.3f) + fsin(v * 1.3f + t) + fsin((u + v) * 0.5f + t * 0.7f);
      float hue = t * 2500 + s * 5500 + r * 900;
      uint8_t val = 90 + 140 * clamp01(0.5f + s * 0.3f);
      fb[y][x] = hsv(hueOf(hue), 165, val);
    }
  gammaAll();
}

// ---- Galaxy: a spiral of stars and dust slowly turning -------------------
void fxGalaxy() {
  float t = tsec * 0.12f;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float dx = (cx(x) - 7.5f) * 1.0f, dy = (cx(y) - 7.5f) * 1.35f;  // tilted disc
      float r = sqrtf(dx * dx + dy * dy) + 0.01f, a = atan2f(dy, dx);
      float arm = powf(0.5f + 0.5f * fcos(2 * (a - logf(r + 1) * 2.4f + t)), 3);
      float fall = expf(-r / 4.5f);
      float core = expf(-r * r / 3);
      uint32_t c = lerpColor(0x000006, lerpColor(0x2030A0, 0xB060E0, clamp01(r / 8)), clamp01(arm * fall * 1.5f));
      if (arm > 0.6f && fwHash(x * 7 + y * 31) > 0.8f) c = lerpColor(c, 0xFF80B0, 0.5f * fall * 2);
      c = lerpColor(c, 0xFFF0D0, core);
      fb[y][x] = c;
      if (fwHash(x * 91 + y * 13 + 7) > 1 - 0.04f * SK) {  // background stars twinkle
        uint8_t g = 60 + 50 * fsin(tsec * 1.5f + x * 3 + y);
        fbAdd(x, y, rgb(g, g, g));
      }
    }
  gammaAll();
}

// ============================================================================
// Slow, watchable things
// ============================================================================

// ---- Beach: a warm evening on the shore. Waves roll in, run up the sand
// and slide back; the wind sways the palm, ruffles the umbrella and blows
// sand along the beach; a sailboat drifts on the horizon and a gull glides by.
void fxBeach() {
  float t = tsec;
  const float HZN = 7.0f, WP = 22.0f;  // horizon row, seconds per wave (two waves in turn)
  const float SUNX = 8.8f, SUNY = HZN - 0.5f;
  // The wind: slow gusts that rise and fall.
  float gust = clamp01(0.55f + 0.25f * fsin(t * 0.37f) + 0.15f * fsin(t * 0.93f + 1) + 0.05f * fsin(t * 2.3f));
  // capsule() measures from the pixel's corner; the scene uses cx() (its centre).
  auto cap = [](float ax, float ay, float bx, float by, float ra, float rb, uint32_t c, float a = 1) {
    capsule(ax + 0.5f, ay + 0.5f, bx + 0.5f, by + 0.5f, ra, rb, c, a);
  };
  // Where the water's edge is at column X: each wave comes in, runs up the
  // sand and slides back. Also gives the nearest crest out at sea.
  auto waveAt = [&](float X, float &crest, float &crestK, float &fresh) {
    float front = 10.3f;
    crest = -9, crestK = 0, fresh = 0;
    for (int i = 0; i < 2; i++) {
      float u = pmod(t / WP + i * 0.5f + X * 0.012f, 1);
      float wob = 0.28f * fsin(X * 0.55f + i * 2.1f + 0.4f * fsin(t * 0.2f + i));
      if (u < 0.4f) {  // rolling in, standing up as it nears the shore
        float k = u / 0.4f;
        crest = HZN + 0.9f + powf(k, 1.25f) * (10.2f - HZN - 0.9f) + wob * k, crestK = k;
      } else {
        // A slow, smooth wash up the sand, then a long gentle slide back.
        float r = u < 0.6f ? smooth01((u - 0.4f) / 0.2f) : 1 - smooth01((u - 0.6f) / 0.4f);
        float f = 10.3f + 1.9f * r + wob * 0.6f;
        if (f > front) front = f, fresh = u < 0.6f ? 1 : 1 - (u - 0.6f) / 0.4f;
      }
    }
    return front;
  };
  // The waves depend only on the column, so work them out once per column.
  static float WF[32], WC[32], WK[32], WR[32];
  for (int x = 0; x < W; x++) WF[x] = waveAt(cx(x), WC[x], WK[x], WR[x]);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float X = cx(x), Y = cx(y);
      uint32_t c;
      if (Y < HZN) {
        // The evening sky, deep blue above, pink, then peach at the horizon.
        float k = clamp01(Y / HZN);
        c = k < 0.55f ? lerpColor(0x2A2C74, 0xB0609A, k / 0.55f) : lerpColor(0xB0609A, 0xF8A070, (k - 0.55f) / 0.45f);
        // The low sun, sitting on the sea.
        float ds = sqrtf(sqf(X - SUNX) + sqf(Y - SUNY));
        if (ds < 1.45f) c = lerpColor(c, lerpColor(0xFFF0B0, 0xFFB050, ds / 1.45f), clamp01((1.45f - ds) * S * 1.2f));
        // Two bands of cloud drifting with the wind, lit from below.
        const float CB[2][3] = {{2.4f, 1.1f, 0.25f}, {4.9f, 0.65f, 0.4f}};  // centre, thickness, speed
        for (int b = 0; b < 2; b++) {
          float e = 1 - fabsf(Y - CB[b][0]) / CB[b][1];
          if (e <= 0) continue;
          float dn = vnoise((X + t * CB[b][2]) * 0.3f + b * 17, Y * 0.8f + b * 5);
          float a = clamp01((dn - 0.42f) * 3.2f) * clamp01(e * 1.8f);
          uint32_t cc = lerpColor(0xD890B8, 0xFFC490, clamp01((Y - CB[b][0]) / CB[b][1] + 0.5f));
          c = lerpColor(c, cc, a * 0.85f);
        }
      } else {
        float crest = WC[x], crestK = WK[x], fresh = WR[x], front = WF[x];
        if (Y < front) {
          // The sea: sky-tinted far out, turquoise in the shallows.
          float d = clamp01((Y - HZN) / (front - HZN));
          c = lerpColor(lerpColor(0x7A5A98, 0x1A4C84, clamp01((Y - HZN) * 1.6f)), 0x1E9CA4, smooth01(d * 1.1f));
          // Gentle swell lines moving toward the shore.
          float sw = fsin((Y - HZN) * 3.2f - t * 0.6f + X * 0.12f);
          c = lerpColor(c, 0x6AD0D4, clamp01(sw - 0.5f) * 1.2f * d);
          // The sun's path across the water, glittering.
          float pw = 0.7f + (Y - HZN) * 0.55f;
          float on = clamp01(1 - fabsf(X - SUNX) / pw);
          if (on > 0) {
            float g = fwHash(x * 31 + y * 17 + (int)(t * 5 + x * 0.3f) * 101);
            c = lerpColor(c, 0xFFD890, on * (0.25f + (g > 0.55f ? 0.6f : 0)) * (1 - d * 0.6f));
          }
          // The breaking crest: a white curl with a darker face just ahead of it.
          float dc = Y - crest;
          if (crestK > 0.15f) {
            float cw = 0.45f + 0.35f * crestK;
            if (fabsf(dc) < cw) c = lerpColor(c, 0xF4FAF8, clamp01((1 - fabsf(dc) / cw) * 1.6f) * clamp01(crestK * 1.6f));
            else if (dc > cw && dc < cw + 0.9f) c = lerpColor(c, 0x0E4A64, 0.45f * crestK);
          }
          // Foam where the water runs up the sand.
          float ff = Y - (front - 0.7f);
          if (ff > 0) {
            float lace = vnoise(X * 1.6f + t * 0.15f, Y * 2.2f);
            c = lerpColor(c, 0xF4F8F0, clamp01(ff / 0.6f) * (0.6f + 0.4f * fresh) * (0.7f + 0.3f * lace));
          }
        } else {
          // The sand, warm and grainy, darker where the sea has just been.
          float k = clamp01((Y - 10) / 6);
          c = lerpColor(lerpColor(0xE8C494, 0xD8AC78, k), 0xC89C68, fwHash(x * 7 + y * 13 + 800) * 0.6f);
          c = lerpColor(c, 0xF4DCB0, clamp01(fsin(X * 0.8f + Y * 2.6f) - 0.6f) * 0.5f);  // wind ripples
          float wet = clamp01(1 - (Y - front) / 0.9f) * 0.75f + (Y < 12.2f ? 0.2f : 0);
          c = lerpColor(c, 0x8A6E52, clamp01(wet) * 0.6f);
        }
      }
      fb[y][x] = c;
    }
  softGlow(SUNX, SUNY, 6.5f, 0x5A2A14, 1.2f);

  // A sailboat drifting along the horizon.
  float bx = pmod(t * 0.07f + 4, 22) - 3;
  cap(bx - 0.7f, HZN - 0.05f, bx + 0.7f, HZN - 0.05f, 0.28f, 0.2f, 0x2A2440);
  cap(bx + 0.05f, HZN - 0.3f, bx + 0.15f, HZN - 1.9f, 0.45f, 0.06f, 0xF4ECE4);
  // A gull now and then, gliding and flapping across the sky.
  float gp = pmod(t, 26);
  if (gp < 13) {
    float gx = -2 + gp * 1.55f, gy = 1.8f + 0.6f * fsin(gp * 0.5f);
    float fl = gp < 4 || (gp > 8 && gp < 10) ? fsin(t * 7) : 0.2f;
    cap(gx, gy, gx - 1, gy - 0.3f - fl * 0.5f, 0.17f, 0.1f, 0x3A2C4C);
    cap(gx, gy, gx + 1, gy - 0.3f - fl * 0.5f, 0.17f, 0.1f, 0x3A2C4C);
  }

  // The umbrella's shadow and a few shells on the sand.
  const float UX = 12.3f, UY = 10.4f, UR = 2.5f;  // canopy centre, its half-width
  for (int y = floorf(nx(12.8f)); y <= ceilf(nx(15.4f)); y++)
    for (int x = floorf(nx(UX - 1.5f)); x <= ceilf(nx(UX + 4)); x++) {
      float e = 1 - sqrtf(sqf((cx(x) - UX - 0.6f) / 2.4f) + sqf((cx(y) - 14.6f) / 0.9f));
      blendPx(x, y, 0x6A4A34, clamp01(e * 2.5f) * 0.45f);
    }
  if (S > 1) {
    blendPx(nx(3.8f), nx(14.6f), 0xF8D4C8, 0.9f), blendPx(nx(3.8f) + 1, nx(14.6f), 0xE0A898, 0.8f);
    blendPx(nx(8.6f), nx(13.2f), 0xFFF0E0, 0.8f);
    blendPx(nx(6.2f), nx(15.4f), 0xE8B0A0, 0.8f);
  }
  // Sand blown along the beach in the gusts.
  for (int i = 0; i < 7; i++) {
    float h = fwHash(i * 7 + 900), h2 = fwHash(i * 7 + 901);
    float px = pmod(t * (4 + h * 3) + h * 40, 24) - 4, py = 11.8f + h2 * 3.8f + 0.25f * fsin(t * 3 + i);
    float a = clamp01((gust - 0.45f) * 2.5f) * 0.6f;
    if (a > 0) cap(px - 1.2f, py + 0.1f, px, py, 0.1f, 0.18f, 0xFFEAC4, a);
  }

  // A deck chair beside the umbrella, striped blue and white.
  for (int k = 0; k < 6; k++) {  // the seat, from the foot toward the back
    float a0 = k / 6.0f, a1 = (k + 1) / 6.0f;
    cap(lerpf(11.6f, 8.6f, a0), 13.7f, lerpf(11.6f, 8.6f, a1), 13.7f, 0.3f, 0.3f, k & 1 ? 0xE8E8F0 : 0x2E58B4);
  }
  for (int k = 0; k < 4; k++) {  // the reclined back
    float a0 = k / 4.0f, a1 = (k + 1) / 4.0f;
    cap(lerpf(8.6f, 7.8f, a0), lerpf(13.7f, 11.6f, a0), lerpf(8.6f, 7.8f, a1), lerpf(13.7f, 11.6f, a1), 0.3f, 0.3f, k & 1 ? 0xE8E8F0 : 0x2E58B4);
  }
  cap(8.9f, 13.9f, 9.0f, 14.9f, 0.13f, 0.13f, 0x9A9AA4), cap(11.3f, 13.9f, 11.4f, 14.9f, 0.13f, 0.13f, 0x9A9AA4);
  // The umbrella: a pole and a red and white canopy that ruffles in the wind.
  float lean = 0.25f * gust;
  cap(UX + 0.5f, 15.4f, UX + lean, UY - 1, 0.2f, 0.16f, 0xD8D0C8);
  for (int y = floorf(nx(UY - 2.6f)); y <= ceilf(nx(UY + 0.9f)); y++)
    for (int x = floorf(nx(UX - UR - 0.6f)); x <= ceilf(nx(UX + UR + 0.6f)); x++) {
      float X = cx(x) - UX - lean, Y = cx(y) - UY;
      float rx = X / UR;
      // The scalloped hem flaps with the gusts.
      float hem = 0.35f * (1 - fabsf(pmod(rx * 2.5f + 0.5f, 1) - 0.5f) * 2) + gust * 0.22f * fsin(t * 9 + X * 2.2f);
      float top = -2.1f * sqrtf(clamp01(1 - rx * rx));
      float a = clamp01((fabsf(rx) < 1 ? min(Y - top, hem - Y) : -1) * S + 0.5f);
      if (a <= 0) continue;
      int stripe = (int)floorf(atan2f(X, Y + 2.3f) / 0.36f + 8) & 1;
      uint32_t c = stripe ? 0xF0E8E0 : 0xD42630;
      c = lerpColor(c, 0x400810, clamp01(rx * 0.45f + 0.15f));  // shade away from the sun
      if (Y > hem - 0.45f) c = lerpColor(c, 0x400810, 0.3f);  // the underside of the hem
      blendPx(x, y, c, a);
    }
  cap(UX + lean, UY - 2.1f, UX + lean, UY - 2.6f, 0.18f, 0.12f, 0xD8D0C8);

  // The palm tree, leaning over the beach and bending with the wind.
  float sway = gust * 0.7f + 0.18f * fsin(t * 1.9f) * gust;
  float px0 = 1.7f, py0 = 16.6f, px1 = 0.9f, py1 = 9.5f, px2 = 2.9f + sway * 0.3f, py2 = 4.2f;
  float lx = px0, ly = py0;
  for (int k = 1; k <= 12; k++) {
    float u = k / 12.0f, v = 1 - u;
    float qx = v * v * px0 + 2 * v * u * px1 + u * u * px2, qy = v * v * py0 + 2 * v * u * py1 + u * u * py2;
    float r = lerpf(0.75f, 0.42f, u);
    cap(lx, ly, qx, qy, r, r, k & 1 ? 0x5A3820 : 0x6E4828);
    if (S > 1) cap(lx + r * 0.5f, ly, qx + r * 0.5f, qy, r * 0.35f, r * 0.35f, 0x9A6A3A, 0.7f);  // the sunlit side
    lx = qx, ly = qy;
  }
  // Fronds: each arcs out, droops at the tip and is pushed along by the wind.
  static const float FA[7] = {-2.95f, 2.55f, -2.1f, -1.05f, -0.25f, 0.55f, 1.6f}, FL[7] = {3.6f, 3.4f, 3.0f, 3.2f, 4.0f, 3.6f, 2.6f};
  for (int i = 0; i < 7; i++) {
    float a = FA[i], L = FL[i] * (S > 1 ? 1 : 0.9f);
    float wind = gust * 0.8f + gust * 0.3f * fsin(t * 3.3f + i * 1.7f);
    float qx = px2, qy = py2;
    for (int k = 1; k <= 6; k++) {
      float s = L * k / 6.0f, f = s * s / L;
      float nxp = px2 + fcos(a) * s + wind * f * 0.6f, nyp = py2 + fsin(a) * s + 0.85f * f - wind * f * 0.15f;
      float r = S > 1 ? lerpf(0.42f, 0.12f, k / 6.0f) : lerpf(0.55f, 0.35f, k / 6.0f);
      uint32_t c = lerpColor(0x1C4A22, 0x3E8A34, k / 6.0f);
      cap(qx, qy, nxp, nyp, r, r * 0.8f, c);
      if (S > 1 && k > 1) {  // leaflets hanging from both sides
        float dx = nxp - qx, dy = nyp - qy, dl = sqrtf(dx * dx + dy * dy) + 1e-4f;
        float lx2 = -dy / dl, ly2 = dx / dl, ll = 0.7f * (1 - k / 7.0f) + 0.3f;
        cap(nxp, nyp, nxp + lx2 * ll + dx * 0.3f, nyp + ly2 * ll + 0.35f, 0.13f, 0.07f, 0x2A6A2A, 0.6f);
        cap(nxp, nyp, nxp - lx2 * ll + dx * 0.3f, nyp - ly2 * ll + 0.35f, 0.13f, 0.07f, 0x2A6A2A, 0.6f);
      }
      qx = nxp, qy = nyp;
    }
  }
  // Coconuts in the crown.
  cap(px2 - 0.35f, py2 + 0.45f, px2 - 0.35f, py2 + 0.45f, 0.38f, 0.38f, 0x3A2812);
  cap(px2 + 0.4f, py2 + 0.55f, px2 + 0.4f, py2 + 0.55f, 0.34f, 0.34f, 0x4A3418);
  gammaAll();
}

// ---- Hourglass: sand pours through a glass in a wooden frame; when it has
// all run through, the hourglass turns over smoothly and starts again --------
void fxHourglass() {
  float t = tsec;
  const float RUN = 20, HOLD = 1.2f, TURN = 1.8f;
  float p = pmod(t, RUN + HOLD + TURN), fill = clamp01(p / RUN);  // how much sand has fallen
  // Inner half-width of the glass at a row: two round bulbs and a narrow neck.
  auto halfW = [](float y) {
    float d = fabsf(y - 7.5f);
    return d < 0.6f ? 0.5f : 0.5f + 4.0f * fsin(clamp01((d - 0.6f) / 6.2f) * PI * 0.62f);
  };
  auto bg = [](int x, int y) {  // a warm, dim glow behind
    float k = clamp01(1 - sqrtf(sqf(cx(x) - 7.5f) + sqf(cx(y) - 7.5f)) / 11);
    return lerpColor(0x0A0604, 0x3A2412, k * k);
  };
  // How many pixels of sand each row holds, worked out once.
  static float area[MAXN];
  static bool ready = false;
  if (!ready) {
    for (int y = 0; y < PW; y++) {  // in 16ths, whatever the canvas
      area[y] = 0;
      for (int x = 0; x < PW; x++) area[y] += clamp01(halfW(y) - fabsf(x - 7.5f) + 0.5f);
    }
    ready = true;
  }
  float total = area[3] * 0.4f + area[4] + area[5] + area[6] + area[7];
  // Fill the top bulb from the neck upwards, and the bottom from the base up.
  float topAmt[MAXN] = {0}, botAmt[MAXN] = {0}, v = total * (1 - fill);
  for (int y = 7; y >= 1 && v > 0; y--) topAmt[y] = min(1.0f, v / area[y]), v -= area[y];
  v = total * fill;
  for (int y = 14; y >= 8 && v > 0; y--) botAmt[y] = min(1.0f, v / area[y]), v -= area[y];
  int surface = 15;  // the top row of the pile below
  for (int y = 8; y <= 14; y++)
    if (botAmt[y] > 0) { surface = y; break; }

  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) fb[y][x] = bg(x, y);
  for (int py = S; py < 15 * S; py++) {
    int y = py * SK;  // the row in 16ths, for the sand amounts
    float w = halfW(S > 1 ? cx(py) : y);
    for (int px = 0; px < W; px++) {
      float ax = fabsf(cx(px) - 7.5f), inside = clamp01((w - ax) * S + 0.5f);
      // The glass: a faint tint inside, and the walls catching the light.
      blendPx(px, py, 0x34505E, inside * 0.5f);
      float wall = clamp01(1.2f - fabsf(ax - w - 0.6f) * 1.3f * S);
      blendPx(px, py, 0xA8D4EC, wall * 0.9f);
      if (inside <= 0) continue;
      // Sand: the top drains from the middle into a funnel; the bottom heaps up in the middle.
      float a = 0;
      if (y <= 7 && topAmt[y] > 0) a = topAmt[y] >= 1 ? 1 : clamp01((ax - (1 - topAmt[y]) * w) * S + 0.5f);
      if (y >= 8 && botAmt[y] > 0) a = botAmt[y] >= 1 ? 1 : clamp01((botAmt[y] * (w + 0.5f) - ax) * S + 0.5f);
      if (a <= 0) continue;
      uint32_t c = lerpColor(0xE8B868, 0xC08848, fwHash(px * 17 + py * 31 + 870));
      if (cx(px) < 7.5f - w * 0.4f) c = lerpColor(c, 0xF8D890, 0.3f);  // the lit side
      if ((y <= 7 && (y == 1 || topAmt[y - 1] <= 0)) || (y >= 8 && y == surface)) c = lerpColor(c, 0xFFE0A0, 0.35f);  // the top layer
      blendPx(px, py, c, a * inside);
    }
  }
  // The thin falling stream, grains glinting as they drop.
  if (fill > 0 && fill < 1) {
    blendPxU(7, 7, 0xE8B868, 0.8f), blendPxU(8, 7, 0xE8B868, 0.5f);
    int mid = 7.5f * S;  // the pixel just right of the middle
    for (int y = 8 * S; y < surface * S; y++) {
      float g = fwHash(y * 7 + (int)(t * 24) * 13);
      blendPx(S > 1 ? mid - (g < 0.4f) : 7 + (g > 0.7f), y, lerpColor(0xD8A050, 0xFFF0C0, g), 0.55f + 0.45f * g);
    }
    if (fwHash((int)(t * 10) + 880) > 0.6f) blendPxU(7 + (fwHash((int)(t * 10) + 881) > 0.5f ? 2 : -1), surface - 1, 0xE8B868, 0.5f);
  }
  // Light glinting on the glass.
  for (int y = 2 * S; y < 14 * S; y++) {
    int r = y * SK;
    if (r == 6 || r == 7 || r == 8 || r == 9) continue;
    blendPx(roundf(nx(7.5f - halfW(cx(y)) + 0.6f)), y, 0xE0F4FF, 0.55f);
  }
  // The wooden frame: turned posts and two end caps.
  for (int y = 1; y < 15; y++) {
    bool bead = y == 3 || y == 7 || y == 8 || y == 12;
    setPxU(1, y, bead ? 0x9A6030 : 0x5A3418), setPxU(14, y, bead ? 0x7A4824 : 0x4A2A12);
  }
  if (S > 1)  // round the posts: lit on their left edge
    for (int y = S; y < 15 * S; y++) blendPx(2, y, 0xC08850, 0.35f), blendPx(29, y, 0xA07040, 0.3f);
  for (int x = 0; x < PW; x++) {
    uint32_t c = x == 0 || x == 15 ? 0x4A2810 : lerpColor(0x9A5C28, 0x6A3C18, x / 15.0f);
    setPxU(x, 0, c), setPxU(x, 15, c);
  }
  // The turn: the whole hourglass rotates half a turn, smoothly sampled.
  if (p > RUN + HOLD) {
    float ang = PI * smooth01((p - RUN - HOLD) / TURN), ca = fcos(ang), sa = fsin(ang);
    static uint32_t tmp[MAXN][MAXN];
    memcpy(tmp, fb, sizeof(tmp));
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float m = (W - 1) / 2.0f, dx = x - m, dy = y - m, sx = m + dx * ca + dy * sa, sy = m - dx * sa + dy * ca;
        int x0 = floorf(sx), y0 = floorf(sy);
        float fx = sx - x0, fy = sy - y0;
        uint32_t b = bg(x, y);
        auto at = [&](int xx, int yy) { return xx < 0 || yy < 0 || xx >= W || yy >= H ? b : tmp[yy][xx]; };
        fb[y][x] = lerpColor(lerpColor(at(x0, y0), at(x0 + 1, y0), fx), lerpColor(at(x0, y0 + 1), at(x0 + 1, y0 + 1), fx), fy);
      }
  }
  gammaAll();
}

// ---- Breathing Guide: grow while you breathe in (4 s), shrink while you
// breathe out (6 s). Runs on real time, whatever the speed setting. --------
void fxBreatheGuide() {
  float s = pmod(millis() / 1000.0f, 10);
  float k = s < 4 ? smooth01(s / 4) : 1 - smooth01((s - 4) / 6);
  float r = 1.8f + 5.2f * k;
  uint32_t c = lerpColor(0x30A0C0, 0xA080F0, k);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float d = sqrtf((cx(x) - 7.5f) * (cx(x) - 7.5f) + (cx(y) - 7.5f) * (cx(y) - 7.5f));
      float inside = clamp01((r - d) * S + 0.5f);
      float halo = clamp01(1 - (d - r) / 2.5f) * 0.25f;
      uint32_t bg = lerpColor(0x000204, scale(c, 40, 40, 40), halo * 4);
      fb[y][x] = lerpColor(bg, lerpColor(c, 0xFFFFFF, clamp01(1 - d / r) * 0.35f), inside);
    }
  gammaAll();
}

// ---- Halloween: a spooky night in the graveyard. A big moon with clouds
// drifting over it, a twisted tree and a tombstone, rolling fog, a glowing
// jack-o'-lantern, bats flitting past the moon, a ghost floating by now and
// then, and the odd flash of lightning -------------------------------------
const char *const JACK[] = {
  "....S....",
  "..OODOO..",
  ".OOODOOO.",
  "OFFODOFFO",
  "OOOOFOOOO",
  "OFFFFFFFO",
  ".OFOOOFO.",
  "..OODOO..",
};
const char *const SPOOKY_TREE[] = {
  "X...X.",
  ".X.X..",
  "..XX.X",
  "..X.X.",
  "..XX..",
  "..X...",
  "..X...",
  ".XX...",
  "XXXX..",
};

// The four-panel Halloween, drawn at 32x32 with the same story: a rounder
// moon with real craters, a ghost with a face, bats with wings, a drawn tree,
// a rounded tombstone and a ribbed pumpkin with a carved grin.
void fxHalloween32() {
  float t = tsec, dt = min(sdt(), 0.05f);
  float lp = pmod(t, 23), flash = 0;
  if (lp > 22.2f && lp < 22.35f) flash = 1;
  else if (lp > 22.5f && lp < 22.6f) flash = 0.6f;
  for (int y = 0; y < H; y++) {
    uint32_t c = lerpColor(lerpColor(0x1C0C40, 0x6A2E86, cx(y) / 13.0f), 0xC8C0FF, flash * 0.6f);
    for (int x = 0; x < W; x++) fb[y][x] = c;
  }
  for (int i = 0; i < 12; i++) {
    float sx = fwHash(i * 7 + 300) * 16, sy = fwHash(i * 7 + 301) * 7;
    if (sx > 6.5f && sy < 7.5f) continue;
    float tw = 0.5f + 0.5f * fsin(t * (1.5f + i * 0.3f) + i * 2);
    blendPx(sx * S, sy * S, 0xE0D8FF, (0.25f + 0.5f * tw) * (i < 6 ? 1 : 0.6f));
  }
  // The moon: glow, a soft terminator and shaded craters.
  const float MX = 11.5f, MY = 3.6f, MRAD = 2.7f;
  static const float CR[][3] = {{10.6f, 2.5f, 0.75f}, {12.7f, 4.6f, 0.95f}, {10.5f, 5.0f, 0.45f}, {12.6f, 2.3f, 0.4f}, {11.5f, 3.8f, 0.3f}};
  for (int y = 0; y < 10 * S; y++)
    for (int x = 4 * S; x < W; x++) {
      float u = (x + 0.5f) * SK, v = (y + 0.5f) * SK, d = sqrtf(sqf(u - MX) + sqf(v - MY));
      if (d > MRAD) {
        float g = clamp01(1 - (d - MRAD) / 4.5f);
        blendPx(x, y, 0xB088C0, g * g * 0.45f);
      }
      float cov = clamp01((MRAD - d) * S + 0.5f);
      if (cov <= 0) continue;
      uint32_t c = lerpColor(0xFFF4D0, 0xE8D4A8, clamp01((u - MX + v - MY) / (2 * MRAD) + 0.35f));
      for (auto &k : CR) {
        float cd = sqrtf(sqf(u - k[0]) + sqf(v - k[1])) / k[2];
        if (cd < 1) c = lerpColor(c, 0xC8B080, 0.55f * (1 - cd * cd) + 0.15f);  // a soft dish
        if (cd > 0.7f && cd < 1.25f && u + v > k[0] + k[1]) c = lerpColor(c, 0xFFFCE8, 0.3f);  // its sunlit rim
      }
      blendPx(x, y, c, cov);
    }
  float ccx = pmod(t * 1.1f, 30) - 7;
  for (int y = 2 * S; y < 7 * S; y++)
    for (int x = 0; x < W; x++) {
      float u = (x + 0.5f) * SK - 0.5f, v = (y + 0.5f) * SK - 0.5f;
      float a = clamp01(1 - fabsf(v - 4.2f - 0.4f * fsin(u * 0.8f) - 0.25f * fsin(u * 2.1f + t)) / 1.3f) * clamp01(1 - fabsf(u - ccx) / 5.5f);
      blendPx(x, y, 0x584870, a * 0.7f);
    }
  // Bats with flapping wings.
  static const char *const BAT[2][4] = {{"X.......X", "XX.X.X.XX", ".XXXXXXX.", "....X...."},
                                        {"...X.X...", ".XXXXXXX.", "XX..X..XX", "X.......X"}};
  for (int i = 0; i < 3; i++) {
    float bp = pmod(t + i * 4.3f, 13) / 5.5f;
    if (bp > 1) continue;
    bool left = i & 1;
    float bx = left ? lerpf(-2, 18, bp) : lerpf(18, -2, bp);
    float by = 2.5f + i * 1.6f + 1.4f * fsin(bp * 9 + i);
    int up = (int)(t * 9 + i) % 2, ox = roundf(bx * S) - 4, oy = roundf(by * S) - 2;
    for (int r = 0; r < 4; r++)
      for (int c = 0; c < 9; c++)
        if (BAT[up][r][c] == 'X') blendPx(ox + c, oy + r, 0x08040C, 1);
  }
  // The ghost, see-through and wavy, with dark eyes and an "oo" mouth.
  float gp = pmod(t, 19);
  if (gp < 10) {
    bool rightward = (int)(t / 19) % 2 == 0;
    float gx = rightward ? lerpf(-4, 20, gp / 10) : lerpf(20, -4, gp / 10), gy = 6 + 1.3f * fsin(t * 2.2f);
    float lean = rightward ? -0.3f : 0.3f, look = rightward ? 0.4f : -0.4f;
    for (int y = (int)((gy - 4) * S); y <= (int)((gy + 6) * S); y++)
      for (int x = (int)((gx - 4) * S); x <= (int)((gx + 4) * S); x++) {
        int n = 0;
        for (int k = 0; k < 4; k++) {
          float px = (x + 0.25f + (k & 1) * 0.5f) * SK, py = (y + 0.25f + (k >> 1) * 0.5f) * SK;
          float sx = px - gx - lean * (py - gy);
          bool head = sqf(sx) + sqf(py - gy) < 6.8f;
          float bottom = gy + 3.6f + 0.6f * fsin(px * 2.2f + t * 9);
          n += head || (py >= gy && py < bottom && fabsf(sx) < 2.6f);
        }
        if (!n) continue;
        float u = (x + 0.5f) * SK, v = (y + 0.5f) * SK;
        float glow = clamp01(1 - fabsf(u - gx) / 4);
        blendPx(x, y, lerpColor(0xA8B8F0, 0xF4F8FF, glow), n / 4.0f * 0.82f);
        float ex = u - gx - look, ey = v - gy + 0.4f;
        bool eye = sqf((fabsf(ex) - 0.9f) / 0.42f) + sqf(ey / 0.6f) < 1;
        bool mouth = sqf((ex + look * 0.3f) / 0.45f) + sqf((ey - 1.6f) / 0.55f) < 1;
        if (eye || mouth) blendPx(x, y, 0x100818, mouth ? 0.7f : 0.95f);
      }
  }
  // Ground with a gentle rise, and fog light.
  for (int y = 11 * S; y < H; y++)
    for (int x = 0; x < W; x++) {
      float u = (x + 0.5f) * SK, v = (y + 0.5f) * SK, top = 12.2f - 0.5f * fsin(u * 0.35f + 0.6f);
      if (v < top) continue;
      fb[y][x] = lerpColor(v < top + 0.6f ? 0x1E1228 : 0x10081A, 0xC8C0FF, flash * 0.25f);
    }
  // The twisted tree, drawn as tapered strokes.
  const uint32_t TREE = 0x06030A;
  capsule(2.4f, 16, 2.6f, 9, 0.9f, 0.45f, TREE);
  capsule(2.6f, 9.2f, 3.4f, 6.2f, 0.45f, 0.3f, TREE);
  capsule(3.4f, 6.2f, 4.6f, 4.6f, 0.3f, 0.15f, TREE);
  capsule(4.6f, 4.6f, 4.3f, 3.6f, 0.15f, 0.08f, TREE);
  capsule(2.7f, 8.0f, 1.4f, 5.6f, 0.3f, 0.15f, TREE);
  capsule(1.4f, 5.6f, 0.4f, 4.4f, 0.15f, 0.08f, TREE);
  capsule(3.0f, 7.4f, 5.3f, 6.4f, 0.22f, 0.1f, TREE);
  capsule(5.3f, 6.4f, 6.0f, 6.9f, 0.1f, 0.06f, TREE);
  capsule(2.2f, 15.2f, 0.3f, 16.2f, 0.45f, 0.2f, TREE);
  capsule(2.8f, 15.2f, 4.2f, 16.2f, 0.4f, 0.2f, TREE);
  // A rounded tombstone, moonlit on one side, with a cross.
  for (int y = 9 * S; y < 13 * S; y++)
    for (int x = 3 * S; x < 8 * S; x++) {
      float u = (x + 0.5f) * SK, v = (y + 0.5f) * SK;
      float d = v < 10.5f ? sqrtf(sqf(u - 5.5f) + sqf(v - 10.5f)) - 1.45f : fabsf(u - 5.5f) - 1.45f;
      float cov = clamp01(0.5f - d * S);
      if (cov <= 0 || v > 12.6f) continue;
      blendPx(x, y, u > 6.4f ? 0x4A4860 : 0x6A6884, cov);
      if ((fabsf(u - 5.5f) < 0.26f && v > 10.0f && v < 12.1f) || (fabsf(v - 10.75f) < 0.26f && fabsf(u - 5.5f) < 0.8f))
        blendPx(x, y, 0x302E40, 0.85f);
    }
  static float flick = 1;
  flick = constrain(flick + rnd(-0.18f, 0.18f) * dt * 30, 0.55f, 1.0f);
  for (int y = 9 * S; y < H; y++)
    for (int x = 3 * S; x < W; x++) {
      float d = sqrtf(sqf(cx(x) - 11) + sqf((cx(y) - 13) * 1.4f));
      blendPx(x, y, 0xFF7010, clamp01(1 - d / 6) * 0.35f * flick);
    }
  for (int y = 10 * S; y < H; y++)
    for (int x = 0; x < W; x++) {
      float u = cx(x), v = cx(y);
      float f = 0.5f + 0.25f * fsin(u * 0.7f + t * 0.9f + v) + 0.25f * fsin(u * 0.31f - t * 0.5f + v * 2.1f);
      blendPx(x, y, 0x9080B8, f * clamp01((v - 9.0f) / 3.5f) * 0.65f);
    }
  // The jack-o'-lantern: ribbed and round, with a carved, flickering face.
  const float PX = 11.5f, PY = 12.4f, PRX = 4.3f, PRY = 3.5f;
  uint32_t lit = bScale(lerpColor(0xFFB020, 0xFFF4A0, flick - 0.45f), 0.7f + 0.3f * flick);
  capsule(11.4f, 9.4f, 11.9f, 8.2f, 0.35f, 0.25f, 0x2A7020);
  for (int y = 8 * S; y < H; y++)
    for (int x = 7 * S; x < W; x++) {
      float u = (x + 0.5f) * SK, v = (y + 0.5f) * SK;
      float q = (u - PX) / PRX, r = (v - PY) / PRY, d = sqrtf(q * q + r * r);
      float cov = clamp01((1 - d) * PRY * S + 0.5f);
      if (cov <= 0) continue;
      float rib = fabsf(fsin(q * 4.2f));
      uint32_t col = lerpColor(0xC04800, 0x7A2400, clamp01(0.55f * (1 - rib) + fabsf(q) * 0.5f + max(0.0f, r) * 0.4f));
      col = lerpColor(col, 0xFF8A30, clamp01(0.5f - (q + 0.4f) * (q + 0.4f) - (r + 0.5f) * (r + 0.5f)) * 0.8f);
      float m = (u - PX) / 3.3f;
      bool face = inTri(u, v, 8.5f, 12.1f, 10.3f, 12.1f, 9.7f, 10.7f) || inTri(u, v, 14.5f, 12.1f, 12.7f, 12.1f, 13.3f, 10.7f) ||
                  inTri(u, v, 11.0f, 13.1f, 12.0f, 13.1f, 11.5f, 12.4f) ||
                  (fabsf(m) < 1 && v > 13.5f - 0.7f * m * m && v < 14.7f - 0.5f * m * m &&
                   !(u > 9.7f && u < 10.4f && v < 14.0f) && !(u > 12.6f && u < 13.3f && v > 14.2f));
      blendPx(x, y, face ? lit : col, cov);
    }
  gammaAll();
}

void fxHalloween() {
  if (S > 1) return fxHalloween32();
  float t = tsec, dt = min(sdt(), 0.05f);
  // Lightning: a rare double flash.
  float lp = pmod(t, 23), flash = 0;
  if (lp > 22.2f && lp < 22.35f) flash = 1;
  else if (lp > 22.5f && lp < 22.6f) flash = 0.6f;
  // The sky, purple near the horizon.
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) fb[y][x] = lerpColor(lerpColor(0x1C0C40, 0x6A2E86, y / 13.0f), 0xC8C0FF, flash * 0.6f);
  // A few stars.
  for (int i = 0; i < 6; i++) {
    int sx = fwHash(i * 7 + 300) * 16, sy = fwHash(i * 7 + 301) * 6;
    if (sx > 7 && sy < 7) continue;  // not over the moon
    float tw = 0.5f + 0.5f * fsin(t * (1.5f + i * 0.3f) + i * 2);
    bBlend(sx, sy, 0xE0D8FF, 0.25f + 0.5f * tw);
  }
  // The moon with a soft glow and a few craters.
  const float MOONX = 11.5f, MOONY = 3.6f, MOONR = 2.7f;
  for (int y = 0; y < 10; y++)
    for (int x = 5; x < W; x++) {
      float d = sqrtf(sqf(x + 0.5f - MOONX) + sqf(y + 0.5f - MOONY));
      if (d > MOONR + 0.5f) {
        float g = bClamp(1 - (d - MOONR) / 4.5f);
        bBlend(x, y, 0xB088C0, g * g * 0.45f);
        continue;
      }
      uint32_t c = 0xFFF0C8;
      if (sqf(x - 10.6f) + sqf(y - 2.4f) < 0.6f || sqf(x - 12.6f) + sqf(y - 4.6f) < 0.9f || (x == 10 && y == 5)) c = 0xD8C8A0;
      bBlend(x, y, c, bClamp(MOONR + 0.5f - d));
    }
  // A thin cloud slides across the moon.
  float cx = pmod(t * 1.1f, 30) - 7;
  for (int y = 2; y < 7; y++)
    for (int x = 0; x < W; x++) {
      float a = bClamp(1 - fabsf(y - 4.2f - 0.4f * fsin(x * 0.8f)) / 1.3f) * bClamp(1 - fabsf(x - cx) / 5.5f);
      bBlend(x, y, 0x584870, a * 0.7f);
    }
  // Bats flit past the moon, flapping.
  for (int i = 0; i < 3; i++) {
    float bp = pmod(t + i * 4.3f, 13) / 5.5f;  // each crosses for 5.5 s out of 13
    if (bp > 1) continue;
    bool left = i & 1;
    float bx = left ? lerpf(-2, 18, bp) : lerpf(18, -2, bp);
    float by = 2.5f + i * 1.6f + 1.4f * fsin(bp * 9 + i);
    int ix = roundf(bx), iy = roundf(by), up = (int)(t * 9 + i) % 2;
    uint32_t bc = 0x08040C;
    bBlend(ix, iy, bc, 1);
    bBlend(ix - 1, iy, bc, 1), bBlend(ix + 1, iy, bc, 1);
    bBlend(ix - 2, iy + (up ? -1 : 1), bc, 1), bBlend(ix + 2, iy + (up ? -1 : 1), bc, 1);
  }
  // The ghost: every so often it drifts across, see-through and wavy.
  float gp = pmod(t, 19);
  if (gp < 10) {
    bool rightward = (int)(t / 19) % 2 == 0;
    float gx = rightward ? lerpf(-4, 20, gp / 10) : lerpf(20, -4, gp / 10), gy = 6 + 1.3f * fsin(t * 2.2f);
    float lean = rightward ? -0.3f : 0.3f;
    for (int y = (int)gy - 4; y <= (int)gy + 6; y++)
      for (int x = (int)gx - 4; x <= (int)gx + 4; x++) {
        int n = 0;
        for (int k = 0; k < 4; k++) {
          float px = x + 0.25f + (k & 1) * 0.5f, py = y + 0.25f + (k >> 1) * 0.5f;
          float sx = px - gx - lean * (py - gy);
          bool head = sqf(sx) + sqf(py - gy) < 6.8f;
          float bottom = gy + 3.6f + 0.6f * fsin(px * 2.2f + t * 9);
          bool body = py >= gy && py < bottom && fabsf(sx) < 2.6f;
          n += head || body;
        }
        if (!n) continue;
        float glow = bClamp(1 - fabsf(x + 0.5f - gx) / 4);
        bBlend(x, y, lerpColor(0xA8B8F0, 0xF4F8FF, glow), n / 4.0f * 0.82f);
      }
    int ex = roundf(gx - 0.5f + (rightward ? 0.4f : -0.4f)), ey = roundf(gy - 0.7f);
    bBlend(ex - 1, ey, 0x100818, 0.95f), bBlend(ex + 1, ey, 0x100818, 0.95f);
    bBlend(ex, ey + 2, 0x100818, 0.7f);
  }
  // The ground, the twisted tree and a tombstone, in silhouette.
  for (int y = 12; y < H; y++)
    for (int x = 0; x < W; x++) fb[y][x] = lerpColor(y == 12 ? 0x1A0E22 : 0x10081A, 0xC8C0FF, flash * 0.25f);
  for (int r = 0; r < 9; r++)
    for (int c = 0; c < 6; c++)
      if (SPOOKY_TREE[r][c] == 'X') fb[4 + r][c] = 0x06030A;
  for (int y = 9; y < 13; y++)
    for (int x = 4; x < 7; x++) {
      if (y == 9 && x != 5) continue;
      fb[y][x] = x == 6 ? 0x4A4860 : 0x6A6884;  // moonlit on one side
    }
  bBlend(5, 11, 0x302E40, 0.8f);  // a carved line
  // The jack-o'-lantern, its face flickering with candlelight.
  static float flick = 1;
  flick = constrain(flick + rnd(-0.18f, 0.18f) * dt * 30, 0.55f, 1.0f);
  const int JX = 7, JY = 8;
  // Its light spills onto the ground and fog around it.
  for (int y = 9; y < H; y++)
    for (int x = 3; x < W; x++) {
      float d = sqrtf(sqf(x - 11) + sqf((y - 13) * 1.4f));
      bBlend(x, y, 0xFF7010, bClamp(1 - d / 6) * 0.35f * flick);
    }
  // Fog rolling along the ground.
  for (int y = 10; y < H; y++)
    for (int x = 0; x < W; x++) {
      float f = 0.5f + 0.25f * fsin(x * 0.7f + t * 0.9f + y) + 0.25f * fsin(x * 0.31f - t * 0.5f + y * 2.1f);
      bBlend(x, y, 0x9080B8, f * bClamp((y - 9.0f) / 3.5f) * 0.65f);
    }
  for (int r = 0; r < 8; r++)
    for (int c = 0; c < 9; c++) {
      char k = JACK[r][c];
      if (k == '.') continue;
      int x = JX + c, y = JY + r;
      uint32_t col;
      if (k == 'S') col = 0x2A7020;
      else if (k == 'F') col = lerpColor(0xFFB020, 0xFFF4A0, flick - 0.45f);
      else {
        float side = fabsf(c - 4) / 4.5f;  // rounder: darker at the sides and bottom
        col = lerpColor(k == 'D' ? 0x7A2400 : 0xB03C00, 0x401000, side * 0.6f + (r == 7 ? 0.3f : r == 1 ? 0.15f : 0));
      }
      if (k == 'F') col = bScale(col, 0.7f + 0.3f * flick);
      fb[y][x] = col;
    }
  gammaAll();
}

// ---- Hearts: a big glossy heart beats in the middle, sending out soft rings
// of light, while little hearts float up around it. Every so often it swells,
// bursts into a shower of tiny hearts and grows back ------------------------
inline bool inHeart(float u, float v) {
  float a = u * u + v * v - 1;
  return a * a * a - u * u * v * v * v <= 0;
}
// A smooth heart centred on (hx, hy), about 2.3 * hs wide (all in 16ths).
void drawHeart(float hx, float hy, float hs, uint32_t c, float alpha, bool shade) {
  if (hs < 0.4f || alpha <= 0) return;
  int x0 = max(0, (int)floorf((hx - 1.2f * hs) * S)), x1 = min(W - 1, (int)ceilf((hx + 1.2f * hs) * S));
  int y0 = max(0, (int)floorf((hy - 1.1f * hs - 1) * S)), y1 = min(H - 1, (int)ceilf((hy + 1.2f * hs) * S));
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      int n = 0, m = S > 1 ? 2 : 3;  // smaller pixels need fewer samples
      for (int k = 0; k < m * m; k++) {
        float u = ((x + (k % m + 0.5f) / m) * SK - hx) / hs, v = (hy - (y + (k / m + 0.5f) / m) * SK) / hs + 0.15f;
        n += inHeart(u, v);
      }
      if (!n) continue;
      uint32_t col = c;
      if (shade) {
        float u = ((x + 0.5f) * SK - hx) / hs, v = (hy - (y + 0.5f) * SK) / hs + 0.15f;
        float lit = clamp01(0.45f - u * 0.3f + v * 0.45f);
        col = lerpColor(bScale(c, 0.42f), c, lit);
        float spec = clamp01(1 - (sqf(u + 0.5f) + sqf(v - 0.62f)) / 0.09f);
        col = lerpColor(col, 0xFFE4EE, spec * 0.9f);
      }
      blendPx(x, y, col, alpha * n / (float)(m * m));
    }
}

struct Floater { float x, y, v, s, phase; uint32_t c; } hearts[7];
struct HeartBit { float x, y, vx, vy, life, s; uint32_t c; } heartBits[22];
void fxHearts() {
  static const uint32_t COLORS[] = {0xFF2050, 0xFF70B0, 0xC040FF, 0xFF3070, 0xFF90C8};
  auto spawn = [](Floater &h, bool anywhere) {
    h.s = rnd(1.1f, 2.1f), h.x = rnd(2, 14), h.y = anywhere ? rnd(0, 18) : 16 + 2 * h.s + rnd(0, 4);
    h.v = 1.2f + h.s * 0.9f, h.phase = rnd(0, 6.28f), h.c = COLORS[random(5)];
  };
  static int lastCycle = -1;
  if (fxFresh) {
    for (auto &h : hearts) spawn(h, true);
    for (auto &b : heartBits) b.life = 0;
    lastCycle = (int)(tsec / 14);
  }
  float t = tsec, dt = min(sdt(), 0.05f);
  // A warm glow behind, with soft blurry lights drifting slowly.
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float d = sqrtf(sqf(cx(x) - 7.5f) + sqf(cx(y) - 7.5f));
      fb[y][x] = lerpColor(0x8A1A5A, 0x220830, clamp01(d / 11));
    }
  for (int i = 0; i < 6; i++) {
    float bx = pmod(fwHash(i * 5 + 1) * 22 + t * (0.25f + 0.3f * fwHash(i * 5 + 2)), 24) - 4;
    float by = fwHash(i * 5 + 3) * 16 + 1.5f * fsin(t * 0.4f + i), br = 1.6f + 1.6f * fwHash(i * 5 + 4);
    uint32_t bc = i % 2 ? 0xFF80C0 : 0xC070FF;
    for (int y = max(0, (int)((by - br - 1) * S)); y <= min(H - 1, (int)((by + br + 1) * S)); y++)
      for (int x = max(0, (int)((bx - br - 1) * S)); x <= min(W - 1, (int)((bx + br + 1) * S)); x++) {
        float d = sqrtf(sqf((x + 0.5f) * SK - bx) + sqf((y + 0.5f) * SK - by));
        blendPx(x, y, bc, clamp01(1 - d / br) * 0.1f);
      }
  }
  // The big heart's beat: a strong "lub" then a softer "dub".
  float ph = pmod(t, 1.05f);
  float pulse = 0.13f * expf(-sqf(ph / 0.07f)) + 0.08f * expf(-sqf((ph - 0.24f) / 0.07f));
  // Every 14 s it swells, bursts and grows back.
  int cyc = (int)(t / 14);
  float p = pmod(t, 14), k = 1, whiten = 0;
  if (p > 11 && p < 11.5f) k = 1 + (p - 11) * 0.7f, whiten = (p - 11) * 1.1f, pulse = 0;
  else if (p >= 11.5f && p < 12.2f) k = 0;
  else if (p >= 12.2f && p < 13.4f) {
    float g = (p - 12.2f) / 1.2f;  // grows back with a little overshoot
    k = 1 + 2.2f * powf(g - 1, 3) + 1.2f * powf(g - 1, 2);
  }
  if (cyc != lastCycle && p >= 11.5f) {
    lastCycle = cyc;
    for (int i = 0; i < 22; i++) {
      HeartBit &b = heartBits[i];
      float a = i * 6.2832f / 22 + rnd(-0.15f, 0.15f), v = rnd(5, 11);
      b = {7.5f + fcos(a) * 2.5f, 7.5f + fsin(a) * 2.5f, fcos(a) * v, fsin(a) * v - 2, 1, rnd(0.9f, 1.4f), COLORS[random(5)]};
    }
  }
  // Little hearts float up behind, swaying; smaller ones are fainter and slower.
  for (auto &h : hearts) {
    h.y -= h.v * dt;
    if (h.y < -2 * h.s - 1) spawn(h, false);
    float a = 0.35f + 0.35f * (h.s - 1.1f);
    drawHeart(h.x + 1.1f * fsin(t * 1.6f + h.phase), h.y, h.s, h.c, a, false);
  }
  // Rings of light pulse out from the heart on each beat.
  if (k > 0.5f && p < 11) {
    float rp = clamp01(ph / 0.9f), rr = 4.5f + rp * 7;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) {
        float d = sqrtf(sqf((x + 0.5f) * SK - 7.5f) + sqf((y + 0.5f) * SK - 7.7f));
        blendPx(x, y, 0xFF80B0, clamp01(1 - fabsf(d - rr) * (S > 1 ? 1.4f : 1)) * (1 - rp) * 0.3f);
      }
  }
  // The big heart itself, with a soft glow around it.
  if (k > 0.05f) {
    float hs = 3.9f * k * (1 + pulse);
    softGlow(7.5f, 7.6f, hs * 1.6f, 0xFF3070, 0.35f + pulse * 2);
    drawHeart(7.5f, 7.6f, hs, lerpColor(0xFF1848, 0xFFE0EC, whiten), 1, true);
  }
  // The burst: tiny hearts fly out, slow down and fade.
  for (auto &b : heartBits) {
    if (b.life <= 0) continue;
    b.vx *= 1 - 1.6f * dt, b.vy = b.vy * (1 - 1.6f * dt) + 3 * dt;
    b.x += b.vx * dt, b.y += b.vy * dt, b.life -= dt * 0.55f;
    if (b.life > 0) drawHeart(b.x, b.y, b.s, b.c, min(1.0f, b.life * 1.5f), false);
  }
  // A few sparkles twinkle here and there.
  for (int i = 0; i < 5; i++) {
    float tw = fsin(t * 2.3f + i * 2.1f);
    if (tw < 0.7f) continue;
    int slot = (int)((t * 2.3f + i * 2.1f) / 6.2832f);
    int sx = fwHash(i * 31 + slot * 7) * W, sy = fwHash(i * 31 + slot * 7 + 1) * H;
    blendPx(sx, sy, 0xFFF0F8, (tw - 0.7f) / 0.3f);
    if (S > 1) {  // a little four-point star on the big canvas
      float g = (tw - 0.7f) / 0.3f * 0.45f;
      blendPx(sx - 1, sy, 0xFF90C8, g), blendPx(sx + 1, sy, 0xFF90C8, g);
      blendPx(sx, sy - 1, 0xFF90C8, g), blendPx(sx, sy + 1, 0xFF90C8, g);
    }
  }
  gammaAll();
}

// ---- A tiny 3x5 font for numbers and greeting-card words -----------------
// Each glyph is five rows of three bits (left pixel = 4).
const uint8_t *glyph3x5(char ch) {
  static const uint8_t DIG[10][5] = {{7, 5, 5, 5, 7}, {2, 6, 2, 2, 7}, {7, 1, 7, 4, 7}, {7, 1, 7, 1, 7}, {5, 5, 7, 1, 1},
                                     {7, 4, 7, 1, 7}, {7, 4, 7, 5, 7}, {7, 1, 2, 2, 2}, {7, 5, 7, 5, 7}, {7, 5, 7, 1, 7}};
  static const uint8_t LET[26][5] = {
    {2, 5, 7, 5, 5}, {6, 5, 6, 5, 6}, {7, 4, 4, 4, 7}, {6, 5, 5, 5, 6}, {7, 4, 6, 4, 7}, {7, 4, 6, 4, 4},  // A-F
    {7, 4, 5, 5, 7}, {5, 5, 7, 5, 5}, {7, 2, 2, 2, 7}, {1, 1, 1, 5, 7}, {5, 5, 6, 5, 5}, {4, 4, 4, 4, 7},  // G-L
    {5, 7, 7, 5, 5}, {6, 5, 5, 5, 5}, {7, 5, 5, 5, 7}, {6, 5, 6, 4, 4}, {7, 5, 5, 7, 1}, {6, 5, 6, 5, 5},  // M-R
    {7, 4, 7, 1, 7}, {7, 2, 2, 2, 2}, {5, 5, 5, 5, 7}, {5, 5, 5, 5, 2}, {5, 5, 7, 7, 5}, {5, 5, 2, 5, 5},  // S-X
    {5, 5, 2, 2, 2}, {7, 1, 2, 4, 7}};                                                                    // Y-Z
  static const uint8_t SP[5] = {0, 0, 0, 0, 0}, EX[5] = {2, 2, 2, 0, 2}, HT[5] = {0, 5, 7, 7, 2};
  if (ch >= '0' && ch <= '9') return DIG[ch - '0'];
  if (ch >= 'A' && ch <= 'Z') return LET[ch - 'A'];
  if (ch == '!') return EX;
  if (ch == '*') return HT;  // a little heart
  return SP;
}
// Draws one character at (x, y), each font pixel s x s screen pixels.
// Draws one character with its top-left at canvas pixel (X, Y), each font
// pixel n x n. On the big canvas the letters are rounded with EPX, so curves
// and diagonals look smooth instead of blocky.
void glyphPx(char ch, int X, int Y, uint32_t c, int n, float a) {
  const uint8_t *g = glyph3x5(ch);
  auto on = [&](int r, int k) { return r >= 0 && r < 5 && k >= 0 && k < 3 && (g[r] & (4 >> k)); };
  bool smooth = S > 1 && n >= 2;
  for (int r = -1; r <= 5; r++)
    for (int k = -1; k <= 3; k++) {
      bool me = on(r, k);
      if (!me && !smooth) continue;
      for (int dy = 0; dy < n; dy++)
        for (int dx = 0; dx < n; dx++) {
          bool px = me;
          int vy = dy == 0 ? -1 : dy == n - 1 ? 1 : 0, vx = dx == 0 ? -1 : dx == n - 1 ? 1 : 0;
          if (smooth && vy && vx) {
            bool B = on(r + vy, k), D = on(r, k + vx), F = on(r, k - vx), Hn = on(r - vy, k);
            if (B == D && B != F && D != Hn) px = B;
          }
          if (px) blendPx(X + k * n + dx, Y + r * n + dy, c, a);
        }
    }
}
// Draws one character at (x, y) in 16ths, each font pixel s 16ths wide.
void drawGlyph(char ch, int x, int y, uint32_t c, int s = 1, float a = 1) { glyphPx(ch, x * S, y * S, c, s * S, a); }
// A dot at (x, y) in 16ths: one pixel on the small canvas; on the big one a
// 2x2 dot that moves in half steps, so it glides.
inline void dotU(float x, float y, uint32_t c, float a) {
  if (S == 1) return blendPx(roundf(x), roundf(y), c, a);
  int n = S, X = roundf(x * S), Y = roundf(y * S);
  for (int j = 0; j < n; j++)
    for (int i = 0; i < n; i++) blendPx(X + i, Y + j, c, a);
}
// A point of light in 16ths (a pixel spans x..x+1), shared between pixels.
inline void addAAC(float x, float y, uint32_t c) { addAA(x * S - 0.5f, y * S - 0.5f, c); }
// A message scrolling right to left over a dark band at the top, in rainbow
// letters (or one colour). p is 0..1 through the scroll.
void scrollBanner(const char *msg, float p, uint32_t c = 0, float band = 0.6f) {
  int len = strlen(msg);
  float sx = lerpf(16, -4.0f * len - 1, p);
  int n = S;
  for (int y = 0; y < 7 * n; y++)
    for (int x = 0; x < W; x++) blendPx(x, y, 0x08020A, band * (y >= 6 * n ? 0.5f : 1));
  for (int i = 0; i < len; i++) {
    int gx = roundf(sx * n) + i * 4 * n;  // half-step scrolling on the big canvas
    if (gx < -3 * n || gx > W - 1) continue;
    uint32_t col = c ? c : Adafruit_NeoPixel::ColorHSV((uint16_t)(i * 4500 + tsec * 9000), 190, 255);
    glyphPx(msg[i], gx, n, col, n, 1);
  }
}

// ---- Shared fireworks: rockets that climb and burst into rings, willows
// and two-colour peonies, each with a bright flash where it bursts ---------
struct FwRocket { float x, y, vy, ty; uint32_t c; bool on; } fwRockets[4];
struct FwSpark { float x, y, vx, vy, life, fade; uint32_t c; } fwSparks[120];
struct FwFlash { float x, y, life; uint32_t c; } fwFlashes[4];
static const uint32_t PARTY[] = {0xFF3040, 0x40FF60, 0x40A0FF, 0xFFD020, 0xFF50E0, 0x40FFF0, 0xFF8020};

void fwBurst(float x, float y, uint32_t c, int kind) {
  uint32_t c2 = PARTY[esp_random() % 7];
  int n = kind == 1 ? 26 : 34;
  for (auto &f : fwFlashes)
    if (f.life <= 0) {
      f = {x, y, 1, c};
      break;
    }
  int made = 0;
  for (auto &s : fwSparks) {
    if (s.life > 0) continue;
    float a = made * 6.2832f / n + rnd(-0.08f, 0.08f);
    float v = kind == 0 ? rnd(6.2f, 6.8f) : kind == 1 ? rnd(3, 5.5f) : rnd(3.5f, 7.5f);  // ring, willow, peony
    uint32_t col = kind == 1 ? 0xFFC050 : kind == 2 && (made & 1) ? c2 : c;
    s = {x, y, fcos(a) * v, fsin(a) * v, 1, kind == 1 ? 0.45f : 0.75f, col};
    if (++made >= n) break;
  }
}
// Moves and draws everything; returns how brightly the bursts light the scene.
float fwStep(float dt, bool launch, float &nextAt, float now, uint32_t &lightC) {
  if (launch && now > nextAt) {
    for (auto &r : fwRockets)
      if (!r.on) {
        r = {rnd(2.5f, 13.5f), 16, rnd(12, 16), rnd(2.5f, 6.5f), PARTY[esp_random() % 7], true};
        break;
      }
    nextAt = now + rnd(0.55f, 1.0f);
  }
  for (auto &r : fwRockets) {
    if (!r.on) continue;
    r.y -= r.vy * dt;
    addAAC(r.x, r.y, 0xFFF0D0);
    if (S > 1) addAAC(r.x, r.y + 0.6f, 0xC06020), addAAC(r.x, r.y + 1.2f, 0x803010), addAAC(r.x, r.y + 1.8f, 0x401808);
    else blendPx(roundf(r.x), roundf(r.y) + 1, 0xFF9040, 0.6f), blendPx(roundf(r.x), roundf(r.y) + 2, 0xA04010, 0.3f);
    if (r.y <= r.ty) r.on = false, fwBurst(r.x, r.y, r.c, esp_random() % 3);
  }
  float light = 0;
  for (auto &f : fwFlashes) {
    if (f.life <= 0) continue;
    f.life -= dt * 4;
    if (f.life > 0) softGlow(f.x, f.y, 4.5f, lerpColor(f.c, 0xFFFFFF, 0.5f), f.life * 1.5f), light += f.life * 0.6f, lightC = f.c;
  }
  for (auto &s : fwSparks) {
    if (s.life <= 0) continue;
    float drag = s.fade < 0.6f ? 2.2f : 1.4f;  // willows hang and droop
    s.vx *= 1 - drag * dt, s.vy = s.vy * (1 - drag * dt) + (s.fade < 0.6f ? 3.5f : 5) * dt;
    s.x += s.vx * dt, s.y += s.vy * dt, s.life -= dt * s.fade;
    if (s.life <= 0) continue;
    float k = s.life * s.life;
    uint32_t c = lerpColor(s.c, 0xFFFFFF, clamp01((s.life - 0.85f) * 5));
    if (s.life < 0.35f && fwHash((uint32_t)(s.x * 7 + s.y * 13) + (uint32_t)(tsec * 20)) > 0.5f) k *= 0.3f;  // crackle as it dies
    addAAC(s.x, s.y, bScale(c, k));
    addAAC(s.x - s.vx * 0.07f, s.y - s.vy * 0.07f, bScale(s.c, k * 0.5f));
    addAAC(s.x - s.vx * 0.14f, s.y - s.vy * 0.14f, bScale(s.c, k * 0.2f));
    if (S > 1) addAAC(s.x - s.vx * 0.035f, s.y - s.vy * 0.035f, bScale(s.c, k * 0.7f));  // a finer trail
  }
  return clamp01(light);
}
void fwReset() {
  for (auto &s : fwSparks) s.life = 0;
  for (auto &r : fwRockets) r.on = false;
  for (auto &f : fwFlashes) f.life = 0;
}

// ---- New Year card: countdown over the city, midnight fireworks with the
// new year in gold, a champagne toast with "HAPPY NEW YEAR", then a
// fireworks finale ----------------------------------------------------------
struct NyBubble { float x, y, v; } nyBubbles[10];
struct NyConfetti { float x, y, v, ph; uint32_t c; } nyConfetti[16];

void nyCity(float t, float light, uint32_t lightC, float flash) {
  int n = S;
  for (int x = 0; x < W; x++) {
    int u = x / n;  // the 16th column this pixel is in
    int h = 3 + (int)(fwHash(u / 2 + 40) * 4) + (u / 2 == 3 ? 3 : 0);
    if (u == 7) h++;  // a little spire
    int top = (16 - h) * n;
    if (n > 1 && u == 7) top += x % 2 ? 1 : 0;  // a pointed spire on the big canvas
    for (int y = top; y < H; y++) {
      uint32_t c = lerpColor((u / 2) % 2 ? 0x2A2448 : 0x201A3A, lightC, light * 0.35f + flash * 0.3f);
      if (n > 1 && (x == (u / 2) * 2 * n) && y > top) c = bScale(c, 0.7f);  // the edge of each building
      bool win = n > 1 ? x % 2 == 1 && (y - top) % 3 == 2 && fwHash(x * 31 + y * 7) > 0.5f
                       : (x % 2 == 0) && (y - top) % 2 == 1 && fwHash(x * 31 + y * 7) > 0.55f;
      if (win) c = lerpColor(0x705018, 0xFFD060, 0.5f + 0.5f * fsin(t * 0.7f + x * 3 + y));
      fb[y][x] = c;
    }
  }
}
// The big-canvas flute: a tapered glass bowl with a curved rim, champagne
// with a foamy top, a thin stem and a round foot, all at full detail.
void nyFlute32(float x, float tilt, float fill) {
  float cxg = x + 1.5f, level = 11 - fill * 5.6f;
  for (int y = 4 * S; y < 15 * S; y++)
    for (int px = (x - 2) * S; px < (x + 5) * S; px++) {
      float v = (y + 0.5f) * SK, u = (px + 0.5f) * SK - cxg - (v < 8 ? tilt * (8 - v) / 3 : 0);
      if (v < 11) {  // the bowl
        float hw = 1.55f - 0.55f * sqf((v - 5) / 6);
        float cov = clamp01((hw - fabsf(u)) * S + 0.5f);
        if (cov <= 0 || v < 5) continue;
        bool wall = fabsf(u) > hw - SK * 1.1f || v > 10.5f;
        uint32_t c = v >= level ? lerpColor(0xF0C040, 0xD89020, (v - level) / 5) : 0x2A3050;
        if (v >= level && v < level + 0.5f) c = 0xFFF4D0;  // foam
        if (wall) c = lerpColor(c, 0xA0B0D8, 0.6f);
        if (u < -0.6f && u > -1.0f && v > 5.6f && v < 9) c = lerpColor(c, 0xFFFFFF, 0.5f);  // a glint
        blendPx(px, y, c, cov * (wall ? 0.9f : 0.95f));
      } else if (v < 14) {
        if (fabsf(u) < 0.3f) blendPx(px, y, 0xA0B0D0, 0.85f);  // the stem
      } else if (fabsf(u) < 1.5f - (v - 14) * 0.3f) blendPx(px, y, 0xB0C0E0, 0.85f);  // the foot
    }
}
void nyFlute(float x, float tilt, float fill) {
  if (S > 1) return nyFlute32(x, tilt, fill);
  // A champagne flute: a tall bowl of fizz on a thin stem.
  int ix = roundf(x);
  for (int y = 5; y <= 10; y++)
    for (int dx = 0; dx < 3; dx++) {
      int px = ix + dx + (y < 7 ? (int)roundf(tilt) : 0);
      bool wall = dx != 1 || y == 10;
      uint32_t c = y >= 11 - fill * 5 ? lerpColor(0xE8B030, 0xFFE890, (y - 5) / 6.0f * 0.5f + 0.25f) : 0x2A3050;
      if (wall && !(y >= 11 - fill * 5)) c = 0x8090B8;
      blendPx(px, y, c, wall ? 0.85f : 0.95f);
    }
  blendPx(ix, 5, 0xE0F0FF, 0.7f);  // a glint on the rim
  for (int y = 11; y <= 13; y++) blendPx(ix + 1, y, 0xA0B0D0, 0.85f);
  for (int dx = 0; dx < 3; dx++) blendPx(ix + dx, 14, 0xB0C0E0, 0.85f);
}

void fxNewYear() {
  // The card opens on the old year for 2 s, then counts down to the new one.
  const float LEN = 26, INTRO = 2;
  static int lastCycle = -1;
  static bool boomed;
  static float nextRocket;
  float t = tsec, dt = min(sdt(), 0.05f), p = pmod(t, LEN + INTRO) - INTRO;
  int cyc = (int)(t / (LEN + INTRO));
  if (fxFresh || cyc != lastCycle) {
    lastCycle = cyc, boomed = false, nextRocket = 4.6f;
    fwReset();
    for (auto &c : nyConfetti) c.y = 99;
    for (auto &b : nyBubbles) b = {rnd(0, 3), rnd(6, 11), rnd(1.5f, 3)};
  }
  // The year comes from the panel's internet clock, so it moves on by itself
  // every year. From July on the card counts down to next year (e.g. 2026 ->
  // 2027); from January to June it replays the year that just began.
  time_t now = time(nullptr);
  struct tm tmv;
  localtime_r(&now, &tmv);
  int year = tmv.tm_year + 1900;
  if (year < 2024) year = 2027;  // only until the clock has been set
  else if (tmv.tm_mon >= 6) year++;
  char ys[6], old[6];
  snprintf(ys, sizeof(ys), "%d", year % 10000);
  snprintf(old, sizeof(old), "%d", (year - 1) % 10000);
  bool toast = p >= 12.5f && p < 19.5f;
  float flash = p > 4 && p < 4.6f ? 1 - (p - 4) / 0.6f : 0;
  uint32_t lightC = 0xFFFFFF;

  if (!toast) {
    // ---- The city: countdown, midnight and fireworks ----
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) fb[y][x] = lerpColor(lerpColor(0x050320, 0x26144E, cx(y) / 15.0f), 0xFFF0D0, flash * 0.7f);
    for (int i = 0; i < 9 * S; i++) {
      int sx = fwHash(i * 11 + 500) * W, sy = fwHash(i * 11 + 501) * 9 * S;
      blendPx(sx, sy, 0xD0D8FF, 0.25f + 0.35f * (0.5f + 0.5f * fsin(t * 2 + i * 1.7f)));
    }
    if (p >= 4 && !boomed) {
      boomed = true;
      fwBurst(4.5f, 6, 0xFFD040, 0), fwBurst(11.5f, 5.5f, 0xFF4080, 2);
      for (auto &c : nyConfetti) c = {rnd(0, 16), rnd(-10, -1), rnd(1.5f, 3), rnd(0, 6.28f), PARTY[esp_random() % 7]};
    }
    float light = fwStep(dt, p > 4.6f && p < LEN - 1.5f && !(p > 11.5f && p < 20), nextRocket, p, lightC);
    nyCity(t, light, lightC, flash);
    // The old year, in cool silver, fading away as the countdown begins.
    if (p < 1.2f) {
      float a = clamp01((p + INTRO) / 0.5f) * clamp01((1.2f - p) / 0.5f);
      for (int i = 0; i < 4; i++)
        drawGlyph(old[i], i * 4, 1, lerpColor(0x9098C0, 0xE0E8FF, 0.5f + 0.5f * fsin(t * 2 - i)), 1, a);
    }
    // Countdown: big numbers that pop in, with a ring of light on each beat.
    if (p >= 1 && p < 4) {
      int n = 3 - (int)(p - 1);
      float f = (p - 1) - (int)(p - 1);
      float a = f < 0.12f ? f / 0.12f : 1 - clamp01((f - 0.65f) / 0.35f);
      float rr = 2 + f * 9;
      for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
          float d = sqrtf(sqf((x + 0.5f) * SK - 8) + sqf((y + 0.5f) * SK - 7));
          blendPx(x, y, 0xFFC060, clamp01(1 - fabsf(d - rr) * S * 0.75f) * (1 - f) * 0.35f);
        }
      softGlow(8, 7, 6, 0x402010, a);
      drawGlyph('0' + n, 5, 2, lerpColor(0xFFFFFF, 0xFFC040, f), 2, a);
    }
    // The year in shimmering gold, with a sparkle running along it.
    if (p >= 4.1f) {
      float a = clamp01((p - 4.1f) / 0.5f) * clamp01((LEN - 0.5f - p) / 0.8f);
      for (int i = 0; i < 4; i++) {
        float sh = 0.5f + 0.5f * fsin(t * 4 - i * 0.9f);
        drawGlyph(ys[i], i * 4, 1, lerpColor(0xFF9810, 0xFFF4C0, sh), 1, a);
      }
      float sp = pmod(t * 6, 22) - 3;
      if (sp >= 0 && sp < 16) blendPx(roundf(sp * S), (1 + fwHash((int)(t * 6)) * 5) * S, 0xFFFFFF, a);
    }
  } else {
    // ---- The toast: two flutes clink, bubbles rise, "HAPPY NEW YEAR" ----
    float q = p - 12.5f;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) fb[y][x] = lerpColor(0x1A0C30, 0x3A1A3A, cx(y) / 15.0f);
    for (int i = 0; i < 7; i++) {  // warm party lights, out of focus
      float bx = fwHash(i * 9 + 50) * 16, by = 4 + fwHash(i * 9 + 51) * 11;
      softGlow(bx, by, 2.2f, i % 2 ? 0x503810 : 0x401838, 0.5f + 0.5f * fsin(t * 1.3f + i));
    }
    float meet = ease(clamp01((q - 0.4f) / 1.2f)) - 0.25f * ease(clamp01((q - 2) / 0.6f));
    float lx = lerpf(-4, 4.5f, meet), rx = lerpf(17, 8.5f, meet);
    float tilt = clamp01((q - 0.8f) / 0.8f);
    nyFlute(lx, tilt, 0.75f);
    nyFlute(rx, -tilt, 0.75f);
    // Bubbles fizz up in both glasses.
    for (int i = 0; i < 10; i++) {
      NyBubble &b = nyBubbles[i];
      b.y -= b.v * dt;
      if (b.y < 6) b.y = 10.5f, b.x = rnd(0, 3);
      float gx = (i < 5 ? lx : rx) + 0.5f + b.x * 0.6f;
      if (S > 1) blendPx(roundf(gx * S), roundf(b.y * S), 0xFFF8D0, 0.8f);  // tiny bubbles
      else blendPx(roundf(gx), roundf(b.y), 0xFFF8D0, 0.7f);
    }
    // Clink! A burst of sparkle where the rims touch.
    float ck = q - 1.6f;
    if (ck > 0 && ck < 1.2f) {
      float a = 1 - ck / 1.2f, cxp = (lx + rx) / 2 + 1.5f;
      softGlow(cxp, 5, 3.5f, 0xFFE0A0, a * 1.2f);
      for (int k = 0; k < 8; k++) {
        float an = k * 0.785f, r = 1 + ck * 4;
        addAAC(cxp + fcos(an) * r, 5 + fsin(an) * r, bScale(0xFFF0C0, a));
      }
    }
    if (q > 1.8f && q < 6.8f) scrollBanner("HAPPY NEW YEAR!", (q - 1.8f) / 5, 0, 0.45f);
    float f = clamp01(min(q / 0.4f, (7 - q) / 0.5f));  // fade in and out of the toast
    if (f < 1) fadeAll(f * 255, f * 255, f * 255);
  }
  // Confetti after midnight.
  for (auto &c : nyConfetti) {
    if (c.y > 20 || toast) continue;
    c.y += c.v * dt, c.ph += dt * 5;
    dotU(c.x + 0.8f * fsin(c.ph * 0.5f), c.y, c.c, 0.4f + 0.5f * fabsf(fsin(c.ph)));
    if (c.y > 16 && p < 10) c.y = rnd(-4, -1), c.x = rnd(0, 16);
  }
  gammaAll();
}

// ---- Birthday card: the lights are off and the candles are lit one by
// one. A wish twinkles, a puff of breath blows them out, then the lights
// come on, party poppers burst and "HAPPY BIRTHDAY!" scrolls by ----------
struct BdBit { float x, y, vx, vy, life; uint32_t c; } bdBits[48];

void fxBirthday() {
  const float LEN = 22;
  static int lastCycle = -1;
  static bool popped;
  float t = tsec, dt = min(sdt(), 0.05f), p = pmod(t, LEN);
  int cyc = (int)(t / LEN);
  static const uint32_t COL[] = {0xFF3050, 0x40A0FF, 0xFFD020, 0x40E060, 0xC050FF, 0xFF8020};
  if (fxFresh || cyc != lastCycle) {
    lastCycle = cyc, popped = false;
    for (auto &b : bdBits) b.life = 0;
  }
  const int CX[3] = {5, 8, 11};
  // Candles: lit one by one, then blown out in turn.
  float fl[3];
  for (int i = 0; i < 3; i++) {
    float on = 0.6f + i * 0.45f, off = 7.6f + i * 0.25f;
    fl[i] = clamp01((p - on) / 0.25f) * (p < off ? 1 : 0);
  }
  float lit = (fl[0] + fl[1] + fl[2]) / 3;
  // The room light: dark at first, on after the candles go out, off at the end.
  float room = clamp01((p - 8.7f) / 0.3f) * clamp01((LEN - 0.4f - p) / 0.6f);
  for (int y = 0; y < 14 * S; y++)
    for (int x = 0; x < W; x++) {
      bool dot = S > 1 ? (x + 3 * (y / 4)) % 6 == 0 && y % 4 == 1 : (x + y) % 4 == 0 && y % 2 == 0;
      if (S > 1 && y % 8 == 6) dot = true;  // a stripe in the wallpaper
      uint32_t wall = dot ? 0x6A2858 : 0x5A2050;
      uint32_t dark = lerpColor(0x0C0410, 0x3A1408, lit * clamp01(1 - sqrtf(sqf(cx(x) - 8) + sqf(cx(y) - 6)) / 10));
      fb[y][x] = lerpColor(dark, wall, room);
    }
  for (int y = 14 * S; y < H; y++)
    for (int x = 0; x < W; x++) {
      bool grain = S > 1 ? (x * 3 + y * 7) % 11 < 2 : (x + y) % 5 == 0;
      fb[y][x] = lerpColor(0x1A0C06, grain ? 0x5A3010 : 0x7A4420, max(room, lit * 0.5f));
    }
  // Balloons bobbing at the sides, tied to the table.
  struct { float x, y; uint32_t c; } BL[2] = {{1.8f, 4 + 0.6f * fsin(t * 1.3f)}, {14.2f, 3.5f + 0.6f * fsin(t * 1.1f + 2)}};
  BL[0].c = 0xFF3060, BL[1].c = 0x40A0FF;
  float bk = max(room, lit * 0.6f);
  for (auto &b : BL) {
    for (int y = (int)((b.y - 3) * S); y <= (int)((b.y + 3.5f) * S); y++)
      for (int x = (int)((b.x - 2.5f) * S); x <= (int)((b.x + 2.5f) * S); x++) {
        float u = (x + 0.5f) * SK, v = (y + 0.5f) * SK;
        float d = sqf((u - b.x) / 1.6f) + sqf((v - b.y) / (v > b.y ? 2.1f - 0.25f * (v - b.y) : 2.1f));
        if (S > 1 && fabsf(u - b.x) < 0.35f - (v - b.y - 2.1f) * 0.3f && v > b.y + 1.8f && v < b.y + 2.6f) d = 0;  // the knot
        if (d > 1.2f) continue;
        uint32_t c = lerpColor(bScale(b.c, 0.5f), b.c, clamp01(0.7f - (u - b.x) * 0.3f - (v - b.y) * 0.25f));
        if (sqf(u - (b.x - 0.6f)) + sqf(v - (b.y - 0.9f)) < (S > 1 ? 0.2f : 0.35f)) c = lerpColor(c, 0xFFFFFF, 0.7f);
        blendPx(x, y, bScale(c, 0.25f + 0.75f * bk), clamp01((1.2f - d) * 3 * S));
      }
    for (int y = (int)((b.y + 2.5f) * S); y < 14 * S; y++)
      blendPx(roundf((b.x + 0.4f * fsin(t * 2 + y * SK)) * S), y, 0xB0A0B0, 0.4f * bk + 0.1f);
  }
  // The cake: two tiers on the table, iced, dripping and sprinkled.
  float ck = 0.35f + 0.65f * max(room, lit * 0.85f);
  float puff = clamp01((p - 7.2f) / 0.4f) * (p < 8.6f ? 1 : 0);
  if (S > 1) {
    // Two round-edged tiers with icing that drips down the sides, sprinkles,
    // striped candles and teardrop flames.
    for (int y = 15; y < 30; y++)
      for (int x = 3; x < 29; x++) {
        bool top = y < 20;
        if (top && (x < 8 || x > 23)) continue;
        int L = top ? 8 : 4, R = top ? 23 : 28, T = top ? 15 : 20;
        if ((x == L || x == R) && y == T) continue;  // rounded corners
        float drip = (top ? 1.5f : 2.2f) + 1.3f * fabsf(fsin(x * 1.3f + (top ? 2 : 0)));
        uint32_t c = y - T < drip ? 0xFFF4F0 : (y == 24 || y == 25) ? 0xE85890 : top ? ((x / 2) % 2 ? 0xFFE0EC : 0xFFB0D0) : 0xFF80B0;
        if (y - T >= drip && y != 24 && y != 25 && fwHash(x * 13 + y * 7 + 900) > 0.86f) c = COL[(x + y) % 6];
        if (x == L || x == R) c = bScale(c, 0.78f);
        fb[y][x] = bScale(c, ck);
      }
    for (int i = 0; i < 3; i++) {
      int x = CX[i] * 2;
      for (int y = 10; y < 15; y++)
        for (int k = 0; k < 2; k++) fb[y][x + k] = bScale((y + k + i) % 3 == 0 ? 0x60C0FF : 0xFFFFFF, max(ck, 0.6f));
      if (fl[i] > 0) {
        float f = fl[i] * (0.82f + 0.18f * fsin(t * 17 + i * 5) * fsin(t * 7.3f + i));
        float lean = puff > 0.3f ? 1.2f : 0.25f * fsin(t * 5 + i);
        softGlow(CX[i], 3, 2.4f, 0x803010, f * 0.7f);
        blendPx(x, 9, 0x281808, 0.6f), blendPx(x + 1, 9, 0x281808, 0.6f);  // the wick
        drawFlame(CX[i], 4.65f, 3.3f + 0.4f * f, 0.95f, lean * 0.6f, clamp01(f * 1.15f), t + i * 2.1f);
      } else if (p > 7.6f && p < 11) {  // a curl of smoke
        float age = p - (7.6f + i * 0.25f);
        if (age > 0 && age < 2.2f)
          for (int k = 0; k < 3; k++) {
            float a2 = age - k * 0.12f;
            if (a2 > 0) addAAC(CX[i] + 0.5f + 0.7f * fsin(a2 * 5), 4.5f - a2 * 2.2f, bScale(0x9A90A0, 0.6f * (1 - age / 2.2f)));
          }
      }
    }
  } else {
  for (int y = 10; y <= 14; y++)
    for (int x = 2; x <= 14; x++) {
      uint32_t c = y == 12 ? 0xE85890 : 0xFF80B0;
      if (x == 2 || x == 14) c = bScale(c, 0.75f);
      if (y != 12 && fwHash(x * 13 + y * 7 + 900) > 0.78f) c = COL[(x + y) % 6];
      fb[y][x] = bScale(c, ck);
    }
  for (int x = 2; x <= 14; x++) fb[10][x] = bScale(0xFFF4F0, ck);
  for (int x : {3, 6, 10, 13}) fb[11][x] = bScale(0xFFF4F0, ck);
  for (int y = 8; y <= 9; y++)
    for (int x = 4; x <= 12; x++) fb[y][x] = bScale(y == 8 ? 0xFFF8F4 : ((x % 2) ? 0xFFE0EC : 0xFFB0D0), ck);
  // Candles and their flames; the flames bend away from the puff.
  for (int i = 0; i < 3; i++) {
    int x = CX[i];
    for (int y = 5; y <= 7; y++) fb[y][x] = bScale((y + i) % 2 ? 0x60C0FF : 0xFFFFFF, max(ck, 0.6f));
    if (fl[i] > 0) {
      float f = fl[i] * (0.82f + 0.18f * fsin(t * 17 + i * 5) * fsin(t * 7.3f + i));
      int lean = puff > 0.3f ? 1 : 0;
      softGlow(x, 3.6f, 4, 0x903810, f * 0.9f);
      blendPx(x, 4, lerpColor(0xFF7010, 0xFFF4B0, f), f);
      blendPx(x + lean, 3, 0xFF9020, f * (0.8f + 0.2f * fsin(t * 11 + i)));
      if (fsin(t * 9 + i * 2) > 0.2f) blendPx(x + lean, 2, 0xFF5010, f * 0.5f);
    } else if (p > 7.6f && p < 11) {  // a curl of smoke
      float age = p - (7.6f + i * 0.25f);
      if (age > 0 && age < 2.2f) blendPx(roundf(x + 0.7f * fsin(age * 5)), roundf(3.5f - age * 2.2f), 0x9A90A0, 0.65f * (1 - age / 2.2f));
    }
  }
  }
  // Make a wish: twinkles drift around the candles.
  if (p > 2.2f && p < 7)
    for (int i = 0; i < 4; i++) {
      float a = t * 1.2f + i * 1.57f;
      float tw = 0.5f + 0.5f * fsin(t * 5 + i * 2);
      if (S > 1) addAAC(8.5f + 5.5f * fcos(a), 4 + 2 * fsin(a), bScale(0xFFF0C0, tw)), addAAC(8.5f + 5.5f * fcos(a - 0.12f), 4 + 2 * fsin(a - 0.12f), bScale(0xFFF0C0, tw * 0.4f));
      else blendPx(roundf(8 + 5.5f * fcos(a)), roundf(3.5f + 2 * fsin(a)), 0xFFF0C0, tw * 0.8f);
    }
  // The puff: wavy lines of breath sweeping in from the left.
  if (puff > 0)
    for (int k = 0; k < 3; k++) {
      float hx = (p - 7.2f) * 16 - k * 3;
      for (int j = 0; j < 3 * S; j++) {
        float u = hx - j * SK;
        blendPx(roundf(u * S), roundf((3.5f + k + 0.6f * fsin(u * (S > 1 ? 1.6f : 1) + j)) * S - 0.5f * S), 0xD0E0FF, 0.45f * (1 - j / (3.0f * S)));
      }
    }
  // Party poppers burst from both corners when the lights come on.
  if (p > 8.8f && !popped) {
    popped = true;
    for (int i = 0; i < 48; i++) {
      bool left = i & 1;
      float a = left ? rnd(-1.45f, -0.75f) : rnd(-2.4f, -1.7f), v = rnd(8, 15);
      bdBits[i] = {left ? 0.5f : 15.5f, 14, fcos(a) * v, fsin(a) * v, 1, COL[esp_random() % 6]};
    }
  }
  for (auto &b : bdBits) {
    if (b.life <= 0) continue;
    b.vx *= 1 - 1.8f * dt, b.vy = b.vy * (1 - 1.8f * dt) + 5 * dt;
    b.x += b.vx * dt, b.y += b.vy * dt, b.life -= dt * 0.14f;
    if (b.y < 16) dotU(b.x + 0.5f * fsin(t * 4 + b.y), b.y, b.c, min(1.0f, b.life * 2) * (0.6f + 0.4f * fsin(t * 9 + b.x * 3)));
  }
  // Bunting overhead, then the message.
  bool message = p > 9.3f && p < 17;
  if (!message && room > 0) {
    if (S > 1) {  // a sagging string of triangle flags
      for (int x = 0; x < W; x++) blendPx(x, roundf(1 + 2.6f * fsin(PI * x / 31.0f)), 0xE0D0C0, 0.6f * room);
      for (int i = 0; i < 7; i++) {
        int fx = 2 + i * 4 + (i > 3), fy = roundf(1 + 2.6f * fsin(PI * fx / 31.0f)) + 1;
        uint32_t c = COL[(i + 1) % 6];
        for (int r = 0; r < 4; r++)
          for (int k = -2 + r / 2; k <= 1 - r / 2; k++) blendPx(fx + k, fy + r, c, room);
      }
    } else {
      for (int x = 0; x < W; x++) blendPx(x, roundf(0.3f + 1.2f * fsin(PI * x / 15.0f)), 0xE0D0C0, 0.6f * room);
      for (int i = 0; i < 4; i++) {
        int fx = 2 + i * 4, fy = roundf(0.3f + 1.2f * fsin(PI * fx / 15.0f)) + 1;
        uint32_t c = COL[(i + 1) % 6];
        blendPx(fx - 1, fy, c, room), blendPx(fx, fy, c, room), blendPx(fx + 1, fy, c, room), blendPx(fx, fy + 1, c, room);
      }
    }
  }
  if (message) scrollBanner("HAPPY BIRTHDAY!", (p - 9.3f) / 7.7f);
  gammaAll();
}

// ---- Anniversary card: under a soft starry sky with rose petals falling,
// two gold rings roll in, spin and link together with a sparkle. A heart
// glows behind them, "HAPPY ANNIVERSARY" scrolls by, then "LOVE" ---------
struct AnPetal { float x, y, v, ph; } anPetals[10];

// A gold ring seen at an angle: spin 0 shows its face, PI/2 shows its edge.
void anRing(float rcx, float rcy, float R, float spin, bool diamond, float t, float alpha) {
  float rx = max(0.6f, R * fabsf(fcos(spin))), ry = R;
  for (int y = (int)((rcy - ry - 2) * S); y <= (int)((rcy + ry + 2) * S); y++)
    for (int x = (int)((rcx - rx - 2) * S); x <= (int)((rcx + rx + 2) * S); x++) {
      float dx = ((x + 0.5f) * SK - rcx) / rx, dy = ((y + 0.5f) * SK - rcy) / ry, d = sqrtf(dx * dx + dy * dy);
      float band = fabsf(d - 1) * min(rx + 0.4f, ry);
      blendPx(x, y, 0x10040A, clamp01(1.9f - band) * 0.7f * alpha);  // a dark edge so the gold stands out
      float a = S > 1 ? clamp01((0.75f - band) * S * 1.4f) : clamp01(1.3f - band * 1.2f);
      if (a <= 0) continue;
      float lit = clamp01(0.55f - dx * 0.35f - dy * 0.45f + 0.25f * fsin(spin * 2));
      blendPx(x, y, lerpColor(0xD08A18, 0xFFF4B0, lit), a * alpha);
    }
  if (diamond && S > 1) {  // a cut stone on its setting, with a twinkle
    int sx = roundf(rcx * S) - 1, sy = roundf((rcy - ry) * S) - 4;
    static const char *const GEM[] = {".XX.", "XWXX", ".XX."};
    for (int r = 0; r < 3; r++)
      for (int c = 0; c < 4; c++)
        if (GEM[r][c] != '.') blendPx(sx + c, sy + r, GEM[r][c] == 'W' ? 0xFFFFFF : 0x90D8FF, alpha);
    blendPx(sx + 1, sy + 3, 0xD08A18, alpha), blendPx(sx + 2, sy + 3, 0xD08A18, alpha);
    float tw = fsin(t * 3.1f);
    if (tw > 0.6f) {
      float k = (tw - 0.6f) / 0.4f * alpha;
      for (int i = 1; i <= 3; i++) {
        float f = k * (1 - i / 4.0f);
        blendPx(sx + 1 - i, sy + 1, 0xFFFFFF, f), blendPx(sx + 2 + i, sy + 1, 0xFFFFFF, f);
        blendPx(sx + 1, sy + 1 - i, 0xFFFFFF, f), blendPx(sx + 2, sy + 1 + i, 0xFFFFFF, f * 0.6f);
      }
    }
  } else if (diamond) {  // a sparkling stone on top
    int sx = roundf(rcx - 0.5f), sy = roundf(rcy - ry - 1.4f);
    blendPx(sx, sy, 0xC8F0FF, alpha);
    float tw = fsin(t * 3.1f);
    if (tw > 0.6f) {
      float k = (tw - 0.6f) / 0.4f * alpha;
      blendPx(sx - 1, sy, 0xFFFFFF, k), blendPx(sx + 1, sy, 0xFFFFFF, k);
      blendPx(sx, sy - 1, 0xFFFFFF, k), blendPx(sx, sy + 1, 0xFFFFFF, k * 0.5f);
    }
  }
}

void fxAnniversary() {
  const float LEN = 24;
  float t = tsec, dt = min(sdt(), 0.05f), p = pmod(t, LEN);
  if (fxFresh)
    for (auto &pt : anPetals) pt = {rnd(0, 16), rnd(-16, 16), rnd(1.2f, 2.2f), rnd(0, 6.28f)};
  // A soft night sky, plum above and rose at the bottom, with twinkling stars.
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) fb[y][x] = lerpColor(0x1A0828, 0x5A1840, cx(y) / 15.0f);
  for (int i = 0; i < 10 * S; i++) {
    int sx = fwHash(i * 13 + 700) * W, sy = fwHash(i * 13 + 701) * 12 * S;
    blendPx(sx, sy, 0xFFE8F0, 0.2f + 0.4f * (0.5f + 0.5f * fsin(t * 1.7f + i * 2.3f)));
  }
  // The heart that glows behind the rings once they meet, beating softly.
  float hk = clamp01((p - 5.6f) / 1.2f) * clamp01((LEN - 0.8f - p) / 1);
  if (hk > 0) {
    float beat = 1 + 0.05f * fsin(t * 4.2f);
    softGlow(8, 8.5f, 8, 0x501028, hk);
    drawHeart(8, 8.8f, 5.6f * beat, 0xB01838, hk * 0.6f, true);
  }
  // The rings roll in from both sides, spinning, and slow as they link.
  float m = ease(clamp01((p - 0.5f) / 4.5f));
  float spinL = (1 - m) * 14 + 0.5f, spinR = -(1 - m) * 14 - 0.5f;
  float bob = p > 5 ? 0.5f * fsin(t * 1.6f) : 0;
  // They settle a little lower while the message scrolls above them.
  float ringsY = 8.6f + 1.4f * clamp01((p - 9.6f) / 0.6f) * (1 - clamp01((p - 18.2f) / 0.6f)) + bob;
  float lx = lerpf(-5, 6.4f, m), rx = lerpf(21, 9.6f, m);
  float ringA = 1 - clamp01((p - 18.5f) / 0.8f);  // they fade away before "LOVE"
  if (ringA > 0) {
    anRing(lx, ringsY + 0.4f, 2.7f, spinL, false, t, ringA);
    anRing(rx, ringsY - 0.2f, 2.9f, spinR, true, t, ringA);
  }
  // The moment they link: a burst of sparkles.
  float lk = p - 5;
  if (lk > 0 && lk < 1.5f) {
    float a = 1 - lk / 1.5f;
    softGlow(8, 8.5f, 5, 0xFFE0B0, a * 1.3f);
    for (int k = 0; k < 10; k++) {
      float an = k * 0.628f + 0.3f, r = 1.5f + lk * 6;
      addAAC(8 + fcos(an) * r, 8.5f + fsin(an) * r, bScale(k % 2 ? 0xFFF0C0 : 0xFF90C0, a));
    }
  }
  // "LOVE" in the heart at the end.
  if (p > 19 && p < LEN - 0.6f) {
    float a = clamp01((p - 19) / 0.6f) * clamp01((LEN - 0.6f - p) / 0.6f);
    const char *w = "LOVE";
    for (int i = 0; i < 4; i++) drawGlyph(w[i], i * 4, 6, lerpColor(0xFFFFFF, 0xFFC0D8, 0.5f + 0.5f * fsin(t * 3 - i)), 1, a);
  }
  // Rose petals drift down, fluttering.
  for (auto &pt : anPetals) {
    pt.y += pt.v * dt, pt.ph += dt * 3;
    if (pt.y > 17) pt.y = rnd(-4, -1), pt.x = rnd(0, 16);
    float x = pt.x + 1.2f * fsin(pt.ph * 0.6f);
    uint32_t pc = lerpColor(0xFF4070, 0xFFA0C0, 0.5f + 0.5f * fsin(pt.ph));
    if (S > 1) {  // a curled petal that turns as it falls
      int X = roundf(x * S), Y = roundf(pt.y * S), w = fsin(pt.ph) > 0 ? 2 : 1;
      for (int i = 0; i < w + 1; i++) blendPx(X + i, Y, pc, 0.8f);
      blendPx(X + (w > 1), Y + 1, bScale(pc, 0.7f), 0.7f);
    } else blendPx(roundf(x), roundf(pt.y), pc, 0.75f);
  }
  if (p > 10.2f && p < 18.4f) scrollBanner("HAPPY ANNIVERSARY *", (p - 10.2f) / 8.2f, 0xFFD8E8, 0.5f);
  gammaAll();
}

// ---- Hot Air Balloons: striped balloons drift slowly across a sunrise sky
// over rolling hills, near ones bigger and faster than far ones. Now and
// then a burner flares, lighting the balloon from inside, and it lifts a
// little. Soft clouds drift by and mist lies between the hills. -----------
void fxBalloons() {
  float t = tsec;
  const float SUNX = 11.5f, SUNY = 10.6f;
  auto cap = [](float ax, float ay, float bx, float by, float ra, float rb, uint32_t c, float a = 1) {
    capsule(ax + 0.5f, ay + 0.5f, bx + 0.5f, by + 0.5f, ra, rb, c, a);
  };
  auto hill = [&](float X, int layer) {  // the top of each hill layer at column X
    static const float HB[3][4] = {{10.6f, 0.9f, 0.35f, 1}, {12.0f, 1.1f, 0.5f, 3}, {13.6f, 0.9f, 0.7f, 7}};
    const float *h = HB[layer];
    return h[0] - h[1] * fsin(X * h[2] * 0.5f + h[3]) - h[1] * 0.5f * fsin(X * h[2] * 1.3f + h[3] * 2);
  };
  // Sky, sun, clouds and hills.
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float X = cx(x), Y = cx(y);
      float k = clamp01(Y / 11);
      // On one panel the sky is deeper, so the balloons stand out more.
      uint32_t top = S > 1 ? 0x3E6CB4 : 0x2A56A8, mid = S > 1 ? 0x9AB0D8 : 0x7A98D0;
      uint32_t c = k < 0.6f ? lerpColor(top, mid, k / 0.6f) : lerpColor(mid, 0xFFC898, (k - 0.6f) / 0.4f);
      float ds = sqrtf(sqf(X - SUNX) + sqf(Y - SUNY));
      if (ds < 1.6f) c = lerpColor(c, 0xFFF2C0, clamp01((1.6f - ds) * S * 1.2f));
      // Soft clouds in two drifting bands.
      for (int b = 0; b < 2; b++) {
        float cy = b ? 6.2f : 2.6f, e = 1 - fabsf(Y - cy) / (b ? 0.9f : 1.3f);
        if (e <= 0) continue;
        float n = vnoise((X + t * (0.12f + b * 0.08f)) * 0.3f + b * 13, Y * 0.7f + b * 4);
        c = lerpColor(c, b ? 0xFFE0D0 : 0xF4F0F8, clamp01((n - 0.45f) * 3) * clamp01(e * 2) * (S > 1 ? 0.8f : 0.5f));
      }
      // Three layers of hills, hazier further away, with mist in between.
      static const uint32_t HC[3][2] = {{0x5A8AA0, 0x5A8A90}, {0x4A9A48, 0x3A8438}, {0x2E7030, 0x24602A}};
      for (int l = 0; l < 3; l++) {
        float top = hill(X, l);
        if (Y > top) {
          c = lerpColor(HC[l][0], HC[l][1], clamp01((Y - top) / 3));
          if (l < 2) c = lerpColor(c, 0xF0D8C8, clamp01(1 - (Y - top) / 1.2f) * (l ? 0.2f : 0.25f));  // sunlit ridge
          if (l == 2 && S > 1 && fwHash(x * 13 + y * 7 + 1500) > 0.9f) c = 0x1C4A20;   // trees and bushes
        }
        // Mist resting in the valley in front of each layer.
        if (l < 2 && Y > hill(X, l) && Y < hill(X, l + 1) + 0.2f)
          c = lerpColor(c, 0xF8E8E0, clamp01((Y - hill(X, l)) / 2.5f) * 0.15f);
      }
      fb[y][x] = c;
    }
  softGlow(SUNX, SUNY, 6, 0x503018, 1);

  // The balloons, far ones first. One panel shows just the two near ones,
  // bigger, with three bold stripes and no haze, so they read at 16x16.
  static const float BL[4][4] = {{0.55f, 3.0f, 0, 0}, {0.75f, 6.2f, 9, 1}, {1.0f, 3.6f, 4, 2}, {1.3f, 5.4f, 15, 3}};  // size, height, start, colours
  static const uint32_t PAL[4][2] = {{0xE03030, 0xF8D040}, {0xF07020, 0x7A2A90}, {0x30A060, 0xF08A30}, {0xC02870, 0xF8A0C0}};
  for (auto &bl : BL) {
    if (S == 1 && bl[0] < 0.9f) continue;
    float s = bl[0], R = S > 1 ? 2.0f * s : 2.3f + 0.6f * s;
    int pi = S > 1 ? (int)bl[3] : bl[3] == 2 ? 1 : 0;  // orange and purple, red and yellow
    float bx = S > 1 ? pmod(bl[2] + t * 0.22f * s, 16 + 6 * R) - 3 * R
                     : pmod(bl[2] * 2.2f + t * 0.22f * s, 16 + 4 * R) - 2 * R;
    // A burst from the burner every so often, lifting the balloon a touch.
    float cyc = pmod(t + pi * 3.7f, 9 + pi), burn = cyc < 1.2f ? smooth01(cyc / 0.2f) * (1 - smooth01((cyc - 0.9f) / 0.3f)) : 0;
    float by = (S > 1 ? bl[1] : 3.4f + s * 0.8f) + 0.5f * fsin(t * 0.25f + pi * 1.7f) - 0.35f * smooth01(min(cyc, 3.0f) / 3) * (cyc < 6 ? 1 : 0);
    // Locked to whole pixels, so its stripes and band never flicker as it drifts.
    bx = cx((int)roundf(nx(bx))), by = cx((int)roundf(nx(by)));
    float haze = S > 1 ? (1 - s) * 0.35f : 0;
    for (int y = (int)floorf(nx(by - R - 0.5f)); y <= (int)ceilf(nx(by + 1.35f * R + 0.5f)); y++)
      for (int x = (int)floorf(nx(bx - R - 0.5f)); x <= (int)ceilf(nx(bx + R + 0.5f)); x++) {
        if (x < 0 || y < 0 || x >= W || y >= H) continue;
        float X = cx(x) - bx, Y = cx(y) - by, w;
        if (Y <= 0) w = sqrtf(max(0.0f, R * R - Y * Y));
        else {
          float kk = Y / (1.3f * R);
          if (kk > 1) continue;
          w = R * fcos(kk * 1.25f);
        }
        float a = clamp01((w - fabsf(X)) * S + 0.5f);
        if (a <= 0) continue;
        float u = clamp01((X / max(w, 0.01f) + 1) / 2);  // 0 left .. 1 right
        int gore = (int)floorf((asinf(constrain(X / max(w, 0.01f), -1.0f, 1.0f)) + PI / 2) / (PI / (S > 1 ? 6 : 3)));
        uint32_t c = PAL[pi][gore & 1];
        if (S > 1 && fabsf(Y + 0.15f * R) < 0.18f) c = 0xF8F0E0;  // a band round its middle
        c = lerpColor(c, 0xFFFFFF, u * (S > 1 ? 0.25f : 0.15f));    // lit by the sun on the right
        c = lerpColor(c, 0x201830, (1 - u) * (S > 1 ? 0.35f : 0.2f));  // shade on the left
        if (burn > 0) c = lerpColor(c, 0xFFB050, burn * 0.45f * clamp01(Y / R + 0.6f));  // glowing from within
        c = lerpColor(c, 0xB8C8E0, haze);
        blendPx(x, y, c, a);
      }
    // Ropes and the basket.
    float my = by + 1.3f * R, ky = by + 1.85f * R;
    uint32_t rope = lerpColor(0x4A3828, 0xB8C8E0, haze), wood = lerpColor(0x8A5A30, 0xB8C8E0, haze);
    cap(bx - 0.32f * R, my - 0.1f, bx - 0.22f * R, ky, 0.06f, 0.06f, rope, 0.8f);
    cap(bx + 0.32f * R, my - 0.1f, bx + 0.22f * R, ky, 0.06f, 0.06f, rope, 0.8f);
    float bw = S > 1 ? 0.28f * s : 0.5f;  // a solid pixel or two on one panel
    cap(bx - 0.22f * R, ky + 0.2f * s, bx + 0.22f * R, ky + 0.2f * s, bw, bw, wood);
    if (burn > 0) {  // the burner's flame and glow
      cap(bx, my + 0.15f, bx, my - 0.25f * s, 0.2f * s, 0.06f, 0xFFD070, burn);
      softGlow(bx, my, 1.2f + R * 0.8f, 0x603010, burn);
    }
  }
  gammaAll();
}

// ---- Fish tank (four panels): a planted aquarium -------------------------
// A clownfish, a yellow tang, a blue tang, a pink fish, a pufferfish and a
// purple fish take turns crossing, two or three at a time. Light rays and
// ripples from above, caustics on the sand, swaying plants, driftwood, a rock
// and a bubbler. Positions are in canvas pixels (pixel i spans i..i+1).
// Six fish, one of each kind: length, body height, speed, and colours (body,
// belly, fins).
static const float TANK_KIND[6][3] = {
  {11, 6.2f, 3.2f},   // clownfish
  {11, 7.6f, 2.8f},   // yellow tang
  {12, 6.0f, 3.5f},   // blue tang
  {10, 5.6f, 3.8f},   // pink fish
  {9.5f, 7.8f, 2.2f}, // pufferfish
  {11.5f, 6.2f, 3.0f},// purple fish
};
static const uint32_t TANK_COL[6][3] = {
  {0xFF6A00, 0xFFB050, 0xFF8A20}, {0xFFD810, 0xFFF070, 0xFFB800}, {0x1E5CFF, 0x70B0FF, 0xFFD020},
  {0xFF4A9A, 0xFFB0D8, 0xFF80C0}, {0x6AD030, 0xF0F0C0, 0x48A828}, {0x9A40FF, 0xD0A0FF, 0x40E0D0},
};
inline float tankSand(float x) { return 26.6f + 0.9f * fsin(x * 0.31f) + 0.5f * fsin(x * 0.77f + 1); }
// Quick blend of a toward b by k/256.
inline uint32_t mix8(uint32_t a, uint32_t b, int k) {
  if (k <= 0) return a;
  if (k >= 256) return b;
  return ((((a & 0xFF00FF) * (256 - k) + (b & 0xFF00FF) * k) >> 8) & 0xFF00FF) |
         ((((a & 0xFF00) * (256 - k) + (b & 0xFF00) * k) >> 8) & 0xFF00);
}
inline uint32_t tankWater(float y) { return lerpColor(0x167480, 0x05262E, clamp01(y / 30)); }

struct TankFish {
  float x, y, ty, face, ph, rest, spd;
  uint8_t kind, depth;
  bool on;  // on: crossing the tank now; otherwise waiting its turn
  void enter();
  void swim(float dt);
  bool inside(float u, float v, float wag, int &part);
  void draw(float t);
};

// Swims in from one side, straight across at its own pace, and out the other.
void TankFish::enter() {
  float L = TANK_KIND[kind][0];
  face = random(2) ? 1 : -1;
  x = face > 0 ? -L * 0.6f : W + L * 0.6f;
  ty = rnd(6, 19);
  y = ty, spd = TANK_KIND[kind][2] * rnd(0.8f, 1.2f), on = true;
}

void TankFish::swim(float dt) {
  if (!on) {
    rest -= dt;
    return;
  }
  float L = TANK_KIND[kind][0];
  x += face * spd * dt;
  ph += dt * 9;
  y += constrain(ty - y, -spd * 0.25f * dt, spd * 0.25f * dt);
  if (random(1000) < dt * 250) ty = constrain(ty + rnd(-3, 3), 5.0f, 19.0f);  // drifts up and down a little
  float out = L * 0.6f;
  if (face > 0 ? x > W + out : x < -out) on = false, rest = rnd(2, 9);
}

void aaDisc(float x, float y, float r, uint32_t c, float a);
// Whether (u, v) is on the fish (u along it, + toward the nose; v down, both
// in pixels from its middle), and which part: 0 body, 1 tail, 2 fin.
bool TankFish::inside(float u, float v, float wag, int &part) {
  const float *K = TANK_KIND[kind];
  float L = K[0], a = L * 0.36f, b = K[1] * 0.5f, uc = L * 0.08f;
  if (sqf((u - uc) / a) + sqf(v / b) < 1) return part = 0, true;
  float t0 = uc - a * 0.8f, tl = L * 0.3f, s = (t0 - u) / tl;  // the tail, wagging
  if (s > 0 && s < 1) {
    float vv = v - wag * s, half = b * (0.2f + 0.75f * s);
    if (fabsf(vv) < half && !(s > 0.55f && fabsf(vv) < b * (s - 0.55f) * 1.3f)) return part = 1, true;
  }
  float fu = (u - (uc - a * 0.55f)) / (a * 1.0f);  // a fin on top, swept back
  if (kind != 4 && fu > 0 && fu < 1 && v < 0) {
    float top = -b * 0.75f - b * 0.55f * fsin(fu * PI) * (1.2f - fu);
    if (v > top) return part = 2, true;
  }
  if (kind == 4 && fabsf(u - uc) < a * 0.9f) {  // the puffer's little spines
    float k = fabsf(fsin((u - uc) * 2.2f)), r = sqrtf(sqf((u - uc) / a) + sqf(v / b));
    if (r < 1.12f && k > 0.85f) return part = 2, true;
  }
  return false;
}

// A fish with soft, rounded shading: darker along its back, a pale belly,
// see-through fins and a small bright eye. Every edge and stripe is
// anti-aliased in the fish's own coordinates, so its colours stay steady as
// it glides across between pixels.
void TankFish::draw(float t) {
  const float *K = TANK_KIND[kind];
  const uint32_t *C = TANK_COL[kind];
  float L = K[0], a = L * 0.36f, b = K[1] * 0.5f, uc = L * 0.08f;
  float dir = face >= 0 ? 1 : -1, cy = y + 0.3f * fsin(ph * 0.5f), wag = 1.4f * fsin(ph);
  uint32_t back = lerpColor(C[0], 0x000000, 0.45f), finD = lerpColor(C[2], 0x000000, 0.35f);
  int x0 = floorf(x - L * 0.6f - 1), x1 = ceilf(x + L * 0.6f + 1), y0 = floorf(cy - b * 1.4f - 1), y1 = ceilf(cy + b + 2);
  static const float SS[4][2] = {{-0.25f, -0.25f}, {0.25f, -0.25f}, {-0.25f, 0.25f}, {0.25f, 0.25f}};
  auto band = [](float d, float hw) { return clamp01(hw - fabsf(d) + 0.5f); };  // coverage of a stripe
  for (int py = max(0, y0); py <= min(H - 1, y1); py++)
    for (int px = max(0, x0); px <= min(W - 1, x1); px++) {
      float u = (px + 0.5f - x) * dir, v = py + 0.5f - cy;
      int nb = 0, nf = 0;  // samples on the body, and on a fin or the tail
      for (auto &o : SS) {
        int part;
        if (inside(u + o[0], v + o[1], wag, part)) (part ? nf : nb)++;
      }
      if (!nb && !nf) continue;
      uint32_t c;
      float k = (nb + nf) * 0.25f;
      if (nb >= nf) {
        float du = u - uc, bn = du / a, vn = constrain(v / b, -1.0f, 1.0f);
        float e = sqrtf(sqf(bn) + sqf(vn));
        c = lerpColor(back, C[0], smooth01((vn + 1) / 0.9f));     // darker along the back
        c = lerpColor(c, C[1], smooth01((vn - 0.1f) / 0.6f));      // a paler belly
        if (kind == 0) {  // clownfish: two white bands
          float w = max(band(du - a * 0.45f, a * 0.15f), band(du + a * 0.25f, a * 0.14f));
          c = lerpColor(c, 0xFFF8F0, w);
        }
        if (kind == 2 && bn < 0.5f)  // blue tang: its dark swoosh
          c = lerpColor(c, 0x0C1A40, band(v + b * 0.3f + bn * 0.8f, 0.6f) * clamp01(vn < 0.1f ? 1 : 0) * clamp01((0.45f - bn) * a + 0.5f));
        if (kind == 4 && vn < 0.3f) {  // pufferfish: spots that move with it
          float gu = du - 2.3f * roundf(du / 2.3f), row = roundf(v / 2.1f), gv = v - 2.1f * row;
          if ((int)row & 1) gu = du + 1.15f - 2.3f * roundf((du + 1.15f) / 2.3f);
          c = lerpColor(c, 0x2A5A14, 0.8f * clamp01(0.75f - sqrtf(gu * gu + gv * gv) + 0.5f));
        }
        if (kind == 5) c = lerpColor(c, 0xF0E8FF, band(du - a * 0.05f, a * 0.11f));  // purple: a pale band
        c = lerpColor(c, 0x000000, 0.35f * smooth01((e - 0.65f) / 0.35f));      // rounded toward its edge
        c = lerpColor(c, 0x000000, 0.3f * band(du - a * 0.42f - 0.25f * v * v / b, 0.3f) * (e < 0.9f));  // gill line
        float sh = clamp01(1 - sqf((bn - 0.15f) / 0.55f) - sqf((vn + 0.4f) / 0.3f));
        c = lerpColor(c, 0xFFFFFF, 0.3f * sh);                     // a soft sheen on top
      } else {
        // Fins and tail, a little see-through, with faint rays.
        float r = 0.5f + 0.5f * fsin((v - wag * 0.5f) * 2.6f + u * 0.6f);
        c = lerpColor(C[2], finD, 0.35f * r);
        k *= 0.8f;
      }
      blendPx(px, py, c, k);
    }
  // A small eye: a golden ring, a dark pupil and a glint.
  float ex = x + dir * (uc + a * 0.58f), ey = cy - b * 0.2f, er = max(0.85f, b * 0.24f);
  aaDisc(ex, ey, er, 0xE0C878, 0.9f);
  aaDisc(ex + dir * 0.1f, ey, er * 0.62f, 0x060608, 1);
  if (er > 1.0f) blendPx((int)floorf(ex - dir * 0.3f), (int)floorf(ey - 0.4f), 0xFFFFFF, 0.6f);
}

void fxFish32() {
  static TankFish fish[6];
  static const uint8_t DEPTH[6] = {1, 2, 1, 2, 2, 1};
  static float bub[12][3];
  storyStart(40);  // the tank just carries on; the clock only tells autoplay when it may move on
  if (fxFresh) {
    for (int i = 0; i < 6; i++) {
      TankFish &f = fish[i];
      f.kind = i, f.depth = DEPTH[i];
      f.on = false, f.rest = i < 2 ? 0 : rnd(1, 9), f.ph = rnd(0, 6), f.face = 1, f.x = -20, f.y = 10;
    }
    for (auto &b : bub) b[0] = rnd(2, 26), b[1] = rnd(0, 6.3f), b[2] = random(3);
  }
  float dt = sdt(), t = tsec;
  // Two or three fish cross the tank at a time.
  int active = 0;
  for (auto &f : fish) active += f.on;
  for (auto &f : fish) {
    if (!f.on && f.rest <= 0 && active < 3 && random(1000) < dt * 800) f.enter(), active++;
    f.swim(dt);
  }

  // Scenery that never moves, worked out once: the sand and gravel, and a
  // layer with the rock and the driftwood (colour and coverage).
  static uint32_t sandC[8][32], propC[12][32];
  static uint8_t sandA[8][32], propA[12][32], sandK[8][32];  // rows 24..31 and 20..31
  static uint8_t frameNo;
  frameNo++;
  if (fxFresh) {
    for (int y = 24; y < H; y++)
      for (int x = 0; x < W; x++) {
        float top = tankSand(x + 0.5f), d = y + 0.5f - top;
        uint32_t c = lerpColor(0xC8A87C, 0x7A6248, clamp01(d / 5));
        float hsh = fwHash(x * 53 + y * 97 + 700);
        if (hsh > 0.86f) c = lerpColor(c, 0x5A4A3A, 0.5f);
        else if (hsh < 0.08f) c = lerpColor(c, 0xF0E0C0, 0.45f);
        else if (hsh < 0.11f) c = lerpColor(c, 0x8A5A40, 0.5f);
        sandC[y - 24][x] = c, sandA[y - 24][x] = 255 * clamp01(y + 1 - top);
      }
    memset(propA, 0, sizeof(propA));
    // The driftwood: each piece drawn in white on black to measure its coverage.
    static const float WOOD[4][7] = {{1.0f, 14.6f, 4.6f, 10.6f, 0.75f, 0.45f, 0}, {4.6f, 10.6f, 6.8f, 8.4f, 0.45f, 0.22f, 1},
                                     {3.4f, 12.0f, 2.4f, 9.2f, 0.32f, 0.16f, 0}, {1.4f, 14.0f, 4.4f, 10.8f, 0.2f, 0.12f, 2}};
    static const uint32_t WOODC[3] = {0x5A3A22, 0x6A462A, 0x9A7A58};
    for (auto &w : WOOD) {
      fill(0);
      capsule(w[0], w[1], w[2], w[3], w[4], w[5], 0xFFFFFF, w[6] == 2 ? 0.6f : 1);
      for (int y = 20; y < H; y++)
        for (int x = 0; x < W; x++) {
          int k = fb[y][x] & 255;
          if (!k) continue;
          uint8_t &pa = propA[y - 20][x];
          propC[y - 20][x] = pa ? lerpColor(propC[y - 20][x], WOODC[(int)w[6]], k / 255.0f) : WOODC[(int)w[6]];
          pa = pa + (255 - pa) * k / 255;
        }
    }
    // A grey rock on the right, lit from above, with a little moss.
    for (int y = 21; y < H; y++)
      for (int x = 20; x < W; x++) {
        float dx = (x + 0.5f - 26) / 5.4f, dy = (y + 0.5f - 27.8f) / 4.6f;
        float d = sqrtf(dx * dx + dy * dy) + 0.15f * (vnoise(x * 0.6f, y * 0.6f) - 0.5f);
        if (d >= 1) continue;
        uint32_t c = lerpColor(0xA8A496, 0x3E3C38, clamp01(dy * 0.7f + 0.45f + dx * 0.25f));
        if (fwHash(x * 31 + y * 7 + 720) > 0.8f) c = lerpColor(c, 0x2A2824, 0.35f);
        if (dy < -0.5f && fwHash(x * 13 + y * 29 + 730) > 0.6f) c = lerpColor(c, 0x3A7A30, 0.6f);
        propC[y - 20][x] = c, propA[y - 20][x] = 255 * clamp01((1 - d) * 5);
      }
  }
  // Water: lighter near the surface, with slow slanting rays of light.
  float rq[96];
  for (int n = 0; n < 96; n++) {
    float q = n * 0.5f;
    float r = (0.5f + 0.5f * fsin(q * 0.5f + t * 0.35f)) * (0.5f + 0.5f * fsin(q * 0.21f - t * 0.22f + 2));
    rq[n] = r * r;
  }
  uint8_t edge[32];
  for (int x = 0; x < W; x++) edge[x] = 256 * 0.35f * sqf((x - 15.5f) / 16);  // darker toward the corners
  for (int y = 0; y < H; y++) {
    uint32_t wc = tankWater(y);
    float rowK = clamp01(1 - y / 27.0f) * 0.28f * 256;
    for (int x = 0; x < W; x++) fb[y][x] = mix8(mix8(wc, 0x9AE8EC, rq[2 * x + y] * rowK), 0x04202A, edge[x]);
  }
  // Surface ripples catching the light.
  for (int x = 0; x < W; x++) {
    float n = vnoise(x * 0.5f + t * 0.8f, t * 0.6f);
    blendPx(x, 0, 0xC0F0F4, 0.3f + 0.45f * n);
    blendPx(x, 1, 0xA0E0E8, 0.2f * n);
  }
  // A blade of plant from the sand, drawn row by row with soft sides: base x,
  // height, lean, sway phase, width, base and tip colours, opacity.
  auto blade = [&](float bx, float h, float lean, float ph, float w, uint32_t c0, uint32_t c1, float a) {
    float by = tankSand(bx) + 0.6f, ih = 1 / h;
    int A = a * 256;
    for (int y = max(0, (int)(by - h)); y <= min(H - 1, (int)by); y++) {
      float s = (by - y - 0.5f) * ih;
      if (s > 1) continue;
      if (s < 0) s = 0;
      float xc = bx + lean * s * h + 2.2f * fsin(t * 0.7f + ph - s * 1.6f) * s * s;
      float hw = w * (1 - 0.6f * s) * 0.5f;
      if (s > 0.85f) hw *= (1 - s) * 6.67f;  // a pointed tip
      uint32_t c = mix8(c0, c1, s * 256);
      for (int x = max(0, (int)floorf(xc - hw - 0.5f)); x <= min(W - 1, (int)(xc + hw + 0.5f)); x++) {
        float cov = hw + 0.5f - fabsf(x + 0.5f - xc);
        if (cov > 0) fb[y][x] = mix8(fb[y][x], c, (cov > 1 ? 1 : cov) * A);
      }
    }
  };
  // Far plants, hazy against the back glass.
  static const float BACK[][3] = {{9, 17, 0.05f}, {12, 21, -0.04f}, {15.5f, 14, 0.08f}, {19, 19, -0.06f}, {22, 15, 0.03f}};
  for (int i = 0; i < 5; i++) blade(BACK[i][0], BACK[i][1], BACK[i][2], i * 1.7f, 1.3f, 0x123E34, 0x205848, 0.45f);
  // Sand and gravel, with dancing caustic light.
  for (int y = 24; y < H; y++)
    for (int x = 0; x < W; x++) {
      int a = sandA[y - 24][x];
      if (!a) continue;
      uint8_t &ck = sandK[y - 24][x];
      if (((x + y + frameNo) & 1) == 0) {  // half the caustics each frame; they move slowly
        float n1 = vnoise(x * 0.3f + t * 0.35f, y * 0.6f - t * 0.25f), n2 = vnoise(x * 0.3f - t * 0.2f + 5, y * 0.6f + t * 0.3f + 3);
        float ca = clamp01(1 - fabsf(n1 - n2) * 5);
        ck = ca * ca * 90 * clamp01((31 - y) / 6.0f);
      }
      uint32_t c = mix8(sandC[y - 24][x], 0xFFF4D0, ck);
      fb[y][x] = mix8(fb[y][x], c, a + (a >> 7));
    }
  for (int y = 20; y < H; y++)
    for (int x = 0; x < W; x++) {
      int a = propA[y - 20][x];
      if (a) fb[y][x] = mix8(fb[y][x], propC[y - 20][x], a + (a >> 7));
    }
  // A Java fern growing on the driftwood.
  for (int i = 0; i < 5; i++) {
    float a = -2.4f + i * 0.45f + 0.08f * fsin(t * 0.8f + i), r = 2.4f + (i & 1) * 0.8f;
    capsule(4.4f, 10.4f, 4.4f + r * fcos(a), 10.4f + r * fsin(a), 0.5f, 0.12f, i & 1 ? 0x2E7A30 : 0x24662A);
  }
  // Tall grass-like plants in two clumps, and a low carpet along the front.
  blade(3, 20, 0.04f, 0, 1.2f, 0x1A5A22, 0x58B040, 1);
  blade(4.6f, 24, -0.03f, 1.1f, 1.3f, 0x1E6426, 0x6CC048, 1);
  blade(6.2f, 16, 0.07f, 2.3f, 1.1f, 0x1A5A22, 0x50A83C, 1);
  blade(28.5f, 19, -0.05f, 0.6f, 1.2f, 0x1E6426, 0x62B844, 1);
  blade(30.2f, 23, -0.02f, 1.9f, 1.3f, 0x1A5A22, 0x58B040, 1);
  for (int x = 7; x < 20; x += 2) blade(x + fwHash(x + 740), 2 + 1.5f * fwHash(x + 750), 0.1f, x, 0.9f, 0x2A7A28, 0x60C040, 1);
  for (auto &f : fish)
    if (f.depth == 1 && f.on) f.draw(t);
  // Bubbles from an air stone behind the rock, wobbling and growing as they rise.
  for (auto &b : bub) {
    b[0] -= (7 + 2.5f * b[2]) * dt;
    float rise = 26 - b[0];
    if (b[0] < 1.2f) b[0] = 26 + rnd(0, 3), b[1] = rnd(0, 6.3f), b[2] = random(3);
    float bx = 21.5f + 0.7f * fsin(t * 5 + b[1]) + rise * 0.04f, by = b[0];
    if (by > 25.5f) continue;
    float sz = 0.5f + rise / 26;
    uint8_t k = 150 * min(1.0f, sz);
    addAA(bx - 0.5f, by - 0.5f, scale(0x3C6E78, k, k, k));
    if (sz > 0.9f) addAA(bx - 0.8f, by - 0.8f, 0x283838);  // a glint on the bigger ones
  }
  for (auto &f : fish)
    if (f.depth == 2 && f.on) f.draw(t);
  // Two blades right at the front glass, darker, that fish pass behind.
  blade(0.8f, 27, 0.03f, 0.4f, 1.4f, 0x0C3A14, 0x2A7A28, 0.95f);
  blade(31.4f, 25, -0.04f, 2.6f, 1.4f, 0x0C3A14, 0x2A7A28, 0.95f);
  gammaAll();
}

// ============================================================================
// Garden and Day & Night on four panels. Positions in canvas pixels (pixel i
// spans i..i+1), with soft (anti-aliased) edges.
// ============================================================================

// A soft-edged filled circle.
void aaDisc(float x, float y, float r, uint32_t c, float a = 1) {
  for (int py = max(0, (int)(y - r - 1)); py <= min(H - 1, (int)(y + r + 1)); py++)
    for (int px = max(0, (int)(x - r - 1)); px <= min(W - 1, (int)(x + r + 1)); px++) {
      float k = clamp01(r + 0.5f - sqrtf(sqf(px + 0.5f - x) + sqf(py + 0.5f - y)));
      if (k > 0) blendPx(px, py, c, k * a);
    }
}
// A soft stroke in canvas pixels (capsule works in 16ths).
inline void aaLine(float ax, float ay, float bx, float by, float ra, float rb, uint32_t c, float a = 1) {
  capsule(ax * 0.5f, ay * 0.5f, bx * 0.5f, by * 0.5f, ra * 0.5f, rb * 0.5f, c, a);
}
// A puffy cloud: a shadowed underside with a lit top. w is its size (about 1..3).
void puffCloud(float x, float y, float w, uint32_t lit, uint32_t shade, float a) {
  static const float P[6][3] = {{-1.0f, 0.3f, 0.5f}, {-0.45f, -0.15f, 0.65f}, {0.2f, -0.4f, 0.75f},
                                {0.8f, -0.05f, 0.6f}, {1.25f, 0.35f, 0.42f}, {0.1f, 0.35f, 0.6f}};
  for (auto &p : P) aaDisc(x + p[0] * w * 2.4f, y + p[1] * w * 1.4f + 0.5f, p[2] * w * 2, shade, a);
  for (auto &p : P) aaDisc(x + p[0] * w * 2.4f, y + p[1] * w * 1.4f - 0.3f, p[2] * w * 2 - 0.45f, lit, a);
}
// A small bird: two flapping wings. s is its size, ph the wing beat.
void flyBird(float x, float y, float s, float ph, uint32_t c) {
  float up = fsin(ph) * s * 0.9f;
  aaLine(x, y, x - 1.6f * s, y - up, 0.4f, 0.2f, c);
  aaLine(x, y, x + 1.6f * s, y - up, 0.4f, 0.2f, c);
}

// ---- Garden: a bird drops a seed, a rain cloud waters it, the sun and a
// rainbow come out, it grows and opens into a big flower while smaller
// flowers pop up around it; a bee and a butterfly visit, then the sun sets,
// the petals fall and fireflies come out.
void fxGarden32() {
  const float LEN = 32, FX = 15.5f, GROUND = 25;
  static float rain[22][2];
  if (storyStart(LEN))
    for (auto &d : rain) d[0] = -99, d[1] = 0;
  float t = storyT, tt = tsec, dt = sdt();
  float dawn = seg(0, 2.5f), clear = ease(seg(6.5f, 8.5f)), gloom = seg(3, 4.5f) * (1 - clear);
  float sunset = seg(22, 27), dusk = seg(26.5f, 30);
  // Sky: dawn, grey while it rains, bright blue, then sunset and dusk.
  uint32_t top = lerpColor(0x1C3A80, 0x2A6AD8, dawn), low = lerpColor(0xB07A80, 0xA8D8F4, dawn);
  top = lerpColor(top, 0x3A4458, gloom), low = lerpColor(low, 0x7A8494, gloom);
  top = lerpColor(top, 0x3A1A68, sunset), low = lerpColor(low, 0xF07028, sunset);
  top = lerpColor(top, 0x040818, dusk), low = lerpColor(low, 0x201838, dusk);
  for (int y = 0; y < GROUND; y++) {
    uint32_t c = lerpColor(top, low, y / (GROUND - 1));
    for (int x = 0; x < W; x++) fb[y][x] = c;
  }
  // Stars at dusk.
  for (int i = 0; i < 14 && dusk > 0; i++) {
    float v = dusk * (0.5f + 0.5f * fsin(tt * 2 + i * 2.3f));
    blendPx(fwHash(i + 800) * 32, fwHash(i + 820) * 14, 0xE0E8FF, v * 0.8f);
  }
  // The sun, with a glow and slowly turning rays; it sets at the end.
  float sunK = 1 - gloom, sunY = t < 22 ? 6 : lerpf(6, 30, ease(seg(22, 29.5f)));
  if (sunK > 0.02f && sunY < 29) {
    uint32_t sc = lerpColor(0xFFF2A8, 0xFF6A18, sunset);
    softGlow(25 * 0.5f, sunY * 0.5f, 5.5f, lerpColor(0x705018, 0x902808, sunset), sunK);
    if (t > 7 && t < 23)
      for (int i = 0; i < 8; i++) {
        float a = i * PI / 4 + tt * 0.3f, k = sunK * (1 - sunset) * 0.5f;
        aaLine(25 + 3.8f * fcos(a), sunY + 3.8f * fsin(a), 25 + 5.4f * fcos(a), sunY + 5.4f * fsin(a), 0.35f, 0.15f, 0xFFE070, k);
      }
    aaDisc(25, sunY, 2.6f, sc, sunK);
  }
  // A rainbow after the rain.
  float rb = seg(7.5f, 9.5f) * (1 - seg(13, 16.5f));
  if (rb > 0)
    for (int y = 0; y < GROUND; y++)
      for (int x = 0; x < W; x++) {
        float d = sqrtf(sqf(x + 0.5f - 12) + sqf(y + 0.5f - 34)) - 19;
        if (d < 0 || d > 5) continue;
        blendPx(x, y, hsv(hueOf(d / 5 * 46000), 255, 255), rb * 0.4f * fsin(PI * d / 5));
      }
  // A hedge along the back and a white picket fence.
  float light = (1 - dusk * 0.8f) * (1 - gloom * 0.3f);
  uint8_t L = 255 * light;
  for (int x = 0; x < W; x++) {
    float hy = 17.5f + 1.3f * fsin(x * 0.55f) + 0.7f * fsin(x * 1.4f + 1);
    for (int y = (int)hy; y < GROUND; y++) {
      uint32_t c = fwHash(x * 7 + y * 13 + 810) > 0.75f ? 0x3A8A38 : 0x22602A;
      blendPx(x, y, scale(lerpColor(c, 0xC05020, sunset * 0.2f), L, L, L), clamp01(y + 1 - hy));
    }
    int p = x % 5;
    if (p < 2) {
      for (int y = 19 + (p == 0); y < GROUND; y++) setPx(x, y, scale(p ? 0xC8C4B8 : 0xF0ECE0, L, L, L));
    } else {
      setPx(x, 20, scale(0xD8D4C8, L, L, L)), setPx(x, 23, scale(0xD8D4C8, L, L, L));
    }
  }
  // Grass, swaying, and soil that darkens when it gets wet.
  float wet = seg(4.5f, 6.5f) * (1 - seg(12, 20));
  for (int x = 0; x < W; x++) {
    for (int y = GROUND; y < H; y++) {
      uint32_t c = y < GROUND + 2 ? (fwHash(x * 3 + y + 830) > 0.5f ? 0x3C9A30 : 0x2E8026)
                                  : ((x * 3 + y * 5) % 7 ? 0x4A2A12 : 0x5E3A1C);
      if (y >= GROUND + 2) c = lerpColor(c, 0x2A160A, wet * 0.6f);
      setPx(x, y, scale(c, L, L, L));
    }
    float sw = 0.6f * fsin(tt * 1.3f + x * 0.4f);
    if (fwHash(x + 840) > 0.3f) blendPx(x + (sw > 0.3f), GROUND - 1, scale(0x4CAA38, L, L, L), 0.9f);
    if (fwHash(x + 850) > 0.7f) blendPx(x, GROUND - 2, scale(0x5CBA44, L, L, L), 0.6f);
  }
  // A bird flies over and drops the seed.
  if (t < 3.3f) {
    float bx = lerpf(-4, 36, t / 3.2f);
    flyBird(bx, 6 + 0.6f * fsin(t * 5), 1.1f, tt * 14, 0x202830);
    if (t > 1.56f) {
      float sy = min(GROUND - 0.5f, 7 + 14 * sqf(t - 1.56f));
      aaDisc(FX, sy, 0.6f, 0x8A5A2A);
    }
  } else if (t < 9) aaDisc(FX, GROUND - 0.4f, 0.6f, 0x6A4A2A);
  // The rain cloud drifts in, rains, and drifts away.
  float cx = lerpf(-12, 14, ease(seg(2.5f, 4.5f))) + 32 * ease(seg(6.5f, 9));
  if (t > 4.2f && t < 7.2f) {
    for (auto &d : rain) {
      d[1] += 26 * dt;
      if (d[1] > GROUND || d[0] < -50) {
        if (d[0] > -50) aaDisc(d[0], GROUND - 0.3f, 0.7f, 0xA8C8F0, 0.6f);  // splash
        d[0] = rnd(cx - 6, cx + 6), d[1] = rnd(8, 10);
        if (t > 6.8f) d[0] = -99;
      }
      blendPx(d[0], d[1], 0x90B8F0, 0.85f), blendPx(d[0], d[1] - 1, 0x6890D0, 0.4f);
    }
  }
  if (t > 2.5f && t < 9.5f) puffCloud(cx, 5, 2.4f, 0x9AA0B0, 0x5A6070, 1);
  // Smaller flowers come up around it: daisies, tulips and a purple one.
  static const float SIDE[4][4] = {{4.5f, 7, 0, 10.5f}, {9, 5, 1, 11.2f}, {22.5f, 6, 2, 11.8f}, {28, 8, 0, 12.4f}};
  static const uint32_t HEAD[3] = {0xF4F4F4, 0xE82030, 0x9A40E0};
  for (auto &f : SIDE) {
    float g = ease(seg(f[3], f[3] + 2.5f));
    if (g <= 0) continue;
    float h = f[1] * g, sw = 0.5f * fsin(tt * 1.1f + f[0]);
    float hx = f[0] + sw * g, hy = GROUND - h;
    aaLine(f[0], GROUND, hx, hy, 0.4f, 0.3f, scale(0x2E8A2A, L, L, L));
    float o = clamp01((g - 0.6f) / 0.4f);
    if (o <= 0) continue;
    uint32_t hc = scale(HEAD[(int)f[2]], L, L, L);
    if (f[2] == 1) {  // tulip: a cup with pointed tips
      aaDisc(hx, hy, 1.4f * o, hc);
      aaLine(hx - 1.1f * o, hy, hx - 1.2f * o, hy - 1.8f * o, 0.5f, 0.1f, hc);
      aaLine(hx + 1.1f * o, hy, hx + 1.2f * o, hy - 1.8f * o, 0.5f, 0.1f, hc);
      aaLine(hx, hy, hx, hy - 1.9f * o, 0.5f, 0.1f, hc);
    } else {  // daisy-like: petals round a yellow middle
      for (int i = 0; i < 6; i++) {
        float a = i * PI / 3 + sw * 0.3f;
        aaLine(hx, hy, hx + 1.7f * o * fcos(a), hy + 1.7f * o * fsin(a), 0.5f, 0.45f, hc);
      }
      aaDisc(hx, hy, 0.7f * o, scale(0xFFC820, L, L, L));
    }
  }
  // The stem grows, with leaves unfurling.
  float grow = ease(seg(8.5f, 14));
  float fy = GROUND - 13 * grow, fx = FX;
  if (grow > 0) {
    float px = FX, py = GROUND;
    for (int k = 1; k <= 6; k++) {
      float s = k / 6.0f;
      float nx = FX + 0.9f * fsin(s * 2.5f + tt * 0.8f) * s * grow, ny = GROUND - 13 * grow * s;
      aaLine(px, py, nx, ny, 0.55f, 0.45f, scale(0x2A8A28, L, L, L));
      px = nx, py = ny;
    }
    fx = px, fy = py;
    for (int i = 0; i < 3; i++) {
      float u = ease(seg(10 + i * 1.2f, 12 + i * 1.2f));
      if (u <= 0) continue;
      float s = 0.3f + i * 0.2f, side = i & 1 ? 1 : -1;
      float sx = FX + 0.9f * fsin(s * 2.5f + tt * 0.8f) * s * grow, sy = GROUND - 13 * grow * s;
      float lx = sx + side * 3.6f * u, ly = sy - 1.8f * u + 0.3f * fsin(tt + i);
      aaLine(sx, sy, lx, ly, 0.3f, 0.95f * u, scale(0x3AA032, L, L, L));
      aaLine(lx, ly, lx + side * 0.9f * u, ly - 0.6f * u, 0.9f * u, 0.15f, scale(0x3AA032, L, L, L));
    }
  }
  // The bud swells and opens into a big pink flower; at sunset the petals fall.
  float open = ease(seg(14, 16.5f));
  if (grow > 0.9f && open < 0.2f) aaDisc(fx, fy, 1.3f, scale(0x48A838, L, L, L));
  if (open > 0) {
    for (int i = 0; i < 10; i++) {
      float a = i * PI / 5 + 0.1f * fsin(tt * 0.9f), len = 3.8f * open;
      float x0 = fx, y0 = fy, x1 = fx + len * fcos(a), y1 = fy + len * fsin(a), k = 1;
      float fall = t - (23.5f + i * 0.45f);
      if (fall > 0) {  // drifting down, swaying, then fading on the ground
        float dy = min(GROUND - 1 - y1, fall * 4);
        x0 += dy * 0.2f + 1.5f * fsin(fall * 3 + i), x1 += dy * 0.2f + 1.5f * fsin(fall * 3 + i) - (x1 - fx) * 0.5f;
        y0 = y1 + dy - 1, y1 += dy;
        k = 1 - seg(29 + i * 0.1f, 31);
      }
      uint32_t pc = scale(i & 1 ? 0xFF4A98 : 0xF03080, L, L, L);
      aaLine(x0, y0, x1, y1, 0.9f * open, 1.15f * open, pc, k);
      if (fall <= 0) aaLine((x0 + x1 * 2) / 3, (y0 + y1 * 2) / 3, x1, y1, 0.5f, 0.6f * open, scale(0xFFA0C8, L, L, L), 0.7f);
    }
    if (t < 27.5f) {
      aaDisc(fx, fy, 1.7f * open, scale(0xFFC020, L, L, L));
      blendPx(fx - 0.5f, fy - 0.5f, scale(0xB06010, L, L, L), 0.7f), blendPx(fx + 0.5f, fy, scale(0xB06010, L, L, L), 0.6f);
    }
  }
  // A bee buzzes in, lands on the flower, shows a little heart, and leaves.
  if (t > 16.5f && t < 23) {
    float a = ease(seg(16.5f, 18.6f)), b = ease(seg(20.8f, 23));
    float bx = lerpf(-3, fx + 1, a) + 0.9f * fsin(t * 3) * (1 - a) + 20 * b;
    float by = lerpf(9, fy - 2.2f, a) + 2.5f * fsin(t * 4) * (1 - a) - 12 * b + 0.3f * fsin(t * 9);
    bool wing = (int)(tt * 24) & 1;
    aaDisc(bx - 0.4f, by - 1.1f, 0.8f, wing ? 0xE0E8FF : 0x9098C0, 0.8f);
    aaDisc(bx, by, 1.1f, 0xFFD020);
    blendPx(bx, by, 0x201000, 0.8f), blendPx(bx - 1, by, 0x201000, 0.6f);
    blendPx(bx + 1, by, 0x101010, 0.9f);
    if (t > 19 && t < 20.6f) {  // a little heart
      float hy = fy - 7 - (t - 19) * 1.5f, hx = fx + 3, k = 1 - seg(20.1f, 20.6f);
      aaDisc(hx - 0.8f, hy, 0.9f, 0xFF2050, k), aaDisc(hx + 0.8f, hy, 0.9f, 0xFF2050, k);
      aaLine(hx - 1.4f, hy + 0.4f, hx, hy + 2, 0.4f, 0.3f, 0xFF2050, k), aaLine(hx + 1.4f, hy + 0.4f, hx, hy + 2, 0.4f, 0.3f, 0xFF2050, k);
    }
  }
  // A blue butterfly flutters across.
  if (t > 17 && t < 26) {
    float p = seg(17, 26), bx = lerpf(35, -4, p), by = 12 + 4 * fsin(p * 9) + 1.2f * fsin(tt * 3);
    float f = 0.25f + 0.75f * fabsf(fsin(tt * 9));
    aaLine(bx, by, bx - 1.8f * f, by - 1.6f, 0.3f, 0.9f * f + 0.2f, 0x3A70FF);
    aaLine(bx, by, bx + 1.8f * f, by - 1.6f, 0.3f, 0.9f * f + 0.2f, 0x3A70FF);
    aaLine(bx, by, bx - 1.2f * f, by + 1.1f, 0.3f, 0.6f * f + 0.15f, 0x7AA8FF);
    aaLine(bx, by, bx + 1.2f * f, by + 1.1f, 0.3f, 0.6f * f + 0.15f, 0x7AA8FF);
    aaLine(bx, by - 1, bx, by + 1, 0.3f, 0.3f, 0x202020);
  }
  // Fireflies come out at dusk.
  for (int i = 0; i < 6 && dusk > 0; i++) {
    float v = dusk * max(0.0f, fsin(tt * (1.1f + i * 0.3f) + i * 2));
    float x = 16 + 13 * fsin(tt * 0.13f + i * 1.9f), y = 19 + 3 * fsin(tt * 0.31f + i * 2.7f);
    softGlow(x * 0.5f, y * 0.5f, 1.4f, 0x806010, v);
    addAA(x - 0.5f, y - 0.5f, scale(0xFFE070, 255 * v, 255 * v, 255 * v));
  }
  storyFade(LEN);
}

// ---- Day and night: a full day over a valley with a pond. The sun crosses
// the sky as clouds drift by and birds fly over; a windmill turns on the far
// hill and smoke curls from the cottage chimney. Sunset paints everything
// orange, then the windows light up, stars, the Milky Way and the moon come
// out, fireflies dance by the pond, a shooting star falls, and dawn returns.
// The pond reflects the whole sky.
void fxDay32() {
  const float LEN = 40, POND = 26;
  storyStart(LEN);
  float t = storyT, tt = tsec;
  static const struct { float t; uint32_t top, low; } KEYS[] = {
    {0, 0x2A2A70, 0xF08050}, {3, 0x2468D0, 0x9ACCF0}, {15, 0x2468D0, 0x9ACCF0}, {18, 0x3A2A80, 0xFF7A30},
    {20.5f, 0x0A0C30, 0x3A2050}, {23, 0x02040E, 0x0A1430}, {35.5f, 0x02040E, 0x0A1430}, {38, 0x1A1A50, 0x904050},
    {40, 0x2A2A70, 0xF08050},
  };
  int k = 0;
  while (k < 7 && t >= KEYS[k + 1].t) k++;
  float f = (t - KEYS[k].t) / (KEYS[k + 1].t - KEYS[k].t);
  uint32_t top = lerpColor(KEYS[k].top, KEYS[k + 1].top, f), low = lerpColor(KEYS[k].low, KEYS[k + 1].low, f);
  for (int y = 0; y < POND; y++) {
    uint32_t c = lerpColor(top, low, sqf(y / (POND - 1.0f)));
    for (int x = 0; x < W; x++) fb[y][x] = c;
  }
  float night = seg(20, 23) * (1 - seg(35, 38));
  float glowSet = seg(15.5f, 18) * (1 - seg(19, 21.5f)) + seg(36, 38.5f) * (1 - seg(39, 40));  // sunset / sunrise tint
  float light = t < 18 ? 0.55f + 0.45f * seg(0, 3) : 1 - 0.85f * seg(18, 22);
  if (t > 35) light = 0.15f + 0.4f * seg(35, 40);
  // The Milky Way and stars.
  if (night > 0) {
    for (int y = 0; y < 18; y++)
      for (int x = 0; x < W; x++) {
        float d = fabsf(x * 0.6f - y + 4) / 4;  // a band across the sky
        if (d > 1) continue;
        float n = vnoise(x * 0.5f, y * 0.5f + 40);
        fbAdd(x, y, scale(0x283048, 255 * night * (1 - d) * n, 255 * night * (1 - d) * n, 255 * night * (1 - d) * n));
      }
    for (int i = 0; i < 40; i++) {
      float v = night * (0.35f + 0.65f * fabsf(fsin(tt * (0.6f + fwHash(i + 900)) + i)));
      int x = fwHash(i + 910) * 32, y = fwHash(i + 930) * 20;
      blendPx(x, y, i % 7 ? 0xE0E8FF : 0xFFE0B0, v * (i % 5 ? 0.6f : 1));
    }
    // A shooting star.
    if (t > 28 && t < 29.2f) {
      float p = (t - 28) / 1.2f;
      for (int i = 0; i < 7; i++) {
        float q = p - i * 0.025f;
        if (q < 0) continue;
        addAA(26 - q * 20, 2 + q * 8, scale(0xFFFFFF, 255 - i * 34, 255 - i * 34, 255 - i * 34));
      }
    }
  }
  // The sun's arc by day, the moon's by night.
  if (t < 19.5f) {
    float p = t / 19, sx = lerpf(-2, 34, p), sy = 24 - 20 * fsin(PI * p);
    uint32_t sc = lerpColor(0xFF6010, 0xFFF0A0, min(1.0f, fsin(PI * p) * 2.2f));
    softGlow(sx * 0.5f, sy * 0.5f, 6, lerpColor(0x903008, 0x705828, min(1.0f, fsin(PI * p) * 2)), 1);
    aaDisc(sx, sy, 2.6f, sc);
  }
  if (t > 19 && t < 39) {
    float p = (t - 19) / 20, mx = lerpf(-2, 34, p), my = 24 - 19 * fsin(PI * p);
    softGlow(mx * 0.5f, my * 0.5f, 4, 0x202838, 1);
    aaDisc(mx, my, 2.3f, 0xE8E4CC);
    blendPx(mx - 1, my - 1, 0xB0AC98, 0.7f), blendPx(mx + 0.5f, my + 0.6f, 0xB8B4A0, 0.6f), blendPx(mx - 0.8f, my + 0.8f, 0xC0BCA8, 0.5f);
  }
  // Clouds drift across, white by day, pink at sunset, gone at night.
  float cloudK = 1 - night * 0.9f;
  for (int i = 0; i < 3; i++) {
    float cx = fmodf(tt * (0.5f + i * 0.2f) + i * 19, 54) - 11, cy = 3.5f + i * 3.2f;
    uint32_t lit = lerpColor(0xF8F8FF, 0xFFB088, glowSet), sh = lerpColor(0xB8C4D8, 0xC06878, glowSet);
    lit = lerpColor(lit, 0x303648, night), sh = lerpColor(sh, 0x181C2C, night);
    puffCloud(cx, cy, 0.95f + 0.3f * (i & 1), lit, sh, cloudK);
  }
  // Birds fly over in a V during the day.
  if (t > 4 && t < 11) {
    float p = seg(4, 11), bx = lerpf(-6, 40, p), by = 9 - 2 * p;
    static const float V[5][2] = {{0, 0}, {-2.5f, -1.5f}, {-2.5f, 1.5f}, {-5, -3}, {-5, 3}};
    for (int i = 0; i < 5; i++) flyBird(bx + V[i][0], by + V[i][1] * 0.7f, 0.7f, tt * 12 + i, 0x283040);
  }
  // Landscape colours follow the light, warmer at sunset.
  auto lit = [&](uint32_t c) {
    c = lerpColor(c, 0xFF8040, glowSet * 0.3f);
    return lerpColor(0x050814, c, light);
  };
  // The far hill, with a windmill.
  for (int x = 0; x < W; x++) {
    float hy = 17 + 2.2f * fsin(x * 0.18f + 0.5f) + 0.6f * fsin(x * 0.6f);
    for (int y = (int)hy; y < POND; y++) blendPx(x, y, lit(0x4A8A70), clamp01(y + 1 - hy));
  }
  {
    float wx = 24.5f, wy = 12.5f;
    aaLine(wx, 17.5f, wx, wy, 0.9f, 0.5f, lit(0xD8D0C0));
    for (int i = 0; i < 4; i++) {
      float a = tt * 1.2f + i * PI / 2;
      aaLine(wx, wy, wx + 4.2f * fcos(a), wy + 4.2f * fsin(a), 0.25f, 0.55f, lit(0xF0ECE0));
    }
    aaDisc(wx, wy, 0.5f, lit(0x605040));
  }
  // The near hill with a cottage and a tree.
  for (int x = 0; x < W; x++) {
    float hy = 21 + 1.5f * fsin(x * 0.25f + 2.5f);
    for (int y = (int)hy; y < POND; y++) {
      uint32_t c = fwHash(x * 5 + y * 11 + 950) > 0.8f ? 0x4AA040 : 0x3A8A34;
      blendPx(x, y, lit(c), clamp01(y + 1 - hy));
    }
  }
  // The cottage: walls, roof, door, chimney, and windows that glow at night.
  for (int y = 17; y < 23; y++)
    for (int x = 6; x < 13; x++) setPx(x, y, lit(x == 6 ? 0xC8B090 : 0xE8D4B0));
  for (int y = 13; y < 17; y++)
    for (int x = 5 + (16 - y); x < 14 - (16 - y); x++) setPx(x, y, lit(y == 16 ? 0x902818 : 0xB83A24));
  for (int y = 12; y < 15; y++) setPx(11, y, lit(0x6A5048));
  setPx(9, 21, lit(0x5A3418)), setPx(9, 22, lit(0x5A3418)), setPx(9, 20, lit(0x6A4420));
  float win = seg(18.5f, 20.5f) * (1 - seg(37, 39));
  for (int i = 0; i < 2; i++) {
    int wx = i ? 11 : 7;
    for (int y = 18; y < 20; y++) setPx(wx, y, lerpColor(lit(0x3A5070), 0xFFC050, win));
    if (win > 0) softGlow((wx + 0.5f) * 0.5f, 9.5f, 2.2f, 0x603808, win);
  }
  // Smoke curls up from the chimney.
  for (int i = 0; i < 6; i++) {
    float a = pmod(tt * 0.5f + i / 6.0f, 1);
    float sx = 11.5f + a * 5 + 0.8f * fsin(a * 7 + tt), sy = 11.5f - a * 9;
    aaDisc(sx, sy, 0.5f + a * 1.3f, lerpColor(0xC8C8D0, 0x505868, night), (1 - a) * 0.5f);
  }
  // A tree that sways a little.
  float sway = 0.4f * fsin(tt * 0.8f);
  aaLine(18.5f, 24, 18.5f + sway * 0.3f, 18, 0.8f, 0.5f, lit(0x5A3A20));
  aaDisc(18.5f + sway, 16, 2.8f, lit(0x2A7A2C));
  aaDisc(17 + sway, 17.2f, 2, lit(0x2A7A2C));
  aaDisc(20 + sway, 17, 2, lit(0x2A7A2C));
  aaDisc(18 + sway, 15, 1.6f, lit(0x48A040));
  // The pond mirrors the sky's colours, with ripples and a shimmering
  // path of light under the sun or the moon.
  float bodyX = t < 19.5f ? lerpf(-2, 34, t / 19) : lerpf(-2, 34, (t - 19) / 20);
  float bodyUp = t < 19.5f ? fsin(PI * t / 19) : t < 39 ? fsin(PI * (t - 19) / 20) : 0;
  uint32_t path = t < 19.5f ? lerpColor(0xFF8030, 0xFFF0B0, min(1.0f, bodyUp * 2)) : 0xC8C8B0;
  for (int y = POND; y < H; y++) {
    float d = (y - POND) / (H - POND - 1.0f);
    uint32_t c = lerpColor(lerpColor(low, top, d * 0.8f), 0x081828, 0.3f + 0.25f * d);
    for (int x = 0; x < W; x++) {
      float rip = fsin(y * 2.1f + tt * 1.6f + x * 0.35f) * fsin(x * 0.9f - tt * 1.1f + y);
      uint32_t p = rip > 0.55f ? lerpColor(c, low, 0.5f) : rip < -0.6f ? lerpColor(c, 0x000000, 0.25f) : c;
      float sp = clamp01(1 - fabsf(x + 0.5f - bodyX - 0.6f * fsin(y * 1.9f + tt * 3)) / 1.6f) * clamp01(bodyUp * 3);
      if (sp > 0 && rip > -0.3f) p = lerpColor(p, path, sp * (0.75f - 0.3f * d));
      fb[y][x] = p;
    }
  }
  for (int x = 0; x < W; x++) blendPx(x, POND, lit(0x5A7A50), 0.6f);  // the bank
  // Fireflies by the pond at night.
  for (int i = 0; i < 5 && night > 0; i++) {
    float v = night * max(0.0f, fsin(tt * (1.2f + i * 0.35f) + i * 2));
    float x = 16 + 14 * fsin(tt * 0.11f + i * 1.7f), y = 23 + 1.5f * fsin(tt * 0.4f + i * 2.3f);
    softGlow(x * 0.5f, y * 0.5f, 1.3f, 0x705008, v);
    addAA(x - 0.5f, y - 0.5f, scale(0xFFD860, 255 * v, 255 * v, 255 * v));
  }
}

// ---- Sunset Drive: a red sports car cruising a winding causeway at sunset.
// Palms and street lamps rush past, the sea glitters on both sides, and the
// city and a huge sun wait at the end of the road under glowing clouds.
// Drawn in 32nds of the canvas, so it works on one panel or four.
inline void glow32(float x, float y, float r, uint32_t c, float k = 1) { softGlow(x * 0.5f - 0.25f, y * 0.5f - 0.25f, r * 0.5f, c, k); }
// A low red sports car from behind; cx its centre, by the ground (in 32nds).
void drawSportsCar(float cx, float by, float q) {
  int x0 = max(0, (int)floorf((cx - 8.5f) * q)), x1 = min(W - 1, (int)ceilf((cx + 8.5f) * q));
  int y0 = max(0, (int)floorf((by - 7.6f) * q)), y1 = min(H - 1, (int)ceilf(by * q));
  // Its shadow on the road.
  for (int y = max(0, (int)floorf((by - 1.5f) * q)); y < H; y++)
    for (int x = max(0, (int)floorf((cx - 9) * q)); x <= min(W - 1, (int)ceilf((cx + 9) * q)); x++)
      blendPx(x, y, 0x000000, 0.5f * clamp01(8.8f - fabsf((x + 0.5f) / q - cx)));
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      float X = (x + 0.5f) / q - cx, Y = (y + 0.5f) / q - by, a = fabsf(X);  // Y: 0 at the ground, negative upward
      uint32_t c = 0;
      bool hit = false;
      if (Y > -2.3f && a > 5.2f && a < 7.5f) c = 0x0E0A0C, hit = true;             // tyres
      if (Y > -3.6f && Y < -0.6f && a < 7.4f) {                                    // rear panel
        c = 0xB8141A, hit = true;
        if (Y > -2.7f && Y < -1.5f && a < 4.4f) c = 0x1C0A0E;                       // black grille
        if (Y > -1.2f) c = 0x5A0A10;                                                // lower shadow
        if (Y > -1.2f && fabsf(a - 1.3f) < 0.55f) c = 0x56565E;                     // twin exhausts
      }
      if (Y > -4.7f && Y <= -3.6f && a < 7.2f) c = Y < -4.2f ? 0xFF7A58 : 0xE0242A, hit = true;  // deck, sunset on its edge
      float ch = 3.0f + (Y + 7.2f) / 2.5f * 1.6f;                                  // cabin, wider at the bottom
      if (Y > -7.2f && Y <= -4.7f && a < ch) {
        c = 0xC81A20, hit = true;
        if (a < ch - 0.9f && Y > -6.6f) c = ((int)floorf((Y + 9) * 1.6f) & 1) ? 0x2A1218 : 0x461C24;  // slatted rear window
        if (Y < -6.6f) c = 0xFF8A60;                                                // roof catching the sun
      }
      if (Y > -6.0f && Y < -5.2f && a < 7.6f && (a > ch || Y < -5.6f)) c = Y < -5.6f ? 0xFF6A50 : 0x900E14, hit = true;  // rear wing
      if (Y > -5.2f && Y <= -4.7f && fabsf(a - 5.6f) < 0.4f) c = 0x700A10, hit = true;  // wing posts
      if (hit) setPx(x, y, c);
    }
  // Round tail lights, two each side, glowing.
  for (int s = -1; s <= 1; s += 2)
    for (int k = 0; k < 2; k++) {
      float lx = cx + s * (k ? 3.4f : 5.6f), ly = by - 2.9f;
      aaDisc(lx * q, ly * q, 0.95f * q + 0.15f, 0x300408);
      aaDisc(lx * q, ly * q, 0.7f * q + 0.1f, 0xFF5A3A);
      glow32(lx, ly, 3, 0x400806, 0.8f);
    }
}

void fxDrive() {
  const float HZN = 17;  // the horizon, in 32nds
  float q = W / 32.0f, t = tsec, dt = min(sdt(), 0.1f);
  static float pos;
  pos += 13 * dt;
  // The road winds: the far end swings left and right.
  float curve = 0.85f * fsin(pos * 0.011f) + 0.45f * fsin(pos * 0.029f + 1.3f);
  float off = curve * 9;                     // how far the view has turned
  float sunX = 16 + off * 0.9f;
  auto centre = [&](float p) { return 16 + off * sqf(1 - p) * 1.1f; };
  for (int y = 0; y < H; y++) {
    float Y = (y + 0.5f) / q;
    for (int x = 0; x < W; x++) {
      float X = (x + 0.5f) / q;
      uint32_t c;
      if (Y < HZN) {
        // Sunset sky: deep blue above, purple, red, orange, gold at the horizon.
        static const float SY[5] = {0, 5, 10, 14, 17};
        static const uint32_t SC[5] = {0x121440, 0x3A1C5C, 0x902452, 0xE8562A, 0xFFB848};
        int i = Y < 5 ? 0 : Y < 10 ? 1 : Y < 14 ? 2 : 3;
        c = lerpColor(SC[i], SC[i + 1], (Y - SY[i]) / (SY[i + 1] - SY[i]));
        // The sun, huge and low, sitting on the end of the road.
        float ds = sqrtf(sqf(X - sunX) + sqf(Y - HZN));
        if (ds < 6) c = lerpColor(c, lerpColor(0xFFF6C8, 0xFFD070, ds / 6), clamp01((6 - ds) * q * 1.5f));
        // Dark clouds drifting across, their undersides blazing in the sunset.
        // A few big clouds drifting by: puffy dark tops, flat undersides
        // blazing orange and gold in the sunset.
        for (int j = 0; j < (q > 0.6f ? 3 : 0); j++) {
          static const float CL[3][3] = {{6.8f, 7, 0}, {3.2f, 5.5f, 21}, {11.0f, 4.5f, 40}};  // height, width, spacing offset
          static const float LB[5][4] = {{-0.8f, 0.1f, 0.35f, 0.5f}, {-0.4f, -0.3f, 0.4f, 0.85f}, {0.1f, -0.55f, 0.45f, 1.0f},
                                         {0.55f, -0.2f, 0.4f, 0.75f}, {0.9f, 0.15f, 0.3f, 0.45f}};
          float w = CL[j][1], h = w * 0.6f, ccx = pmod(CL[j][2] + t * (0.35f + j * 0.12f) - off * 0.4f, 60) - 14, ccy = CL[j][0];
          if (fabsf(X - ccx) > w * 1.3f) continue;
          auto inside = [&](float yy) {
            if (yy > ccy + 0.35f * h + 0.5f * fsin(X * 0.8f + j * 2)) return false;
            for (auto &l : LB)
              if (sqf((X - ccx - l[0] * w) / (l[2] * w)) + sqf((yy - ccy - l[1] * h) / (l[3] * h)) < 1) return true;
            return false;
          };
          if (!inside(Y)) continue;
          float under = clamp01(1 - (ccy + 0.35f * h - Y) / 2.6f);  // near the flat bottom
          uint32_t cc = lerpColor(0x5A4282, 0x8A4C7C, clamp01((Y - ccy + h) / (1.4f * h)));
          cc = lerpColor(cc, 0xF07838, under * 0.85f);
          if (!inside(Y + 1.1f / q)) cc = lerpColor(0xFFB040, 0xFFE070, 1 - j * 0.3f);  // the blazing rim
          c = cc;
        }
        // The city skyline, smaller toward the middle where it's furthest away.
        float bxF = X - off * 0.8f + 96;
        int bi = (int)floorf(bxF / 2.6f);
        float bo = bxF - bi * 2.6f;
        if (bo < 2.2f && q > 0.6f) {
          float far = clamp01(fabsf(X - sunX) / 12);
          float bh = (1.5f + fwHash(bi * 7 + 1200) * 6) * (0.35f + 0.65f * far);
          if (Y > HZN - bh) {
            bool lit = (X < sunX) == (bo > 1.3f);  // the side facing the sun
            c = lit ? 0x6A3C4C : 0x34243E;
            if (q > 0.6f && ((int)(Y * 1.5f) & 1) && fwHash(bi * 31 + (int)(Y * 1.5f) * 7 + (int)(bo * 2)) > 0.86f) c = 0xC88A48;  // windows
            c = lerpColor(c, 0xF08A40, (1 - far) * 0.45f);  // haze near the sun
          }
        }
      } else {
        // Below the horizon: the road, its barriers, and the sea either side.
        float p = (Y - HZN) / (32 - HZN), z = 3 / p, half = 19 * p + 1.0f, cr = centre(p);
        float aa = fabsf(X - cr), d = aa / half;
        bool band = (int)floorf((pos + z) * 0.45f) & 1;
        float lw = max(0.62f / q, 1.0f * p);
        if (d < 1) {
          c = lerpColor(0x5A3C44, 0xA05A4C, sqf(1 - p));                      // asphalt, sheened by the sun far off
          c = lerpColor(c, 0xD07050, clamp01(1 - aa / (half * 0.5f)) * sqf(sqf(1 - p)) * 0.6f);
          if (aa > half - lw * 1.5f) c = 0xF0B028;                                         // yellow edge lines
          else if (band && fabsf(aa - half / 3) < lw * 0.8f) c = 0xF0E4E0;          // dashed lane lines
        } else if (d < 1.06f) c = 0x2A1C24;
        else if (d < 1.22f) c = 0xE0B8A0;                         // the low barrier, lit by the sun
        else {
          // The sea, dark purple with glints of gold.
          c = lerpColor(0x4A2C5C, 0x141430, clamp01(p * 2.5f));
          int r = (int)(Y * 2), sg = (int)floorf((X - off + r * 3.7f) / 3);
          float g = fwHash(r * 53 + sg * 7 + (int)(t * 1.2f + fwHash(r * 3 + sg) * 9) * 101);
          if (g > 0.82f) c = lerpColor(c, 0xF0A070, (g - 0.82f) * 4 * (1 - p * 0.7f));
        }
        c = lerpColor(c, 0xF08850, sqf(sqf(1 - p)) * 0.5f);                         // haze at the horizon
      }
      fb[y][x] = c;
    }
  }
  glow32(sunX, HZN, 16, 0x502010, 1);

  // Palms and street lamps along both sides, far ones first.
  const float GAP = 7;
  for (int k = (int)(pos / GAP) + 10; k > (int)(pos / GAP); k--) {
    float dd = k * GAP - pos;
    if (dd < 3.3f) continue;
    float p = 3 / dd, gy = HZN + p * (32 - HZN), fog = clamp01(1 - p * 2.2f) * 0.55f;
    if (q < 0.6f && p < 0.3f) continue;  // one panel: only the nearer ones, so it stays readable
    for (int side = -1; side <= 1; side += 2) {
      float gx = centre(p) + side * ((19 * p + 1.0f) * 1.14f + 0.5f);
      if (k % 3 == 0) {  // a street lamp, its arm reaching over the road
        uint32_t pc = lerpColor(0x6A5060, 0xC06A58, fog);
        aaLine(gx, gy, gx, gy - 24 * p, 0.45f * p + 0.15f, 0.3f * p + 0.12f, pc);
        aaLine(gx, gy - 24 * p, gx - side * 4 * p, gy - 24.5f * p, 0.3f * p + 0.12f, 0.25f * p + 0.1f, pc);
        aaDisc((gx - side * 4 * p) * q, (gy - 24 * p) * q, 0.5f * p * q + 0.2f, 0xFFE0A0, 0.9f);
        glow32(gx - side * 4 * p, gy - 24 * p, 1.5f + 4 * p, 0x503010, 0.7f);
        continue;
      }
      // A palm: a leaning trunk and a crown of drooping fronds, dark against the sky.
      float lean = side * 2.5f * p, hgt = 22 * p, tx = gx + lean, ty = gy - hgt;
      uint32_t trunk = lerpColor(0x5A3A2C, 0xC06A58, fog), leaf = lerpColor(0x3E5A1C, 0xB06A50, fog), lit = lerpColor(0xC8B040, 0xE09A60, fog);
      aaLine(gx, gy, tx, ty, 0.7f * p + 0.15f, 0.45f * p + 0.12f, trunk);
      float sway = 0.15f * fsin(t * 1.3f + k);
      for (int f = 0; f < 7; f++) {
        float ang = -2.9f + f * 0.97f + sway, L = (5.5f + 1.5f * fwHash(f + k * 7)) * p;
        float ex = tx + fcos(ang) * L, ey = ty + fsin(ang) * L * 0.6f + L * 0.45f;
        float mx = tx + fcos(ang) * L * 0.5f, my = ty + fsin(ang) * L * 0.4f;
        aaLine(tx, ty, mx, my, 0.55f * p + 0.15f, 0.45f * p + 0.12f, leaf);
        aaLine(mx, my, ex, ey, 0.45f * p + 0.12f, 0.12f * p + 0.08f, leaf);
        aaLine(tx, ty - 0.3f * p, mx, my - 0.3f * p, 0.25f * p + 0.05f, 0.18f * p + 0.05f, lit, 0.8f);  // the sun on the top edge
      }
    }
  }
  // The car, easing toward the inside of each bend, the suspension gently bobbing.
  // Snapped to whole pixels so its shape never shimmers as it moves.
  int carPx = (int)roundf((16 - curve * 1.6f) * q);
  if (S > 1) drawSportsCar(carPx / q, 31.6f, q);
  else {  // one panel: a small hand-drawn car, easier to read than a scaled one
    static const char *const CAR[4] = {"..wDDw..", "HHHHHHHH", "LRKKKKRL", "TTssssTT"};
    for (int r = 0; r < 4; r++)
      for (int i = 0; i < 8; i++) {
        int x = carPx - 4 + i, y = H - 4 + r;
        switch (CAR[r][i]) {
          case 'w': setPx(x, y, 0xD02028); break;
          case 'D': setPx(x, y, 0x3A1620); break;
          case 'H': setPx(x, y, 0xFF5038); break;
          case 'R': setPx(x, y, 0xB01018); break;
          case 'K': setPx(x, y, 0x1C0A0E); break;
          case 'L': setPx(x, y, 0xFF8A60); break;
          case 'T': setPx(x, y, 0x0E0A0C); break;
          case 's': blendPx(x, y, 0x000000, 0.6f); break;
        }
      }
    glow32((carPx - 3.5f) / q, 30, 3, 0x400806, 0.8f), glow32((carPx + 3.5f) / q, 30, 3, 0x400806, 0.8f);
  }
  gammaAll();
}


// ---- Snowman on four panels: on a snowy night a snowball rolls in, growing
// and leaving a track, and two more are stacked on top. He gets coal eyes, a
// smile and buttons, a carrot nose, stick arms, a striped scarf and a top
// hat, then waves under the moon. Morning comes, a robin lands on his hat,
// the sun warms him and he slowly melts into a puddle with his hat, scarf
// and carrot, and the snow starts falling again. Positions in canvas pixels.
void fxSnowman32() {
  const float LEN = 30, GX = 15.5f, GROUND = 26;
  static float flakes[36][3];
  if (storyStart(LEN))
    for (auto &f : flakes) f[0] = rnd(0, 32), f[1] = rnd(-32, 26), f[2] = rnd(0.4f, 1);
  float t = storyT, tt = tsec, dt = sdt();
  float day = ease(seg(13.5f, 16)) * (1 - ease(seg(25, 27.5f)));
  float melt = ease(seg(18, 25.5f)), m = 1 - 0.84f * melt;
  // Sky, with stars and a crescent moon at night and the sun by day.
  uint32_t top = lerpColor(0x060E2A, 0x2A66CC, day), low = lerpColor(0x22305C, 0xB0D4F2, day);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) fb[y][x] = lerpColor(top, low, clamp01(y / 22.0f));
  for (int i = 0; i < 22; i++) {
    float sx = fwHash(i * 7 + 900) * 32, sy = fwHash(i * 13 + 910) * 16, tw = 0.5f + 0.5f * fsin(tt * (1.5f + fwHash(i + 920)) + i);
    blendPx((int)sx, (int)sy, 0xF0F4FF, (1 - day) * (0.3f + 0.6f * tw));
  }
  if (day < 1) {
    aaDisc(6, 5.5f, 2.6f, 0xF4F0D0, 1 - day);
    aaDisc(7.3f, 4.7f, 2.3f, top, 1 - day);  // the dark side, making a crescent
    glow32(6, 5.5f, 7, 0x141C30, 1 - day);
  }
  if (day > 0) {
    float sy = lerpf(24, 5, day);
    glow32(25.5f, sy, 10, 0x503A10, day);
    aaDisc(25.5f, sy, 2.8f, 0xFFF0A0, 1);
  }
  // Snowy hills far off, with pine trees.
  uint32_t far = lerpColor(0x26345E, 0xC8DAF2, day), farD = lerpColor(0x1C2850, 0x98B2E0, day);
  for (int x = 0; x < W; x++) {
    float hy = 19.5f + 1.4f * fsin(x * 0.23f + 1) + 0.7f * fsin(x * 0.61f);
    for (int y = (int)hy; y < H; y++) blendPx(x, y, lerpColor(far, farD, clamp01((y - hy) / 6)), clamp01(y + 1 - hy));
  }
  static const float TREE[5][3] = {{2.5f, 21, 8}, {6.5f, 20.5f, 6}, {9, 21.5f, 4.5f}, {26.5f, 21, 7.5f}, {30, 20.5f, 9}};
  uint32_t pine = lerpColor(0x0A2A26, 0x1E6040, day), pineSnow = lerpColor(0x8090C0, 0xF4F8FF, day);
  for (auto &tr : TREE) {
    float bx = tr[0], by = tr[1], h = tr[2];
    aaLine(bx, by, bx, by + 1.2f, 0.4f, 0.4f, lerpColor(0x2A1A14, 0x5A3A22, day));
    for (int k = 0; k < 3; k++) {  // three tiers, each tipped with snow
      float ty = by - h * (0.25f + k * 0.28f), w = h * (0.42f - k * 0.1f);
      for (int y = (int)(ty - h * 0.3f); y <= (int)ty; y++) {
        float hw = w * clamp01((y + 0.5f - (ty - h * 0.3f)) / (h * 0.3f));
        for (int x = (int)(bx - hw); x <= (int)(bx + hw); x++) {
          float a = clamp01(hw + 0.5f - fabsf(x + 0.5f - bx));
          blendPx(x, y, y < ty - h * 0.18f ? pineSnow : pine, a);
        }
      }
    }
  }
  // The snowy ground, lit by the moon or the sun, with glints by day.
  uint32_t snowLit = lerpColor(0x4A5E96, 0xC4D8F4, day), snowSh = lerpColor(0x2A3A6A, 0x8EAAD8, day);
  for (int x = 0; x < W; x++) {
    float gy = GROUND - 1.2f + 0.6f * fsin(x * 0.3f);
    for (int y = (int)gy; y < H; y++) {
      uint32_t c = lerpColor(snowLit, snowSh, clamp01((y - gy) / 9) * 0.6f);
      if (day > 0.3f && fwHash(x * 31 + y * 17 + 930) > 0.93f && fsin(tt * 3 + x * 1.7f + y) > 0.6f) c = 0xFFFFFF;
      blendPx(x, y, c, clamp01(y + 1 - gy));
    }
  }
  // The snowball rolls in, growing and leaving a track behind it.
  float roll = ease(seg(0, 3.5f));
  float rb = lerpf(1.3f, 5.0f, roll), bx = lerpf(-3, GX, roll);
  if (bx > 0) aaLine(-1, GROUND + 0.4f, bx - 1, GROUND + 0.4f, 0.5f, lerpf(0.4f, 1.2f, roll), snowSh, 0.6f);
  // A puddle spreads as he melts.
  if (melt > 0) {
    float pw = 4 + 9 * melt, ph = 0.8f + 1.4f * melt;
    for (int y = (int)(GROUND - ph); y <= (int)(GROUND + ph) + 1; y++)
      for (int x = (int)(GX - pw - 1); x <= (int)(GX + pw + 1); x++) {
        float d = sqrtf(sqf((x + 0.5f - GX) / pw) + sqf((y + 0.5f - GROUND - 0.4f) / ph));
        if (d < 1) blendPx(x, y, lerpColor(0x6AA8E8, 0xC8E8FF, clamp01(0.5f - (y + 0.5f - GROUND) / ph)), clamp01((1 - d) * pw) * melt);
      }
  }
  // His shadow on the snow, so he stands out from the ground.
  if (bx > -2) {
    float sw = rb * 1.5f * (1 + 0.5f * melt);
    for (int y = (int)GROUND - 1; y <= (int)GROUND + 2; y++)
      for (int x = (int)(bx - sw - 1); x <= (int)(bx + sw + 1); x++) {
        float d = sqrtf(sqf((x + 0.5f - bx - 1) / sw) + sqf((y + 0.5f - GROUND - 0.5f) / 1.3f));
        if (d < 1) blendPx(x, y, snowSh, clamp01((1 - d) * 3) * 0.8f);
      }
  }
  // A ball of snow: solid bright white, shaded only round its edge.
  uint32_t lit = lerpColor(0xE8EEFF, 0xFFFFFF, day), shade = lerpColor(0x7A8EC8, 0xA0B8E4, day);
  auto ball = [&](float x, float y, float r) {
    float rx = r * (1 + 0.7f * (1 - m)), ry = r * m;
    for (int py = (int)(y - ry - 1); py <= (int)(y + ry + 1); py++)
      for (int px = (int)(x - rx - 1); px <= (int)(x + rx + 1); px++) {
        float dx = (px + 0.5f - x) / rx, dy = (py + 0.5f - y) / ry, d = sqrtf(dx * dx + dy * dy);
        if (d >= 1.05f) continue;
        float l = clamp01(1.25f - 1.7f * max(0.0f, d - 0.55f) + 0.25f * (dx * 0.6f - dy * 0.8f));
        blendPx(px, py, lerpColor(shade, lit, l), clamp01((1 - d) * min(rx, ry) + 0.5f));
      }
  };
  float ryB = rb * m, byB = GROUND - ryB + 0.3f;
  ball(bx, byB, rb);
  if (roll < 1)  // flecks that turn as it rolls
    for (int k = 0; k < 3; k++) {
      float a = bx / rb + k * 2.1f;
      blendPx((int)(bx + rb * 0.6f * fcos(a)), (int)(byB + rb * 0.6f * fsin(a)), shade, 0.7f);
    }
  float midDrop = ease(seg(3.5f, 4.6f)), headDrop = ease(seg(4.8f, 5.9f));
  float rm = 3.7f, rh = 2.9f, ryM = rm * m, ryH = rh * m;
  float myT = byB - ryB - ryM * 0.8f, hyT = myT - ryM - ryH * 0.8f;
  float my = lerpf(-6, myT, midDrop), hy = lerpf(-6, hyT, headDrop);
  if (midDrop > 0) ball(GX, my, rm);
  if (headDrop > 0) ball(GX, hy, rh);
  bool upright = melt < 0.6f;
  uint32_t coal = 0x0A0A0E, stick = 0x8A5228, carrot = 0xFF6A08;
  // Stick arms (the right one waves), drooping as he melts.
  if (t > 8) {
    float wave = t > 11 && t < 14.5f ? 0.5f * fsin((t - 11) * 7) : 0, droop = melt * 1.0f;
    for (int s = -1; s <= 1; s += 2) {
      float a = 0.6f - droop + (s > 0 ? wave : 0);  // angle above level
      float sx = GX + s * rm * 0.85f * (1 + 0.7f * (1 - m)), sy = my - ryM * 0.15f;
      float ex = sx + s * 5 * fcos(a), ey = sy - 5 * fsin(a);
      aaLine(sx, sy, ex, ey, 0.6f, 0.45f, stick);
      aaLine(lerpf(sx, ex, 0.75f), lerpf(sy, ey, 0.75f), ex + s * 0.6f, ey - 1.6f, 0.35f, 0.3f, stick);  // twig fingers
      aaLine(ex, ey, ex + s * 1.4f, ey - 0.6f, 0.35f, 0.3f, stick);
    }
  }
  // Buttons and face pop on one at a time.
  if (midDrop >= 1)
    for (int k = 0; k < 3; k++)
      if (t > 6.4f + k * 0.2f) aaDisc(GX, my - ryM * 0.45f + k * ryM * 0.45f, 0.7f, coal, 1);
  if (headDrop >= 1) {
    if (t > 7.0f) aaDisc(GX - 1.1f, hy - ryH * 0.3f, 0.7f, coal, 1), aaDisc(GX + 1.1f, hy - ryH * 0.3f, 0.7f, coal, 1);
    if (t > 7.4f) aaLine(GX + 0.2f, hy + 0.1f * ryH, GX + (upright ? 3.6f : 2.4f), hy + 0.35f * ryH + (upright ? 0 : 1.2f), 0.8f, 0.2f, carrot);
    if (t > 7.8f && upright)
      for (int k = 0; k < 5; k++) {
        float u = (k - 2) / 2.0f;
        setPx((int)floorf(GX + u * 1.6f), (int)floorf(hy + ryH * 0.45f + 0.5f * (1 - u * u)), coal);
      }
  }
  // A red scarf with white stripes, its end blowing in the breeze.
  if (t > 9) {
    float k = ease(seg(9, 9.8f)), ny = hy + ryH * 0.85f, hw = rh * 1.05f * (1 + 0.7f * (1 - m));
    uint32_t red = 0xE8141E;
    aaLine(GX - hw * k, ny, GX + hw * k, ny, 1.1f, 1.1f, red);
    float sw = 0.8f * fsin(tt * 2.2f);
    float ex = GX - 1.8f + sw - melt * 2, ey = ny + 4.2f * k * (upright ? 1 : 0.3f);
    aaLine(GX - 1.6f, ny, ex, ey, 0.95f, 0.85f, red);
    for (int s = 1; s <= 2; s++) aaLine(lerpf(GX - 1.6f, ex, s / 3.0f) - 0.7f, lerpf(ny, ey, s / 3.0f), lerpf(GX - 1.6f, ex, s / 3.0f) + 0.7f, lerpf(ny, ey, s / 3.0f), 0.3f, 0.3f, 0xF0F0F0);
  }
  // The top hat drops on last; when he's melted it lies tipped on the puddle.
  if (t > 10) {
    float hb = upright ? lerpf(-4, hy - ryH * 0.85f, ease(seg(10, 10.9f))) : GROUND - 0.4f;
    float hx = upright ? GX + 0.3f : GX + 6.5f, tilt = upright ? 0.15f : -0.1f;
    uint32_t hat = 0x2A2836, band = 0xE8141E;
    aaLine(hx - 3, hb + tilt * 1.5f, hx + 3, hb - tilt * 1.5f, 0.6f, 0.6f, hat);
    for (int k = 0; k < 9; k++) {
      float f = k / 8.0f, cxh = hx + tilt * 4.5f * f, cyh = hb - 0.4f - f * 4.2f;
      aaLine(cxh - 1.9f, cyh + tilt * 0.9f, cxh + 1.9f, cyh - tilt * 0.9f, 0.5f, 0.5f, k < 2 ? band : hat);
      if (k >= 2) blendPx((int)floorf(cxh + 1.6f), (int)floorf(cyh), 0x6A6684, 0.9f);  // a sheen down one side
    }
  }
  // A robin flies in and sits on the hat for a while.
  if (t > 15 && t < 20) {
    float hatTop = hyT - ryH * 0.85f - 5;
    float in = ease(seg(15, 16.5f)), out = ease(seg(18.4f, 20));
    float rx = lerpf(34, GX + 0.8f, in) + 18 * out, ry = lerpf(8, hatTop, in) - 12 * out;
    if (in < 1 || out > 0) flyBird(rx, ry, 1.0f, tt * 18, 0x4A3020);
    else {
      float hop = fabsf(fsin(tt * 3)) > 0.95f ? 0.4f : 0;
      aaDisc(rx, ry - 0.9f - hop, 1.1f, 0x6A4628, 1);
      aaDisc(rx - 0.5f, ry - 0.6f - hop, 0.7f, 0xF04A1A, 1);  // red breast
      aaDisc(rx - 0.9f, ry - 1.9f - hop, 0.75f, 0x5A3C22, 1);
      blendPx((int)(rx - 1.4f), (int)(ry - 2.2f - hop), 0x000000, 0.9f);
      blendPx((int)(rx + 1.4f), (int)(ry - 1.2f - hop), 0x4A3020, 0.9f);  // tail
    }
  }
  // Drips while he melts.
  if (melt > 0 && melt < 0.95f)
    for (int k = 0; k < 4; k++) {
      float ph = pmod(tt * 0.9f + k * 0.37f, 1);
      float dxp = GX + (k - 1.5f) * rb * 0.7f;
      blendPx((int)dxp, (int)(byB + ryB * 0.6f + ph * 2.5f), 0xA8D8FF, 0.8f * (1 - ph));
    }
  // Snow falls before the sun comes out and again after it sets.
  float snow = 1 - seg(12, 13.5f) * (1 - seg(26, 27.5f));
  for (auto &f : flakes) {
    f[1] += (2 + 2.5f * f[2]) * dt;
    f[0] += 0.8f * fsin(tt * 1.5f + f[1] * 0.3f + f[2] * 9) * dt;
    if (f[1] > GROUND + 4) f[0] = rnd(0, 32), f[1] = rnd(-4, -1);
    if (f[1] >= 0 && snow > 0) {
      if (f[2] > 0.8f) aaDisc(f[0], f[1], 0.6f, 0xF4F8FF, snow * 0.9f);
      else blendPx((int)pmod(f[0], 32), (int)f[1], 0xE8F0FF, snow * (0.5f + f[2] * 0.5f));
    }
  }
  storyFade(LEN);
}

// ============================================================================
// Rainbow Falls and Lighthouse. Both are laid out on a 32x32 grid and scaled
// to the canvas, so they draw on one panel or four. aaLine and glow32 already
// take 32-grid positions; discs are scaled here.
// ============================================================================

// ---- Rainbow Falls: a waterfall pours between mossy cliffs into a pool. The
// clouds drift off the sun, and a bright rainbow (with a faint second one)
// grows in the spray and shimmers as the mist billows; swallows dart past.
// Later a cloud covers the sun and the rainbow fades, ready to start again.
void fxRainbowFalls() {
  const float LEN = 32;
  storyStart(LEN);
  float t = storyT, tt = tsec, q = W / 32.0f, iq = 32.0f / W;
  float sun = ease(seg(2, 6.5f)) * (1 - ease(seg(24, 29)));
  // Rainbow, outside to inside.
  static const uint32_t RB[7] = {0xFF1010, 0xFF7000, 0xFFE000, 0x18D030, 0x1070FF, 0x4A20E0, 0x9A20E0};
  auto bow = [&](float f) {  // f: 0 red edge .. 1 violet edge
    float p = clamp01(f) * 6;
    int i = min(5, (int)p);
    return lerpColor(RB[i], RB[i + 1], p - i);
  };
  uint32_t skyT = lerpColor(0x4A6A9C, 0x2A7AE8, sun), skyL = lerpColor(0x9AA8BC, 0xB8E0F8, sun);
  const float LIP = 10, POOL = 25.5f, FL = 12.6f, FR = 19.4f;
  for (int py = 0; py < H; py++)
    for (int px = 0; px < W; px++) {
      float X = (px + 0.5f) * iq, Y = (py + 0.5f) * iq;
      uint32_t c = lerpColor(skyT, skyL, clamp01(Y / 14));
      // Far green hills behind the falls.
      float hill = 11 + 1.2f * fsin(X * 0.35f + 1) + 0.6f * fsin(X * 0.9f);
      if (Y > hill) c = lerpColor(c, lerpColor(0x3A7A6A, 0x4A9A6A, sun), clamp01((Y - hill) * q + 0.5f));
      // The cliffs on either side, mossy on top, with ledges.
      float d = min(X, 32 - X), topC = 6.5f + 0.2f * d + 0.8f * fsin(X * 0.7f);
      float wall = X < 16 ? FL - 0.4f * fsin(Y * 0.6f) : 32 - FR - 0.4f * fsin(Y * 0.6f + 2);
      bool cliff = d < wall + (Y > POOL ? 0 : 0.0f) && Y > topC && Y < POOL + 1.5f;
      if (cliff) {
        float n = vnoise(X * 0.5f, Y * 0.5f), ledge = fabsf(pmod(Y + 0.6f * fsin(X * 0.5f), 4.2f) - 0.4f) < 0.45f;
        uint32_t r = lerpColor(0x6A6058, 0x3A3632, clamp01(n * 0.8f + (wall - d) * 0.06f));
        if (ledge) r = lerpColor(r, 0x2A2622, 0.55f);
        if (Y < topC + 1.6f) r = lerpColor(0x3E8A2A, 0x5AB034, sun * 0.6f);  // grass on top
        else if (vnoise(X * 0.8f + 9, Y * 0.8f) > 0.62f) r = lerpColor(r, 0x3A7A2A, 0.7f);  // moss
        r = lerpColor(r, 0xFFF0D0, 0.12f * sun * clamp01((wall - d) * 0.3f));  // sunlit toward the falls
        c = lerpColor(c, r, clamp01((wall - d) * q * 2 + 0.5f) * clamp01((Y - topC) * q + 0.5f));
      }
      // The river at the top and the falling water, streaked and moving.
      if (X > FL - 0.6f && X < FR + 0.6f && Y > LIP - 1.4f && Y < POOL + 0.5f) {
        float s = vnoise(X * 1.3f, Y * 0.16f - tt * 2.4f), s2 = vnoise(X * 2.6f + 7, Y * 0.3f - tt * 3.4f);
        float k = Y < LIP ? 0.25f + 0.3f * s : 0.35f + 0.5f * s * s + 0.25f * s2;
        uint32_t w = lerpColor(0x2A78B4, 0xF4FCFF, clamp01(k));
        if (fabsf(Y - LIP) < 0.6f) w = lerpColor(w, 0xFFFFFF, 0.5f);  // the lip
        float edge = min(X - (FL - 0.6f), FR + 0.6f - X);
        c = lerpColor(c, w, clamp01(edge * q * 1.5f + 0.3f));
      }
      // The pool, with foam where the water lands and ripples spreading.
      if (Y > POOL) {
        float dd = fabsf(X - 16) / 9 + (Y - POOL) / 6;
        float rip = 0.5f + 0.5f * fsin(sqrtf(sqf((X - 16) * 0.6f) + sqf((Y - POOL) * 1.6f)) * 2.2f - tt * 3);
        uint32_t w = lerpColor(0x2A86C0, 0x165A90, clamp01((Y - POOL) / 6));
        w = lerpColor(w, 0x9AD8F0, rip * 0.25f * clamp01(1 - dd));
        w = lerpColor(w, 0xF0FAFF, clamp01(1.2f - dd * 2.2f) * (0.6f + 0.4f * vnoise(X * 0.9f, tt * 2)));
        c = w;
        if (sun > 0.5f && fwHash(px * 31 + py * 17 + (int)(tt * 5) * 7) > 0.985f) c = lerpColor(c, 0xFFFFFF, 0.45f * sun);  // glints
      }
      // Grass and rocks along the front bank.
      float bank = 30.2f + 0.8f * fsin(X * 0.5f) + 0.6f * fsin(X * 1.3f + 1);
      if (Y > bank) c = lerpColor(c, lerpColor(0x2A6A22, 0x3E9A2C, sun), clamp01((Y - bank) * q + 0.5f));
      // The rainbow in the spray, with a faint second bow outside it.
      if (sun > 0) {
        float r = sqrtf(sqf(X - 16) + sqf(Y - 30)), mist = vnoise(X * 0.3f + tt * 0.25f, Y * 0.3f - tt * 0.4f);
        float low = 0.55f + 0.45f * clamp01((Y - 4) / 16);
        float f = (16 - r) / 6.5f;
        if (f > 0 && f < 1)
          c = lerpColor(c, bow(f), sun * 0.8f * low * (0.75f + 0.25f * mist) * clamp01(min(f, 1 - f) * 6.5f * q + 0.3f));
        float g = (r - 18) / 3.5f;
        if (W > 16 && g > 0 && g < 1)
          c = lerpColor(c, bow(g), sun * 0.28f * low * clamp01(min(g, 1 - g) * 3.5f + 0.2f));
      }
      // Spray billowing up where the falls land.
      float md = sqrtf(sqf((X - 16) / 9) + sqf((Y - 25) / 6));
      if (md < 1) {
        float n = vnoise(X * 0.35f + tt * 0.3f, Y * 0.35f - tt * 0.6f);
        c = lerpColor(c, 0xF0F8FF, (1 - md) * (0.25f + 0.35f * n));
      }
      fb[py][px] = c;
    }
  // Clouds: one drifts off the sun at the start, another drifts over at the end.
  auto cloud = [&](float x, float y, float a) {
    static const float P[5][3] = {{-3.2f, 0.6f, 2.2f}, {-1.2f, -0.6f, 2.8f}, {1.4f, -0.9f, 3.0f}, {3.6f, 0.3f, 2.3f}, {0.6f, 0.9f, 2.4f}};
    for (auto &p : P) aaDisc((x + p[0]) * q, (y + p[1] + 0.6f) * q, p[2] * q, 0xA8B0C0, a);
    for (auto &p : P) aaDisc((x + p[0]) * q, (y + p[1] - 0.2f) * q, (p[2] - 0.5f) * q, 0xF4F6FA, a);
  };
  cloud(lerpf(6, -9, ease(seg(1, 7))), 3.5f, 1);
  cloud(lerpf(41, 8, ease(seg(22, 29))), 3, 1);
  cloud(pmod(tt * 0.6f, 52) - 10, 6.5f, 0.6f);
  // Swallows darting past.
  for (int i = 0; i < 2; i++) {
    float bx = pmod(tt * (5 + i * 1.5f) + i * 23, 46) - 7, by = 5.5f + i * 3 + 1.8f * fsin(tt * 0.9f + i * 2);
    flyBird(bx, by, 0.9f, tt * 14 + i * 2, 0x1A1E2A);
  }
  gammaAll();
}

// ---- Lighthouse: a red-and-white lighthouse on a rocky point at night. Its
// beam sweeps round, flashing bright each time it faces you; waves break on
// the rocks, the moon glitters on the sea, stars twinkle and a little boat
// with a light passes along the horizon.
void fxLighthouse() {
  storyStart(40);  // it just carries on; the clock only tells autoplay when it may move on
  float tt = tsec, q = W / 32.0f, iq = 32.0f / W;
  const float SEA = 19.5f, LX = 25.5f, LY = 4.6f, BASE = 15.2f;
  float phi = tt * 0.85f, beamX = fcos(phi), flash = powf(max(0.0f, fsin(phi)), 10);
  auto rockTop = [](float X) { return 21.8f - 6.6f * smooth01((X - 16.5f) / 8) + 0.5f * fsin(X * 1.7f) + 0.3f * fsin(X * 3.1f); };
  for (int py = 0; py < H; py++)
    for (int px = 0; px < W; px++) {
      float X = (px + 0.5f) * iq, Y = (py + 0.5f) * iq;
      uint32_t c;
      if (Y < SEA) {
        c = lerpColor(0x030820, 0x1E3858, clamp01(Y / SEA));
        float cl = vnoise(X * 0.12f + tt * 0.05f, Y * 0.5f);  // faint moonlit clouds
        c = lerpColor(c, 0x3A4A6A, clamp01((cl - 0.55f) * 2) * 0.5f * clamp01((SEA - Y) / 6));
        float sh = fwHash(px * 73 + py * 151 + 960);  // stars, twinkling
        if (sh > 0.965f && Y < SEA - 3) c = lerpColor(c, 0xF0F4FF, (0.25f + 0.5f * (0.5f + 0.5f * fsin(tt * (1 + sh * 3) + px * 2.1f + py))) * clamp01((SEA - 3 - Y) / 4));
      } else {
        float d = (Y - SEA) / (32 - SEA);
        c = lerpColor(0x12345A, 0x050F22, clamp01(d));
        float n = vnoise(X * 0.35f + tt * 0.25f, Y * 1.4f - tt * 0.3f);
        c = lerpColor(c, 0x24507A, clamp01(n - 0.45f) * 0.9f);
        // The moon's path of light, glittering.
        float wid = 0.8f + (Y - SEA) * 0.3f;
        if (fabsf(X - 7) < wid) {
          float g = vnoise(X * 2.4f, Y * 3.0f - tt * 1.5f);
          c = lerpColor(c, 0xD8E4F4, clamp01((g - 0.45f) * 2.2f) * (1 - fabsf(X - 7) / wid) * 0.75f);
        }
        // The beam's glow on the water as it sweeps past.
        float bw = clamp01(1 - fabsf((X - LX) / 30 - beamX * 0.8f) * 2.5f);
        c = lerpColor(c, 0x6A6A50, bw * bw * 0.35f * fabsf(beamX) * clamp01(1 - (Y - SEA) / 8));
      }
      // The rocky point.
      float rt = rockTop(X);
      if (X > 14 && Y > rt) {
        float n = vnoise(X * 0.7f, Y * 0.7f);
        uint32_t r = lerpColor(0x4A4C5A, 0x22242E, clamp01(n * 0.9f + (Y - rt) * 0.05f));
        if (Y < rt + 1.2f && X > 19) r = lerpColor(0x1E3A26, 0x2E5232, n);  // grass on top
        else if (Y < rt + 0.9f) r = lerpColor(r, 0x7A8498, 0.6f);         // moonlit edge
        c = lerpColor(c, r, clamp01((Y - rt) * q + 0.5f));
      }
      // The tower: tapered, striped red and white, rounded by shading.
      if (Y > LY + 1.6f && Y < BASE + 1) {
        float f = (Y - (LY + 1.6f)) / (BASE + 1 - LY - 1.6f), hw = lerpf(1.6f, 2.7f, f) * (W > 16 ? 1 : 1.4f), u = (X - LX) / hw;
        if (fabsf(u) < 1.2f) {
          bool red = (int)floorf((Y - LY - 1.6f) / (W > 16 ? 2.4f : 3.4f)) & 1;
          uint32_t b = red ? 0xC81E1E : 0xE8ECF4;
          b = lerpColor(b, 0x101420, clamp01(0.1f + 0.4f * (u + 1) / 2));  // lit by the moon on the left
          if (!red && fabsf(u) < 0.3f && fabsf(pmod(Y, 4.8f) - 2.4f) < 0.5f) b = lerpColor(0xFFD070, 0x806020, 0.3f);  // a lit window
          c = lerpColor(c, b, clamp01((1 - fabsf(u)) * hw * q * 2 + 0.5f));
        }
      }
      // The beam: a pale cone reaching out to one side, longest side-on.
      float dx = X - LX, dy = Y - LY;
      if (dx * beamX > 0) {
        float along = fabsf(dx) / (40 * fabsf(beamX) + 0.01f);
        if (along < 1) {
          float half = 0.7f + fabsf(dx) * 0.15f, perp = fabsf(dy - 0.06f * fabsf(dx));
          float k = (1 - along) * clamp01(1 - perp / half) * sqrtf(fabsf(beamX));
          c = lerpColor(c, 0xFFF2C8, min(1.0f, k * 0.8f));
        }
      }
      fb[py][px] = c;
    }
  // Stars and the moon.
  glow32(7, 5, 9, 0x1A2234, 1);
  aaDisc(7 * q, 5 * q, 2.4f * q, 0xF4EED0, 1);
  aaDisc(6.3f * q, 4.4f * q, 0.6f * q, 0xD8D0B0, 0.6f);
  // A little boat with a light, passing along the horizon.
  float bx = pmod(tt * 0.7f, 50) - 6;
  if (bx < 18) {
    aaLine(bx - 1.6f, SEA + 0.3f, bx + 1.6f, SEA + 0.3f, 0.5f, 0.4f, 0x0A0C14);
    aaLine(bx, SEA, bx, SEA - 2.4f, 0.2f, 0.15f, 0x2A2C38);
    glow32(bx + 0.8f, SEA - 0.6f, 2, 0x403010, 1);
    blendPx((int)((bx + 0.8f) * q), (int)((SEA - 0.4f) * q), 0xFFD080, 0.9f);
  }
  // The gallery, the glowing lamp room and the roof.
  aaLine(LX - 2.4f, LY + 1.6f, LX + 2.4f, LY + 1.6f, 0.45f, 0.45f, 0x30323C);
  aaLine(LX - 0.8f, LY, LX + 0.8f, LY, 1.1f, 1.1f, lerpColor(0xFFD878, 0xFFFFFF, flash));
  aaLine(LX, LY - 2.6f, LX, LY - 1.4f, 0.2f, 1.6f, 0x7A1414);
  glow32(LX, LY, 4 + 10 * flash, lerpColor(0x604818, 0xFFF0C0, flash), 0.7f + flash);
  // Waves breaking on the rocks, one after another.
  for (int k = 0; k < 4; k++) {
    float wx = 15.5f + k * 1.6f, sp = powf(max(0.0f, fsin(tt * 1.1f + k * 0.9f)), 3);
    float wy = rockTop(wx) - 0.2f;
    if (sp > 0.02f) {
      aaDisc(wx * q, (wy - sp * 2.2f) * q, (0.8f + sp) * q, 0xD8E6F4, sp * 0.8f);
      aaDisc((wx - 0.8f) * q, (wy - sp * 1.2f) * q, (0.6f + sp * 0.6f) * q, 0xF0F6FF, sp * 0.6f);
    }
  }
  gammaAll();
}

// ---- Great Wave: a towering wave in the old Japanese woodblock style, with
// claws of foam, rearing up and drawing back over a little boat, with a snowy
// mountain at dusk behind. The frames are drawn ahead of time (tools/wave.py)
// and blended into each other here, so it moves smoothly.
#include "wavedata.h"
void fxGreatWave() {
  const float LOOP = 9;
  storyStart(LOOP * 2);
  float f = pmod(storyT / LOOP, 1) * WAVE_FRAMES;
  int a = (int)f % WAVE_FRAMES, b = (a + 1) % WAVE_FRAMES;
  float k = f - floorf(f);
  const uint8_t *A = W > 16 ? WAVE32[a] : WAVE16[a], *B = W > 16 ? WAVE32[b] : WAVE16[b];
  for (int y = 0; y < H; y++) {
    float v = (y + 0.5f) / H;
    uint32_t sky = v < 0.42f ? lerpColor(0x060C3C, 0x183C96, v / 0.42f) : lerpColor(0x183C96, 0xEB8C6E, clamp01((v - 0.42f) / 0.26f));
    for (int x = 0; x < W; x++) {
      int i = y * W + x, sh = (i & 1) * 4;
      int ca = A[i >> 1] >> sh & 15, cb = B[i >> 1] >> sh & 15;
      uint32_t p = ca ? WAVE_PAL[ca] : sky;
      fb[y][x] = ca == cb ? p : lerpColor(p, cb ? WAVE_PAL[cb] : sky, k);
    }
  }
  gammaAll();
}

// ---- Mountain Train: a red steam train crosses a stone viaduct below snowy
// peaks, puffing steam. Each time it comes by the season has changed: spring
// blossom, summer, an autumn sunset, then a snowy winter night with its
// windows and lamp lit. Everything but the train and the weather stays put.
void fxTrain() {
  const float PASS = 8, LEN = PASS * 4;
  static float bits[16][3];  // petals, leaves or snow: x, y, and its own speed
  if (storyStart(LEN))
    for (auto &p : bits) p[0] = rnd(0, 32), p[1] = rnd(0, 32), p[2] = rnd(0.5f, 1);
  enum { SKYA, SKYB, PEAK, PSHADE, HILL, VALLEY, TREE, WATER, STONE, SSHADE, BIT, NC };
  static const uint32_t SEASON[4][NC] = {
    {0x3A90F0, 0xC0E8FF, 0x8090C0, 0x5C6CA0, 0x58B840, 0x2C7A30, 0xFF78B0, 0x2888D8, 0xE8D0A8, 0xA88C68, 0xFFA0C8},  // spring
    {0x1060E8, 0x80D0FF, 0x7088B8, 0x4C6498, 0x2C9C30, 0x186020, 0x40C030, 0x1878D8, 0xF0D8A8, 0xB09068, 0x80E050},  // summer
    {0x5A2890, 0xFF9840, 0x704878, 0x502C60, 0xC87820, 0x70401C, 0xF06010, 0x3060A8, 0xE0B088, 0x9C6850, 0xFFA020},  // autumn
    {0x040A34, 0x203C88, 0x5068A8, 0x344888, 0xB8CCF0, 0x5870A8, 0xE8F0FF, 0x183C80, 0xA8A8C0, 0x68688C, 0xFFFFFF},  // winter
  };
  // The season turns while the train is out of sight.
  int s = min(3, (int)(storyT / PASS)), s0 = (s + 3) % 4;
  float t = storyT - s * PASS, turn = ease(clamp01(t / 1.0f)), q = W / 32.0f, iq = 32.0f / W;
  uint32_t C[NC];
  for (int i = 0; i < NC; i++) C[i] = lerpColor(SEASON[s0][i], SEASON[s][i], turn);
  float night = s == 3 ? turn : s == 0 ? 1 - turn : 0;
  uint32_t orb = lerpColor(s == 2 || (s == 3 && turn < 0.5f) ? 0xFFC040 : 0xFFF080, 0xF0F0E0, night);

  for (int py = 0; py < H; py++)
    for (int px = 0; px < W; px++) {
      float X = (px + 0.5f) * iq, Y = (py + 0.5f) * iq;
      uint32_t c = lerpColor(C[SKYA], C[SKYB], clamp01(Y / 18));
      if (night > 0 && Y < 11 && fwHash(px * 71 + py * 131 + 1100) > 0.95f) c = lerpColor(c, 0xFFFFFF, night * 0.7f);
      c = lerpColor(c, orb, clamp01((2.6f - sqrtf(sqf(X - 17.5f) + sqf(Y - 4.5f))) * q + 0.5f));
      // Snow-capped peaks, their right sides in shade.
      static const float PK[3][3] = {{6, 13, 10}, {17, 7, 8}, {27, 12, 10}};
      float top = 99, side = 0;
      for (auto &p : PK) {
        float y = 19 - p[1] * (1 - fabsf(X - p[0]) / p[2]);
        if (y < top) top = y, side = X - p[0];
      }
      if (Y > top && Y < 20) {
        bool cap = Y < 10.5f + 0.9f * fsin(X * 2.1f);
        c = cap ? (side > 0.5f ? 0xB8CCF0 : 0xFFFFFF) : side > 0.5f ? C[PSHADE] : C[PEAK];
      }
      if (Y > 17 + 1.1f * fsin(X * 0.45f + 1)) c = C[HILL];
      // The valley seen through the arches: trees and a river.
      if (Y > 22) {
        c = C[VALLEY];
        float tx = pmod(X, 8) - 4;
        if (fabsf(tx) < 1 && Y > 28) c = 0x6A4020;  // trunk
        if (sqf(tx) + sqf(Y - 26.5f) < (W > 16 ? 4.6f : 5.5f)) c = C[TREE];
        if (Y > 29) c = fsin(X * 0.9f - tsec * 1.6f + (int)Y * 2.2f) > 0.75f ? lerpColor(C[WATER], 0xFFFFFF, 0.45f) : C[WATER];
      }
      // The viaduct.
      if (Y > 20 && Y < 30) {
        float l = pmod(X, 8) - 4;
        bool open = fabsf(l) < 3 && (Y > 26 || sqf(l) + sqf(Y - 26) < 9);
        if (!open) c = l > 3 || (Y > 22 && Y < 23) ? C[SSHADE] : C[STONE];
      }
      fb[py][px] = c;
    }

  // The train, moving in whole pixels so its colours stay steady.
  static const char *const LOCO[] = {"KKKKK....KK.", ".RWWR.GG.KK.", ".RWWRRRRRRRR", ".RRRRRRRRRRR", ".RRRRGGGGGRL", ".KKKKKKKKKKK", ".OO.OO.OO.O."};
  static const char *const CAR[] = {"............", ".KKKKKKKKKK.", ".CCCCCCCCCC.", ".CWWCWWCWWC.", ".CGGGGGGGGC.", "KKKKKKKKKKKK", "..OO....OO.."};
  static const char *const LOCO16[] = {"KKK.K", "RWRRR", "RRRGL", "O.OO."}, *const CAR16[] = {".KKKK", ".CWCW", ".CGGG", "KO..O"};
  bool big = W > 16;
  int cw = big ? 12 : 5, rows = big ? 7 : 4, deck = big ? 20 : 10, total = cw * 3;
  auto nose = [&](float at) { return (at - 0.9f) / (PASS - 1.9f) * (W + total + 4 * q) ; };  // front of the engine
  int front = floorf(nose(t));
  auto ink = [&](char ch) -> uint32_t {
    switch (ch) {
      case 'K': return 0x302C3C;
      case 'R': return 0xF01818;
      case 'G': return 0xFFC030;
      case 'C': return 0x1C8850;
      case 'W': return lerpColor(0xC8F0FF, 0xFFD040, night);
      case 'L': return 0xFFF8B0;
    }
    return 0x706C80;  // wheels
  };
  if (t > 0.9f)
    for (int part = 0; part < 3; part++) {
      const char *const *art = part ? (big ? CAR : CAR16) : (big ? LOCO : LOCO16);
      for (int r = 0; r < rows; r++)
        for (int i = 0; i < cw; i++)
          if (art[r][i] != '.') setPx(front - (part + 1) * cw + i, deck - rows + r, ink(art[r][i]));
    }
  if (night > 0.5f && t > 0.9f) softGlow((front + 1) / (big ? 2.0f : 1.0f), (deck - (big ? 2.5f : 1.5f)) / (big ? 2.0f : 1.0f), 3.5f, 0xA08030, 1);
  // Steam from the chimney, left hanging behind as it goes.
  const float GAP = 0.24f, LIFE = 1.7f;
  for (int n = max(0, (int)((t - LIFE - 0.9f) / GAP)); n * GAP + 0.9f < t; n++) {
    float age = t - 0.9f - n * GAP, a = clamp01(age / LIFE);
    float x = nose(n * GAP + 0.9f) - 2 * q * (big ? 1 : 0.7f), y = deck - rows - (0.5f + 5.5f * a) * q;
    if (a < 1) aaDisc(x - age * 1.2f * q, y, (0.9f + 2.0f * a) * q, lerpColor(0xFFFFFF, 0xD0D4E0, a), 0.95f * (1 - a * a));
  }
  // Petals, leaves or snow drifting down; summer has a few swallows instead.
  if (s == 1) {
    for (int i = 0; i < 2; i++) flyBird(pmod(tsec * 4 + i * 6, 44) - 6, 6.5f + i * 2.5f + fsin(tsec + i), 1, tsec * 11 + i, 0x101830);
  } else {
    int n = s == 3 ? 16 : 8;
    for (int i = 0; i < n; i++) {
      auto &p = bits[i];
      p[1] += (s == 3 ? 4 : 2.6f) * p[2] * sdt(), p[0] += (0.5f + fsin(tsec * 1.2f + i)) * sdt();
      if (p[1] > 32) p[1] = -1, p[0] = rnd(0, 32);
      blendPx((int)(pmod(p[0], 32) * q), (int)floorf(p[1] * q), C[BIT], 0.9f * turn);
    }
  }
  gammaAll();
}

// ---- Turbo Road: a race seen from above ------------------------------------
// Lights out on the grid, through forest, desert, a broken bridge and a neon
// city at night, overtaking all the way; nitro, a jump, a photo finish and
// victory donuts. Lengths are in 32nds of the canvas; s runs along the road.
const float RACE_LEN = 35, RACE_HALF = 8.2f, RACE_Y = 22;
const float RACE_JUMP = 18.2f, RACE_AIR = 1.4f, RACE_FIN = 28.6f;
float raceZ[3], raceGap, raceFin;                 // where the scenery changes, the gap, the finish
struct RacePuff { float x, s, vx, vs, age, life; uint32_t c; } racePuffs[30];
struct RaceSkid { float x, s, a; } raceSkids[70];
int racePuffN, raceSkidN;

// Distance driven by time t: the speeds below, joined by straight lines.
float raceDist(float t) {
  static const float K[][2] = {{0, 0}, {3, 0}, {4.6f, 25}, {12.8f, 27}, {13.2f, 44}, {15, 44}, {16, 29}, {25.4f, 29}, {25.8f, 46}, {28.4f, 46}, {30.2f, 0}, {99, 0}};
  float d = 0;
  for (int i = 1; i < 12 && t > K[i - 1][0]; i++) {
    float u = min(t, K[i][0]) - K[i - 1][0], w = K[i][0] - K[i - 1][0];
    d += u * (K[i - 1][1] + 0.5f * (K[i][1] - K[i - 1][1]) * u / w);
  }
  return d;
}
// The middle of the road at s: straight at the start and the finish.
float raceMid(float s) {
  return (6 * fsin(s * 0.032f) + 1.2f * fsin(s * 0.07f)) * smooth01((s - 14) / 45) * smooth01((raceFin - 14 - s) / 45);
}
// The player's place across the road.
float raceLat(float t) {
  static const float K[][3] = {{7.3f, 8, -4}, {10.4f, 11.1f, 4}, {16.4f, 17.4f, 0}, {20, 20.8f, -4}, {23.6f, 24.4f, 4}, {24.7f, 25.3f, -4}, {28.9f, 29.8f, 0}};
  float x = 4;
  for (auto &k : K) x = lerpf(x, k[2], smooth01((t - k[0]) / (k[1] - k[0])));  // -4 and 4 are the lanes
  return x * 1.12f;
}
void racePuff(float x, float s, float vx, float vs, float life, uint32_t c) {
  racePuffs[racePuffN++ % 30] = {x, s, vx, vs, 0, life, c};
}

// A striped GT racer from above, size k. B body, H headlamp, K tyre, S stripe
// and wing, W window. It always points straight up the panel, even in the
// bends, so it never changes shape. Only the victory spins turn it, in 16
// fixed headings made by sliding rows and columns, which lose no part.
const char *const RACE_GT[11] = {".BBSBB.", "HBBSBBH", "BBBSBBB", "KBBSBBK", "KBWWWBK", "BWWWWWB", "BBBSBBB", "BBBSBBB", "KBWWWBK", "KBBSBBK", "SSSSSSS"};
void drawRacer(float cx, float cy, float a, float k, uint32_t body, uint32_t tyre, float q, bool spin = false, bool shadow = false) {
  cx = (floorf(cx * q) + 0.5f) / q, cy = (floorf(cy * q) + 0.5f) / q;  // whole pixels keep the details sharp
  const uint32_t pal[5] = {body, 0xFFFAC8, tyre, 0xFFFFFF, 0x285A96};
  const int n = q == 1 && k == 1 ? 1 : 4;  // on four panels each light is one square of the drawing
  float r = 7.6f * k, ts = 0, ss = 0;
  int quarter = 0;
  if (spin) {
    a = roundf(a / (PI / 8)) * (PI / 8);
    quarter = (int)roundf(a / (PI / 2));
    float rest = a - quarter * (PI / 2);
    ts = tanf(rest / 2), ss = sinf(rest), quarter &= 3;
  }
  for (int y = max(0, (int)floorf((cy - r) * q)); y <= min(H - 1, (int)ceilf((cy + r) * q)); y++)
    for (int x = max(0, (int)floorf((cx - r) * q)); x <= min(W - 1, (int)ceilf((cx + r) * q)); x++) {
      int tally[5] = {0}, hits = 0, best = 0;
      for (int j = 0; j < n * n; j++) {
        float X = ((x + (j % n + 0.5f) / n) / q - cx) / k, Y = ((y + (j / n + 0.5f) / n) / q - cy) / k;
        int col = (int)floorf(X + 0.5f), row = (int)floorf(Y + 0.5f);  // from the middle of the car
        if (spin) {
          col += (int)roundf(row * ts), row -= (int)roundf(col * ss), col += (int)roundf(row * ts);
          for (int i = 0; i < quarter; i++) { int was = col; col = row, row = -was; }
        }
        col += 3, row += 5;
        if (col < 0 || col > 6 || row < 0 || row > 10) continue;
        char g = RACE_GT[row][col];
        if (g == '.') continue;
        tally[g == 'B' ? 0 : g == 'H' ? 1 : g == 'K' ? 2 : g == 'S' ? 3 : 4]++, hits++;
      }
      for (int i = 1; i < 5; i++)
        if (tally[i] > tally[best]) best = i;
      float cov = n == 1 ? hits : clamp01(hits * 2.0f / (n * n) - 0.5f);
      if (cov > 0) blendPx(x, y, shadow ? 0x08080C : pal[best], shadow ? cov * 0.7f : cov);
    }
}

void fxRace() {
  if (storyStart(RACE_LEN)) {
    for (auto &p : racePuffs) p.age = 1, p.life = 0;
    for (auto &k : raceSkids) k.a = 0;
    raceZ[0] = raceDist(9) + 12, raceZ[1] = raceDist(15.6f) + 12, raceZ[2] = raceDist(21) + 14;
    raceGap = raceDist(RACE_JUMP + RACE_AIR / 2), raceFin = raceDist(RACE_FIN);
  }
  float q = W / 32.0f, t = storyT, dt = min(sdt(), 0.05f), d = raceDist(t);
  float v = (raceDist(t + 0.05f) - raceDist(t - 0.05f)) * 10;
  float cam = raceMid(d + 3) * 0.85f;
  float night = smooth01((d - raceZ[2] + 40) / 40);
  bool nitro = (t > 12.8f && t < 15) || (t > 25.4f && t < 28.4f);
  float air = t > RACE_JUMP && t < RACE_JUMP + RACE_AIR ? sinf(PI * (t - RACE_JUMP) / RACE_AIR) : 0;
  auto SX = [&](float wx) { return wx - cam + 16; };
  auto SY = [&](float s) { return RACE_Y - (s - d); };

  // ---- The ground, row by row ----
  for (int y = 0; y < H; y++) {
    float s = d + RACE_Y - (y + 0.5f) / q, mid = raceMid(s), edgePx = 0.5f / q;
    int zone = s < raceZ[0] ? 0 : s < raceZ[1] ? 1 : s < raceZ[2] ? 2 : 3;
    int blk = (int)floorf(s / 12);
    float bl = s - blk * 12, bmid = raceMid(blk * 12 + 6);
    bool stripe = pmod(s, 5) < 2.5f, dash = pmod(s, 8) < 4;
    float fin = s - raceFin, ramp = raceGap - 7 - s;
    for (int x = 0; x < W; x++) {
      float wx = (x + 0.5f) / q - 16 + cam, u = wx - mid, au = fabsf(u);
      uint32_t c;
      bool hole = zone == 2 && fabsf(s - raceGap + 1.2f * fsin(wx * 1.9f)) < 6.5f;
      if (au < RACE_HALF && !hole) {
        c = zone == 1 ? 0x6E6460 : zone == 3 ? 0x2C2C48 : 0x5A5C68;
        if (dash && au < max(0.45f, edgePx)) c = zone == 3 ? 0xFFE060 : 0xF0F0F0;
        if (zone == 2 && ramp > 0 && ramp < 7)                               // the ramp, marked with arrows
          c = pmod(s - au * 0.7f, 3.4f) < 1.7f ? 0xFFB010 : 0x40302C;
        if (fabsf(s - 7) < 1.6f || fabsf(fin) < 3)                           // start and finish
          c = ((int)floorf((u + 40) / 2) + (int)floorf((s - (fabsf(fin) < 3 ? raceFin - 4 : 5.4f)) / 2)) & 1 ? 0xFFFFFF : 0x101014;
      } else if (au < RACE_HALF + 1.3f && !hole) {                            // the edge of the road
        if (zone == 0) c = stripe ? 0xF02818 : 0xF4F4F4;
        else if (zone == 1) c = 0xF0C050;
        else if (zone == 2) c = stripe ? 0xE8ECF0 : 0x8890A0;
        else c = lerpColor(u < 0 ? 0xC01070 : 0x0880B0, u < 0 ? 0xFF50C0 : 0x40F0FF, sqf(0.5f + 0.5f * fsin(s * 0.35f - t * 9)));
      } else if (zone == 0) {                                                 // meadow, mown in bands
        c = pmod(s + wx * 0.4f, 12) < 6 ? 0x2E9A34 : 0x268A2C;
        if (fwHash((int)floorf(wx / 1.6f) * 31 + (int)floorf(s / 1.6f) * 57 + 9000) > 0.95f) c = 0xFFE860;
      } else if (zone == 1) {                                                 // dunes
        c = lerpColor(0xD08838, 0xF0B45C, 0.5f + 0.5f * fsin(s * 0.55f + 1.5f * fsin(wx * 0.3f)));
      } else if (zone == 2) {                                                 // the sea far below
        float w = fsin(wx * 0.5f + s * 0.33f + t * 1.6f) + fsin(s * 0.7f - wx * 0.22f - t * 1.1f);
        c = lerpColor(0x0A4C98, 0x1C84C8, clamp01(0.5f + 0.3f * w));
        if (w > 1.6f) c = 0xA0E4FF;
        if (au < RACE_HALF + 4 && u > 0) c = lerpColor(c, 0x062850, 0.5f);    // the bridge's shadow
      } else {                                                                // city blocks, outlined in neon
        static const uint32_t NEON[5] = {0xFF2890, 0x20D8FF, 0xA040FF, 0xFF8A20, 0x30F090};
        float bu = fabsf(wx - bmid) - RACE_HALF - 3.4f;
        int hb = blk * 2 + (u > 0);
        c = 0x141428;
        if (bu > 0 && bl > 1 && bl < 11) {
          bool line = bu < max(0.9f, 1 / q) || bl < 1 + max(0.9f, 1 / q) || bl > 11 - max(0.9f, 1 / q);
          c = line ? NEON[(int)(fwHash(hb + 7100) * 4.99f)] : 0x242044;
          if (!line && ((int)(bl / 1.5f) & 1) && ((int)(bu / 1.5f) & 1) && fwHash(hb * 37 + (int)(bl / 1.5f) * 5 + (int)(bu / 1.5f)) > 0.35f) c = 0xFFD070;
        }
      }
      // The crowd at the finish, jumping up and down.
      if (fin > -34 && fin < 22 && au > RACE_HALF + 1.6f && au < RACE_HALF + 6.6f) {
        int px = (int)floorf(wx / 1.5f), ps = (int)floorf(s / 1.5f), hp = px * 41 + ps * 17 + 5000;
        float hop = fsin(t * 9 + fwHash(hp) * 6.28f);
        c = lerpColor(0x201828, hsv(fwHash(hp + 3) * 65535, 200), 0.55f + 0.45f * hop);
      }
      // Dusk falls on the way to the city; the headlamps light the road.
      if (night > 0) {
        if (zone != 3) c = lerpColor(c, 0x141030, night * 0.55f);
        float ahead = s - d - 5.5f, off = fabsf(wx - raceMid(s) - raceLat(t));
        if (ahead > 0 && ahead < 17 && t < 29) {
          float b = clamp01(1.6f - off / (1.2f + ahead * 0.2f)) * (1 - ahead / 17) * night * 0.5f;
          if (b > 0) c = lerpColor(c, 0xFFF0B0, b);
        }
      }
      fb[y][x] = c;
    }
  }

  // ---- Tyre marks ----
  float lat = raceLat(t);
  float vlat = (raceLat(t + 0.04f) - raceLat(t - 0.04f)) / 0.08f;
  float ang = 0, carX = raceMid(d) + lat, carS = d;
  bool donut = t > 29.9f && t < 32.6f;
  if (t > 29.9f) {                               // three victory spins
    float g = smooth01((t - 29.9f) / 2.7f) * 6 * PI;
    ang += g, carX += 3 * (1 - cosf(g)) * 0.5f * (g < 6 * PI ? 1 : 0), carS += 2.5f * sinf(g);
  }
  bool skid = !air && (donut || fabsf(vlat) > 6 || (t > 3 && t < 4.1f) || (t > 28.7f && t < 30));
  if (dt > 0) raceSkids[raceSkidN++ % 70] = {carX - sinf(ang) * 3.5f, carS - cosf(ang) * 3.5f, skid ? ang + 100 : 0};
  for (auto &k : raceSkids) {
    if (k.a == 0) continue;
    float a = k.a - 100;
    for (int side = -1; side <= 1; side += 2)
      aaDisc(SX(k.x + cosf(a) * 3 * side) * q, SY(k.s - sinf(a) * 3 * side) * q, 0.65f * q, 0x101014, 0.6f);
  }

  // ---- Things beside the road, and out at sea ----
  for (int k = (int)floorf((d - 14) / 6.5f); k * 6.5f < d + 28; k++) {
    float s = k * 6.5f;
    int zone = s < raceZ[0] - 2 ? 0 : s < raceZ[1] - 3 ? 1 : s < raceZ[2] ? 2 : 3;
    if (zone > 1) continue;
    for (int side = -1; side <= 1; side += 2) {
      int h = k * 2 + (side > 0) + 8000;
      float X = SX(raceMid(s) + side * (RACE_HALF + 4.6f + 3.5f * fwHash(h))), Y = SY(s + 3 * fwHash(h + 300));
      if (zone == 0) {                           // round trees, lit from the left
        float r = 2.3f + 1.1f * fwHash(h + 90);
        aaDisc((X + 0.9f) * q, (Y + 1) * q, r * q, 0x0C4014, 0.7f);
        aaDisc(X * q, Y * q, r * q, 0x0E6A20);
        aaDisc((X - 0.5f) * q, (Y - 0.6f) * q, r * 0.68f * q, 0x2CA834);
        aaDisc((X - 0.9f) * q, (Y - 1) * q, r * 0.32f * q, 0x80DC50);
      } else if (h % 3 == 0) {                   // boulders
        aaDisc((X + 0.7f) * q, (Y + 0.7f) * q, 2 * q, 0x80481C, 0.7f);
        aaDisc(X * q, Y * q, 1.9f * q, 0xA85830);
        aaDisc((X - 0.5f) * q, (Y - 0.5f) * q, 1.1f * q, 0xD88850);
      } else {                                   // cacti
        aaLine(X, Y + 3, X, Y - 2.5f, 0.85f, 0.75f, 0x187838);
        aaLine(X - 2, Y, X - 2, Y - 1.4f, 0.55f, 0.5f, 0x187838), aaLine(X - 2, Y, X, Y + 0.4f, 0.55f, 0.5f, 0x187838);
        aaLine(X + 2, Y - 0.8f, X + 2, Y - 2, 0.55f, 0.5f, 0x187838), aaLine(X + 2, Y - 0.6f, X, Y, 0.55f, 0.5f, 0x187838);
      }
    }
  }
  for (int i = 0; i < 3; i++) {                  // sailing boats under the bridge
    float s = raceZ[1] + 24 + i * 46, side = i & 1 ? 1 : -1, X = SX(raceMid(s) + side * (RACE_HALF + 5)), Y = SY(s);
    if (Y < -8 || Y > 40) continue;
    aaLine(X, Y + 5, X, Y + 2, 1.3f, 0.6f, 0x90D0F0, 0.6f);
    aaLine(X, Y + 2, X, Y - 2.2f, 1.3f, 0.5f, 0xB05828);
    aaLine(X - 0.6f, Y + 0.8f, X + 1.8f, Y - 0.4f, 0.8f, 0.4f, 0xFFFFFF);
  }

  // ---- Nitro bottles, glowing on the road ----
  static const float NOS[2] = {12.8f, 25.4f};
  for (float nt : NOS) {
    float s = raceDist(nt) + 3, X = SX(raceMid(s) + raceLat(nt)), Y = SY(s);
    if (t > nt || Y < -5) continue;
    glow32(X, Y, 5 + fsin(t * 9), 0x1060A0);
    aaLine(X, Y - 1, X, Y + 1.4f, 1.3f, 1.3f, 0x20C0FF);
    aaLine(X, Y - 2.4f, X, Y - 2, 0.6f, 0.6f, 0xFFFFFF);
    aaDisc((X - 0.3f) * q, Y * q, 0.6f * q, 0xE0FFFF);
  }

  // ---- The rivals ----
  struct Rival { float pass, rel, lat; uint32_t c; };
  static const Rival RV[] = {{9.4f, 9, 4, 0x00C8FF}, {12.2f, 9, -4, 0xA040FF}, {14.2f, 20, -4, 0x20F040}, {21.8f, 9, 4, 0xFF7000}};
  uint32_t tyre = lerpColor(0x121218, 0x62627E, night);  // lighter at night, to show on the dark road
  auto rival = [&](float off, float rl, uint32_t c) {
    float s = d + off, Y = SY(s);
    if (Y < -7 || Y > 39) return;
    float X = SX(raceMid(s) + rl * 1.12f);
    drawRacer(X, Y, 0, 1, c, tyre, q);
  };
  for (auto &r : RV) rival(r.rel * (r.pass - t), r.lat, r.c);
  // The pink car beside us on the grid gets away first, then is caught.
  if (t < 8) rival(t < 3 ? 1 : t < 4.6f ? lerpf(1, 13, smooth01((t - 3) / 1.6f)) : 13 - 11 * (t - 4.6f), -4, 0xFF40C0);
  // The champion in gold: leads from the lights, and holds us up in the city.
  if (t < 6) rival(t < 3 ? 12 : 12 + 9 * sqf(t - 3), 4, 0xFFC800);
  else if (t > 22.4f && t < 29)
    rival(t < 24.2f ? lerpf(30, 13, smooth01((t - 22.4f) / 1.8f)) : t < 25.8f ? 13 : 13 - 15 * (t - 25.8f),
          lerpf(-4, 4, smooth01((t - 24.6f) / 0.7f)), 0xFFC800);

  // ---- Smoke and sparks ----
  auto often = [&](float rate) { return rnd(0, 1) < rate * dt; };
  if (skid && often(donut ? 26 : 18)) racePuff(carX - sinf(ang) * 3.5f + rnd(-2, 2), carS - cosf(ang) * 3.5f, rnd(-3, 3), rnd(-3, 3), 0.8f, 0xD8D8E0);
  if (t < 3 && often(9)) racePuff(carX + rnd(-1.5f, 1.5f), carS - 5, rnd(-1, 1), -4, 0.6f, 0xA0A0A8);
  static float airWas;
  if (airWas > 0 && air == 0 && t > RACE_JUMP + RACE_AIR && t < RACE_JUMP + RACE_AIR + 1)
    for (int i = 0; i < 14; i++) racePuff(carX + rnd(-2.5f, 2.5f), carS - 2, rnd(-14, 14), v + rnd(-16, 8), rnd(0.25f, 0.5f), i & 1 ? 0xFFD040 : 0xFF8020);
  airWas = air;
  for (auto &p : racePuffs) {
    if (p.age >= p.life) continue;
    p.age += dt, p.x += p.vx * dt, p.s += p.vs * dt;
    bool smoke = (p.c & 0xFF) > 0x80;
    float u = clamp01(p.age / p.life);
    aaDisc(SX(p.x) * q, SY(p.s) * q, (smoke ? 0.9f + 2.2f * u : 0.7f) * q, p.c, (smoke ? 0.55f : 1.0f) * (1 - u));
  }

  // ---- The player: the red car ----
  float X = SX(carX), Y = SY(carS), k = 1 + 0.4f * air;
  if (t < 3) X += 0.25f * fsin(t * 60);          // engine rumbling on the grid
  if (air > 0) drawRacer(X + 3.5f * air, Y + 4 * air, ang, 1, 0, 0, q, false, true);  // its shadow falls away in the jump
  if (nitro) {                                   // blue-white flames
    float f = 5 + 1.6f * fsin(t * 47) + fsin(t * 31), sx = sinf(ang), cy = cosf(ang);
    for (int side = -1; side <= 1; side += 2) {
      float fx = X - sx * 5.6f + cy * 1.2f * side, fy = Y + cy * 5.6f + sx * 1.2f * side;
      aaLine(fx, fy, fx - sx * f, fy + cy * f, 1.1f, 0.2f, 0xFF7010);
      aaLine(fx, fy, fx - sx * f * 0.6f, fy + cy * f * 0.6f, 0.8f, 0.2f, 0x50C0FF);
      aaLine(fx, fy, fx - sx * f * 0.25f, fy + cy * f * 0.25f, 0.6f, 0.3f, 0xFFFFFF);
    }
    glow32(X, Y + 7, 8, 0x803010);
  }
  drawRacer(X, Y, ang, k, 0xFF1C14, tyre, q, t > 29.9f);
  if (nitro)                                     // wind streaks
    for (int i = 0; i < 7; i++) {
      float ph = t * 1.9f + fwHash(i + 600), cyc = floorf(ph), sy = (ph - cyc) * 48 - 8, sx = fwHash(i * 13 + (int)cyc * 7 + 650) * 32;
      if (fabsf(sx - X) > 4) aaLine(sx, sy, sx, sy + 6, 0.3f, 0.3f, 0xE0F4FF, 0.6f);
    }

  // ---- Starting lights ----
  if (t < 4.2f) {
    float up = -9 * smooth01((t - 3.6f) / 0.6f);
    aaLine(7, 4 + up, 25, 4 + up, 3, 3, 0x101018);
    for (int i = 0; i < 3; i++) {
      bool on = t > 0.6f + i * 0.7f, go = t >= 3;
      float lx = 9 + i * 7;
      aaDisc(lx * q, (4 + up) * q, 2.1f * q, go ? 0x30FF40 : on ? 0xFF2010 : 0x401410);
      if (go || on) glow32(lx, 4 + up, 5, go ? 0x108018 : 0x801008, 0.8f);
    }
  }
  // ---- Confetti and the cup ----
  if (t > RACE_FIN)
    for (int i = 0; i < 34; i++) {
      float cyT = t - RACE_FIN - fwHash(i + 40) * 1.5f;
      if (cyT < 0) continue;
      float yy = pmod(cyT * (9 + 6 * fwHash(i + 60)), 36) - 2, xx = fwHash(i + 80) * 32 + 1.5f * fsin(t * 3 + i);
      aaDisc(xx * q, yy * q, 0.7f * q, hsv(fwHash(i + 120) * 65535), 0.5f + 0.5f * fabsf(fsin(t * 6 + i)));
    }
  if (t > 31.6f) {
    float cy = lerpf(-12, 9, smooth01((t - 31.6f) / 0.8f)), g = pmod(t * 9, 16) - 8;
    glow32(16, cy, 13, 0x604008);
    for (int side = -1; side <= 1; side += 2) {  // handles
      aaLine(16 + side * 4, cy - 4, 16 + side * 6.6f, cy - 4, 0.6f, 0.6f, 0xE09010);
      aaLine(16 + side * 6.6f, cy - 4, 16 + side * 6, cy - 0.8f, 0.6f, 0.6f, 0xE09010);
      aaLine(16 + side * 6, cy - 0.8f, 16 + side * 3, cy + 0.6f, 0.6f, 0.6f, 0xE09010);
    }
    for (int y = max(0, (int)((cy - 6) * q)); y <= min(H - 1, (int)((cy + 8) * q)); y++)
      for (int x = 0; x < W; x++) {
        float u = (x + 0.5f) / q - 16, w = (y + 0.5f) / q - cy, half = w < -5.5f ? 0 : w < 1 ? 4.6f - 0.09f * sqf(max(0.0f, w + 4)) : w < 3 ? 3.4f - 1.2f * (w - 1) : w < 4.6f ? 0.9f : w < 6.6f ? 3.6f : 0;
        if (w >= 1 && w < 3) half = max(half, 0.9f);
        float cov = clamp01((half - fabsf(u)) * q + 0.5f);
        if (half <= 0 || cov <= 0) continue;
        uint32_t c = u < -half * 0.35f ? 0xFFE880 : u > half * 0.45f ? 0xC87808 : 0xFFB818;
        if (w >= 4.6f) c = 0x8A4A20;
        else if (fabsf(u + w * 0.5f - g) < 0.9f) c = 0xFFFFFF;  // a gleam sliding across
        blendPx(x, y, c, cov);
      }
  }
  gammaAll();
  storyFade(RACE_LEN);
}

// ---- Moon Dragon: a jade and gold dragon chases a pearl across the night,
// tries its fire on it, then curls into an S and breathes the pearl alight:
// it grows into the full moon, and lanterns rise. Lengths in 32nds.
const float DRG_LEN = 36, DRG_BODY = 50;
const char *const DRG_SHUT[11] = {"..YY..YY.....", "...YY..YY....", ".RR.YGGYGG...", "RRRRGGGGGG...", ".RRGGGWKGGLL.", "RRRGGGWWGGGLL",
                                  ".RRGGGGGGGGGN", "RRRGGGGTRTRT.", ".RRGGGLLLLL..", "RR..GGGLLL...", "............."};
const char *const DRG_OPEN[11] = {"..YY..YY.....", "...YY..YY....", ".RR.YGGYGG...", "RRRRGGGGGGLL.", ".RRGGGWKGGGLL", "RRRGGGWWGGGGN",
                                  ".RRGGGGRTRTRT", "RRRGGGRRRR...", ".RRGGGRRTRT..", "RR.GGGGLLLLL.", ".....GGLLL..."};
// The head keeps one upright shape and only ever mirrors left or right.
void dragonHead(float cx, float cy, bool left, bool open, float q) {
  cx = (floorf(cx * q) + 0.5f) / q, cy = (floorf(cy * q) + 0.5f) / q;
  static const char KEY[] = "GLYRWKTN";
  static const uint32_t PAL[8] = {0x18D878, 0x90FFB0, 0xFFC820, 0xFF3C10, 0xFFFFFF, 0x080810, 0xFFFFFF, 0x0A6038};
  int n = q == 1 ? 1 : 4;
  for (int y = max(0, (int)((cy - 7) * q)); y <= min(H - 1, (int)((cy + 7) * q)); y++)
    for (int x = max(0, (int)((cx - 8) * q)); x <= min(W - 1, (int)((cx + 8) * q)); x++) {
      int tally[8] = {0}, hits = 0, best = 0;
      for (int j = 0; j < n * n; j++) {
        int col = (int)floorf((x + (j % n + 0.5f) / n) / q - cx + 0.5f), row = (int)floorf((y + (j / n + 0.5f) / n) / q - cy + 0.5f) + 5;
        col = (left ? -col : col) + 6;
        if (col < 0 || col > 12 || row < 0 || row > 10) continue;
        const char *k = strchr(KEY, (open ? DRG_OPEN : DRG_SHUT)[row][col]);
        if (k && *k) tally[k - KEY]++, hits++;
      }
      for (int i = 1; i < 8; i++)
        if (tally[i] > tally[best]) best = i;
      float cov = n == 1 ? hits : clamp01(hits * 2.0f / (n * n) - 0.5f);
      if (cov > 0) blendPx(x, y, PAL[best], cov);
    }
}

void fxDragon() {
  static float trackX[161], trackY[161], trackS[161];  // the S it curls into, by distance
  if (storyStart(DRG_LEN)) {
    float px = 0, py = 0;
    for (int i = 0; i <= 160; i++) {
      float a = PI * (0.5f + 1.95f * i / 160), x = 15 - 11 * fcos(a), y = 28 - 8.6f * (a / PI - 0.5f);
      trackS[i] = i ? trackS[i - 1] + sqrtf(sqf(x - px) + sqf(y - py)) : 0;
      trackX[i] = px = x, trackY[i] = py = y;
    }
  }
  float q = W / 32.0f, t = storyT, end = trackS[160];
  int pass = t < 8 ? 0 : t < 16 ? 1 : 2;
  bool left = pass == 1;
  // How far the head has flown along its path this time.
  float flown = pass == 0 ? t * 11.5f - 6 : pass == 1 ? (t - 8) * 11.5f - 6 : 0;
  if (pass == 2) {                               // flies in, then slows into the S
    float u = clamp01((t - 16) / 7);
    flown = lerpf(-24, end, 1 - sqf(1 - u) * (1 - u * 0.4f));
  }
  auto at = [&](float s, float &x, float &y) {
    if (pass < 2) {
      x = left ? 38 - s : s - 6;
      y = (left ? 17 : 15) + 5 * fsin(s * 0.17f + pass);
    } else if (s <= 0) x = 15 + s, y = 28;
    else {
      int lo = 0, hi = 160;
      while (hi - lo > 1) { int m = (lo + hi) / 2; (trackS[m] < s ? lo : hi) = m; }
      float f = clamp01((s - trackS[lo]) / (trackS[hi] - trackS[lo]));
      x = lerpf(trackX[lo], trackX[hi], f), y = lerpf(trackY[lo], trackY[hi], f);
    }
    y += 0.7f * fsin(s * 0.3f - t * 3.2f);       // always gently rippling
  };
  float hx, hy, bx, by;
  at(flown, hx, hy), at(flown - 2, bx, by);
  static bool faceLeft;
  if (pass < 2) faceLeft = left;
  else if (fabsf(hx - bx) > 0.7f) faceLeft = hx < bx;
  float dir = faceLeft ? -1 : 1, cx = hx + dir * 3, cy = hy - 0.5f;  // middle of the head
  bool fire = (t > 8.9f && t < 11.2f) || (t > 23.6f && t < 26.4f);
  float moon = smooth01((t - 25) / 3.5f), glow = fire ? 0.8f + 0.2f * fsin(t * 23) : 0;

  // ---- The sky, stars and far mountains ----
  for (int y = 0; y < H; y++) {
    float Y = (y + 0.5f) / q, k = Y / 32;
    uint32_t sky = lerpColor(lerpColor(0x0C0E30, 0x38205C, k), lerpColor(0x182458, 0x5C4888, k), moon);
    for (int x = 0; x < W; x++) {
      float X = (x + 0.5f) / q;
      float far = 25.5f - 2.6f * fsin(X * 0.33f + 1) - 1.4f * fsin(X * 0.71f), near = 29 - 1.8f * fsin(X * 0.27f + 4) - 0.8f * fsin(X * 0.9f);
      fb[y][x] = Y > near ? lerpColor(0x100A24, 0x1C1840, moon) : Y > far ? lerpColor(0x221844, 0x363068, moon) : sky;
    }
  }
  for (int i = 0; i < 26; i++) {
    float sy = fwHash(i + 940) * 21;
    blendPx(fwHash(i + 900) * W, sy * q, 0xE8E8FF, (0.45f + 0.4f * fsin(t * (1 + fwHash(i)) + i * 2)) * (1 - 0.5f * moon));
  }

  // ---- The pearl: always just ahead, until it becomes the moon ----
  float px, py;
  if (pass < 2) at(flown + 17, px, py), py += 1.5f * fsin(t * 2.1f);
  else {
    float in = smooth01((t - 19.5f) / 2);
    px = 28, py = lerpf(-6, 9.5f, in) + (1 - moon) * 0.8f * fsin(t * 2.4f);
  }
  float mx = lerpf(px, 24, moon), my = lerpf(py, 8.5f, moon), mr = lerpf(1.9f, 7, moon);
  float heat = t > 23.6f ? smooth01((t - 23.6f) / 1.2f) : 0;
  glow32(mx, my, lerpf(6, 15, moon), lerpColor(0x2050B0, 0x806030, heat), 0.9f);
  aaDisc(mx * q, my * q, mr * q, lerpColor(0x90D8FF, 0xFFF0B8, heat));
  if (moon < 0.3f) aaDisc((mx - 0.5f) * q, (my - 0.5f) * q, 0.8f * q, 0xFFFFFF);
  else {                                         // its craters appear
    static const float CR[4][3] = {{-2.6f, -2.2f, 1.5f}, {2.4f, -3, 1.1f}, {3.2f, 1.6f, 1.6f}, {-0.6f, 3.6f, 1.2f}};
    for (auto &c : CR) aaDisc((mx + c[0] * mr / 7) * q, (my + c[1] * mr / 7) * q, c[2] * mr / 7 * q, 0xE8C880, (moon - 0.3f) * 1.2f);
  }

  // ---- Drifting clouds behind it ----
  for (int i = 0; i < 3; i++) {
    float x = pmod(i * 17 + t * (0.9f + 0.3f * i), 48) - 8, y = 20.5f + 2.2f * i;
    puffCloud(x * q, y * q, (1.1f + 0.15f * i) * q, lerpColor(0x5A4888, 0x9890C8, moon), lerpColor(0x382C60, 0x5C5490, moon), 0.75f);
  }

  // ---- Lanterns rising at the end, each with a warm glow ----
  for (int i = 0; i < 7; i++) {
    float lt = t - 27 - i * 0.55f;
    if (lt < 0) continue;
    float x = 3 + pmod(i * 11.3f, 27) + 1.2f * fsin(t * 0.9f + i * 2), y = 34 - lt * (3.4f + 0.5f * (i % 3));
    glow32(x, y, 4, 0x602808);
    aaLine(x, y - 0.5f, x, y + 0.7f, 1.3f, 1.1f, 0xFF7818);
    aaDisc(x * q, (y + 0.6f) * q, 0.7f * q, 0xFFE890);
  }

  // ---- The body, tail first: jade scales, gold belly, red fins ----
  float shine = pmod(t * 22, 90);                // a gleam running down the scales
  for (int i = (int)(DRG_BODY / 0.8f); i >= 0; i--) {
    float s = i * 0.8f, x, y, ax, ay;
    at(flown - s, x, y), at(flown - s - 1, ax, ay);
    if (x < -5 || x > 37 || y > 37) continue;
    float dx = x - ax, dy = y - ay, L = sqrtf(dx * dx + dy * dy) + 1e-4f;
    dx /= L, dy /= L;
    float ux = dy * dx, uy = -1 + dy * dy;       // "up", square to the body; none where it climbs
    float k = s / DRG_BODY, r = 2.7f * (1 - k * k * 0.75f) * (s < 5 ? 0.86f + 0.028f * s : 1);
    if (i % 4 == 0 && i > 4) aaDisc((x + ux * (r + 0.6f)) * q, (y + uy * (r + 0.6f)) * q, 1.4f * (1 - k * 0.5f) * q, 0xFF3C10);  // fins
    bool band = (i / 2) & 1;
    uint32_t scale = band ? 0x18D878 : 0x0EA860;
    float g = clamp01(1 - fabsf(s - shine) / 4);
    scale = lerpColor(scale, 0xE8FFB0, g * 0.8f);
    aaDisc(x * q, y * q, r * q, scale);
    aaDisc((x - ux * r * 0.62f) * q, (y - uy * r * 0.62f) * q, r * 0.52f * q, 0xFFD030);  // belly
    if (i == 14 || i == 36) {                    // legs with golden claws, paddling
      float sw = 1.3f * fsin(t * 4 + i), fx = x - dx * 1.6f + sw, fy = y + r + 2.4f;
      aaLine(x, y + r * 0.5f, fx, fy, 1.0f, 0.7f, 0x0EA860);
      for (int c = -1; c <= 1; c++) aaLine(fx, fy, fx + c * 1.1f, fy + 1.1f, 0.4f, 0.3f, 0xFFC820);
    }
  }
  {                                              // the tail's red plume
    float x, y, ax, ay;
    at(flown - DRG_BODY, x, y), at(flown - DRG_BODY - 4, ax, ay);
    for (int c = -1; c <= 1; c++) aaLine(x, y, ax, ay + c * 1.8f, 0.9f, 0.3f, 0xFF3C10);
  }
  dragonHead(cx, cy, faceLeft, fire, q);
  if (q > 0.6f)                                  // long golden whiskers, streaming back
    for (int j = 0; j < 2; j++) {
      float wx = cx + dir * 5, wy = cy + (j ? 2.5f : 0.5f);
      for (int i = 0; i < 6; i++) {
        float nx2 = wx - dir * 1.3f, ny2 = cy + (j ? 2.5f + 0.75f * (i + 1) : 0.5f - 0.2f * i) + 0.7f * fsin(t * 6 - i * 0.9f + j);
        if (j) aaLine(wx, wy, nx2, ny2, 0.3f, 0.3f, 0xFFD848);
        wx = nx2, wy = ny2;
      }
    }

  // ---- Fire: hot white at the mouth, then gold, orange and red ----
  float since = t - (t < 20 ? 8.9f : 23.6f), left2 = (t < 20 ? 11.2f : 26.4f) - t;
  if (since > 0 && left2 > -0.6f) {
    float mxh = cx + dir * 6.5f, myh = cy + 1.5f;
    glow32(mxh + dir * 5, myh, 10, 0x702808, max(glow, clamp01(1 + left2 * 1.6f) * 0.5f));
    for (int i = 0; i < 30; i++) {
      float ph = t * 1.8f + i / 30.0f, u = ph - floorf(ph), born = u / 1.8f;
      if (born > since || left2 + born < 0) continue;
      float sp = (fwHash(i * 7 + (int)floorf(ph) * 13 + 400) - 0.5f) * 2, x = mxh + dir * u * 15, y = myh + sp * (0.4f + 4 * u) - 1.5f * u * u;
      uint32_t c = u < 0.2f ? lerpColor(0xFFFFE0, 0xFFE040, u * 5) : u < 0.55f ? lerpColor(0xFFE040, 0xFF7010, (u - 0.2f) / 0.35f) : lerpColor(0xFF7010, 0xB01808, (u - 0.55f) / 0.45f);
      aaDisc(x * q, y * q, (0.9f + 1.7f * u) * q, c, 0.9f * (1 - u * u));
    }
  }
  // Golden sparks as the pearl catches light.
  if (t > 25 && t < 28.5f)
    for (int i = 0; i < 26; i++) {
      float u = (t - 25 - 0.8f * fwHash(i + 70)) / 2.2f;
      if (u < 0 || u > 1) continue;
      float a = fwHash(i + 30) * 6.283f, d = (5 + 16 * fwHash(i + 50)) * (1 - sqf(1 - u));
      aaDisc((mx + fcos(a) * d) * q, (my + fsin(a) * d + 5 * u * u) * q, 0.65f * q, i % 3 ? 0xFFD040 : 0xFFFFE0, 1 - u);
    }
  gammaAll();
  storyFade(DRG_LEN);
}

// ---- UFO at full 32x32 detail: a saucer lifts a grazing cow aboard, brings
// it back in a space helmet, and the cow jumps over the moon. (One panel
// keeps the small version in stories.h.) Sprites only move by whole pixels.
const float UFO_LEN = 32;
const char *const COW_BODY[9] = {"..WWBBWWWWWW", "TWWBBBBWWWWW", "TWBBBBBWWBWW", "TWWBBBWWBBBW", "T.WWWWWWWBBW", "..WWWPPWWWWS", "..WS.PP..WS.", "..WS.....WS.", "..HH.....HH."};
const char *const COW_BODY2[9] = {"..WWBBWWWWWW", "TWWBBBBWWWWW", "TWBBBBBWWBWW", "TWWBBBWWBBBW", "T.WWWWWWWBBW", "..WWWPPWWWWS", ".WS..PP...WS", ".WS.......WS", ".HH.......HH"};  // legs paddling
const char *const COW_HEAD[7] = {".Y...Y.", "BWWWWWB", ".WKWKW.", ".WWWWW.", ".PPPPP.", ".PNPNP.", "..PPP.."};
const char *const COW_FAR[5] = {".....Y.", "T.WWWWK", ".WBBWWP", ".WWBW..", "W.W.W.W"};
const char *const COW_FACE[5] = {"Y...Y", "WWWWW", "WKWKW", "PPPPP", ".PPP."};
const char *const ALIEN[5] = {".GGG.", "GGGGG", "GKGKG", "GKGKG", ".GGG."};
const char *const SAUCER[12] = {
  ".........ccccccc.........",
  ".......cc.......cc.......",
  "......c...........c......",
  "......c...........c......",
  "......c...........c......",
  "......c...........c......",
  ".....LLLLLLLLLLLLLLL.....",
  "..LLLLLLLLLLLLLLLLLLLLL..",
  "MMMMMMMMMMMMMMMMMMMMMMMMM",
  "MMMMMMMMMMMMMMMMMMMMMMMMM",
  "..DDDDDDDDDDDDDDDDDDDDD..",
  "......DDDDeeeeeDDDD......"};
const char *const SAUCER_FAR[4] = {"...ccc...", ".LLLLLLL.", "MoMoMoMoM", "..DDDDD.."};

void ufoArt(const char *const *art, int rows, int x, int y, int clipY = -99) {
  static const char KEY[] = "WSBTPNKYHGcLMDe";
  static const uint32_t PAL[] = {0xFFFFFF, 0xB8B8D8, 0x9A4818, 0xE8D8C8, 0xFF90A8, 0xB03058, 0x180818, 0xFFD070, 0x684030, 0x50F040,
                                 0xA0F0FF, 0xE0E4FF, 0x98A0D8, 0x5058A0, 0xB0FFE0};
  for (int r = 0; r < rows; r++)
    for (int c = 0; art[r][c]; c++) {
      const char *k = strchr(KEY, art[r][c]);
      if (k && y + r >= clipY) blendPx(x + c, y + r, PAL[k - KEY], 1);
    }
}

void fxUfo32() {
  static uint8_t starX[24], starY[24];
  if (storyStart(UFO_LEN))
    for (int i = 0; i < 24; i++) starX[i] = fwHash(i + 1300) * 32, starY[i] = fwHash(i + 1340) * 17;
  float t = storyT;
  const int GROUND = 25;

  // ---- Night sky, stars, a big moon drifting to the middle, hills ----
  float mx = lerpf(4, 16, clamp01(t / 23)), my = 11;
  for (int y = 0; y < H; y++) {
    uint32_t sky = lerpColor(0x101048, 0x5838A0, clamp01(y / 22.0f));
    for (int x = 0; x < W; x++) {
      float hill = 21.5f - 2.2f * fsin(x * 0.24f + 0.6f) - 0.8f * fsin(x * 0.61f);
      uint32_t c = y >= hill ? lerpColor(0x1C4468, 0x183858, (y - hill) / 5) : sky;
      if (y >= GROUND) {
        c = lerpColor(0x38B048, 0x187030, (y - GROUND) / 7.0f);
        float h = fwHash(x * 7 + y * 53 + 1400);
        if (y == GROUND && (x * 5) % 7 < 3) c = 0x60D860;
        else if (h > 0.86f) c = 0x50C858;
        else if (h < 0.05f) c = 0xFFF090;          // little flowers
      }
      fb[y][x] = c;
    }
  }
  for (int i = 0; i < 24; i++) blendPx(starX[i], starY[i], 0xF0F0FF, 0.5f + 0.4f * fsin(t * (1 + fwHash(i)) + i * 2));
  glow32(mx, my, 10, 0x504830, 0.8f);
  aaDisc(mx, my, 5, 0xFFF0B0);
  aaDisc(mx - 1.8f, my - 1.4f, 1.2f, 0xE0C880), aaDisc(mx + 1.8f, my + 0.6f, 1.4f, 0xE0C880), aaDisc(mx - 1, my + 2.6f, 0.9f, 0xE0C880);
  for (int x = 0; x < 32; x++)                     // the hills hide a low moon
    for (int y = 20; y < GROUND; y++)
      if (y >= 21.5f - 2.2f * fsin(x * 0.24f + 0.6f) - 0.8f * fsin(x * 0.61f)) fb[y][x] = 0x1C4060;

  // ---- The barn, with a warm window, and a fence ----
  for (int y = 15; y < 27; y++)
    for (int x = 24; x < 32; x++) {
      int roof = 19 - min(x - 23, 32 - x);         // a peaked roof
      if (y < roof) continue;
      uint32_t c = y <= roof + 1 ? 0xE8E0F0 : x % 2 ? 0xD83020 : 0xB82418;
      if (y >= 22 && x >= 26 && x <= 29) c = x == 26 || x == 29 || y == 22 ? 0xF0E8F0 : 0x701410;
      if (y >= 18 && y <= 19 && x >= 27 && x <= 28) c = 0xFFD850;
      fb[y][x] = c;
    }
  for (int x = 0; x < 6; x++) {
    fb[23][x] = 0xC8A078;
    if (x % 3 == 1) for (int y = 22; y < 27; y++) fb[y][x] = 0xE0B888;
  }

  // ---- Where everything is ----
  bool aboard = t > 13 && t < 16;
  int ux = 2, uy = 1 + (fsin(t * 2) > 0 ? 1 : 0);
  if (t < 7) { float u = clamp01((t - 5) / 1.8f); ux = roundf(lerpf(38, 2, 1 - sqf(1 - u))); }
  if (aboard) ux += (int)(t * 14) % 2;             // rocking while the cow is aboard
  if (t > 21.6f) { float u = (t - 21.6f) / 1.1f; ux = roundf(2 - 3 * fsin(min(u * 2, 1.0f) * PI) + 44 * u * u), uy -= (int)(6 * u * u); }
  bool here = t > 5 && t < 22.8f;
  float beam = clamp01((t - 7.6f) / 0.5f) * clamp01((13 - t) / 0.4f) + clamp01((t - 16) / 0.4f) * clamp01((20.6f - t) / 0.5f);
  int cowX = 6, cowY = 18;                         // top left of its body
  if (t > 9) cowY = roundf(lerpf(18, 0, smooth01((t - 9) / 4)));
  if (t > 16) cowY = roundf(lerpf(0, 18, smooth01((t - 16) / 4)));
  bool space = t > 16, floating = (t > 9.3f && t < 13) || (t > 16 && t < 19.6f);
  // The leap: down, up and away; past the moon; and back with a bump.
  float up = t - 24.3f, down = t - 28.2f;
  if (up > -0.4f && up < 0) cowY = 19;
  if (up >= 0) cowY = 18 - (int)(up * 26 + up * up * 20), floating = true;
  if (down > 0) { float u = min(down / 0.7f, 1.0f); cowY = roundf(lerpf(-18, 18, u * u)), floating = u < 1; if (down > 0.7f && down < 0.85f) cowY = 19; }

  // ---- A light far away, darting about the sky ----
  if (t > 1 && t < 4.4f) {
    static const int8_t STOP[5][2] = {{34, 3}, {21, 5}, {12, 2}, {20, 12}, {36, 1}};
    float s = (t - 1) / 0.85f; int i = min((int)s, 3);
    float u = smooth01((s - i) * 1.7f);
    int x = roundf(lerpf(STOP[i][0], STOP[i + 1][0], u)), y = roundf(lerpf(STOP[i][1], STOP[i + 1][1], u));
    ufoArt(SAUCER_FAR, 4, x - 4, y);
    for (int k = 0; k < 4; k++) blendPx(x - 3 + k * 2, y + 2, hsv((k + (int)(t * 8)) * 16384), 1);
  }

  // ---- The beam: a cone of light with rings climbing (or sinking) in it ----
  int ucx = ux + 12;
  if (beam > 0) {
    for (int y = uy + 12; y < 29; y++) {
      float half = 3 + (y - uy - 12) * 0.5f, ring = pmod(y + (t < 14 ? t * 7 : -t * 7), 5);
      for (int x = ucx - 13; x <= ucx + 13; x++) {
        float e = clamp01(half - fabsf(x - ucx) + 0.5f);
        if (e <= 0) continue;
        bool edge = half - fabsf(x - ucx) < 1;
        blendPx(x, y, ring < 1 ? 0xC0FFD8 : 0x30FF98, e * beam * (ring < 1 ? 0.7f : edge ? 0.7f : 0.48f));
      }
    }
    for (int i = 0; i < 9; i++) {                  // sparkles carried along
      float u = pmod(t * (0.5f + 0.4f * fwHash(i + 1500)) + fwHash(i + 1520), 1);
      if (t > 14) u = 1 - u;
      float y = lerpf(28, uy + 12, u), half = 2 + (y - uy - 12) * 0.45f;
      blendPx(roundf(ucx + (fwHash(i + 1540) * 2 - 1) * half), roundf(y), 0xFFFFFF, beam * 0.9f);
    }
  }

  // ---- The cow ----
  if (!aboard && cowY > -16) {
    int clip = here && t > 7 && t < 21 ? uy + 11 : -99;   // hidden once inside the hatch
    if (up >= 0 || floating) {}
    else for (int x = 7; x < 21; x++) blendPx(x, 27, 0x0C3018, 0.5f);
    bool graze = t < 5 && pmod(t, 2.4f) < 1.5f;
    int hx = cowX + 10, hy = cowY - 4 + (graze ? 5 + ((int)(t * 4) & 1) : 0);
    ufoArt(floating && (int)(t * 5) % 2 ? COW_BODY2 : COW_BODY, 9, cowX, cowY, clip);
    ufoArt(COW_HEAD, 7, hx, hy, clip);
    if (pmod(t + 1, 3.1f) < 0.15f) for (int k = 2; k <= 4; k += 2) if (hy + 2 >= clip) blendPx(hx + k, hy + 2, 0xE0C8C0, 1);  // blink
    if (space) {                                   // the glass helmet and its antenna
      for (int y = hy - 2; y <= hy + 8; y++)
        for (int x = hx - 3; x <= hx + 9; x++) {
          float d = sqrtf(sqf(x - hx - 3) + sqf(y - hy - 3));
          if (y < clip || d > 5.5f) continue;
          if (d > 4.5f) blendPx(x, y, 0x70E8FF, 0.9f);
          else if (d > 3.6f && x < hx + 2 && y < hy + 2) blendPx(x, y, 0xFFFFFF, 0.8f);
        }
      if (hy - 3 >= clip) blendPx(hx + 3, hy - 3, 0xC0D0FF, 1);
      bool lit = (int)(t * 4) % 2;
      if (hy - 4 >= clip) { blendPx(hx + 3, hy - 4, lit ? 0x60FF40 : 0xFF4060, 1); if (lit) glow32(hx + 3, hy - 4, 3, 0x186010); }
    }
    if (up >= 0 && up < 1.2f || (down > 0 && down < 0.7f))  // a rainbow streak under the leap
      for (int k = 0; k < 6; k++)
        for (int y = cowY + 9; y < (down > 0 ? 0 : 27); y++) blendPx(cowX + 3 + k, y, hsv(k * 9500), 0.85f);
    if (down > 0 && down < 0.7f)
      for (int k = 0; k < 6; k++)
        for (int y = 0; y < cowY; y++) blendPx(cowX + 3 + k, y, hsv(k * 9500), 0.85f);
  }
  if (down > 0.7f && down < 1.6f)                  // dust from the landing
    for (int i = 0; i < 10; i++) {
      float u = (down - 0.7f) / 0.9f, s = i < 5 ? -1 : 1;
      aaDisc(13 + s * (5 + (4 + i % 5) * u * 1.6f), 27 - (i % 5) * u, 1.3f, 0xD0E8C0, 0.8f * (1 - u));
    }

  // ---- Over the moon, far away, trailing a rainbow ----
  if (t > 25.3f && t < 28.2f) {
    float p = (t - 25.3f) / 2.8f;
    auto arc = [&](float u, int &x, int &y) { x = roundf(lerpf(-6, 38, u)), y = roundf(3 + 13 * sqf(u * 2 - 1)); };
    int x, y;
    for (float u = max(0.0f, p - 0.6f); u < p - 0.03f; u += 0.006f) {
      arc(u, x, y);
      for (int k = 0; k < 5; k++) blendPx(x, y - 1 + k, hsv(k * 11000), clamp01((u - p + 0.6f) * 4) * clamp01((28.2f - t) / 0.5f));
    }
    arc(p, x, y);
    ufoArt(COW_FAR, 5, x - 3, y - 2);
  }

  // ---- The saucer: glass dome, pilot, polished hull and running lights ----
  if (here) {
    for (int y = 1; y < 6; y++)
      for (int x = y == 1 ? 9 : 7; x <= (y == 1 ? 15 : 17); x++) blendPx(ux + x, uy + y, 0x3070C8, 0.75f);
    ufoArt(ALIEN, 5, ux + (aboard ? 7 : 10), uy + 1);
    if (aboard) ufoArt(COW_FACE, 5, ux + 13, uy + 1 + ((int)(t * 6) & 1), 0);
    if (t > 20.4f && t < 22) blendPx(ux + 16, uy + 3 + ((int)(t * 6) & 1), 0x50F040, 1), blendPx(ux + 15, uy + 5, 0x50F040, 1);  // waving goodbye
    ufoArt(SAUCER, 12, ux, uy);
    blendPx(ux + 8, uy + 2, 0xFFFFFF, 0.8f), blendPx(ux + 7, uy + 3, 0xFFFFFF, 0.6f);
    for (int x = 4; x < 11; x++) blendPx(ux + x, uy + 7, 0xFFFFFF, 0.9f);  // a highlight on the hull
    int run = t * (aboard ? 16 : 5);
    for (int k = 0; k < 6; k++) {                  // two-pixel lights round the rim
      uint32_t c = hsv(((k + run) % 6) * 10922);
      for (int j = 0; j < 4; j++) blendPx(ux + 1 + k * 4 + (k > 2) + j % 2, uy + 8 + j / 2, c, 1);
    }
    if (beam <= 0) for (int x = 10; x < 15; x++) blendPx(ux + x, uy + 11, 0x5058A0, 1);
    else glow32(ucx, uy + 12, 6, 0x206040, beam);
    if (aboard)                                    // something is going on in there
      for (int i = 0; i < 6; i++) {
        float a = i * 1.047f + t * 3, d = 5 + 5 * pmod(t * 1.5f + i * 0.37f, 1);
        blendPx(roundf(ucx + 1.7f * d * fcos(a)), roundf(uy + 6 + d * fsin(a)), i & 1 ? 0xFFF060 : 0x80FFE0, 0.9f);
      }
  }
  gammaAll();
  storyFade(UFO_LEN);
}

// ---- Cat & Mouse at full 32x32 detail: the mouse steals the cheese, the
// pounce misses, a chase through the house ends in a ball of yarn, and the
// two make friends by the fire. (One panel keeps the small version in
// stories.h.) Sprites face right, mirror for left, and move by whole pixels.
const float CAT_LEN = 36;
const char *const KIT_HEAD[8] = {".O.....O.", ".OO...OO.", ".OPODOPO.", "OOOODOOOO", "OOOOOOOOO", "OOOOOOOOO", "OWWWPWWWO", ".WWWWWWW."};
const char *const KIT_RUN_A[9] = {"T.............", "OT............", ".OOODOODOODOO.", "..OODOODOODOOO", "..OOOOOOOOOOOO", "..OOWWWWWWOOOO", ".OOO.......OOO", "OOO.........OO", "WW..........WW"};
const char *const KIT_RUN_B[9] = {".T............", ".O............", ".OOODOODOODOO.", "..OODOODOODOOO", "..OOOOOOOOOOOO", "..OOOWWWWWOOOO", "...OOO..OOOO..", "....OOOOOO....", ".....WWWW....."};
const char *const KIT_CROUCH[9] = {"T.............", "OT............", ".O.OODOODO....", ".OOODOODOODOO.", ".OOODOODOODOOO", ".OOOOOOOOOOOOO", ".OOOWWWWWWOOOO", ".OOO.....OOOO.", "..WWW....WWWW."};
const char *const KIT_LOAF[7] = {"....OODOODO....", "..OOODOODOODO..", ".OOOODOODOODOO.", ".OOOOOOOOOOOOO.", "OOOOOOOOOOOOOOO", "ODODOOOOOOOOOOO", ".DODODOTWWOOWW."};
const char *const KIT_SIT[8] = {"..OOWWWOO....", "..OWWWWWO....", ".OOWWWWWOO...", ".ODWWWWWDO..T", "OOOWWWWWOOO.O", "ODOWWWWWODO.O", "OOOOWWWOOOOOO", "OWWWOOOWWWOO."};
const char *const MSE_A[7] = {".....GG....", "....GPPG...", "..GGGPPGG..", ".GGGGGGGKG.", "RGGGGGGGGGP", "R.GLLLLLGG.", "...R...R..."};
const char *const MSE_B[7] = {".....GG....", "....GPPG...", "..GGGPPGG..", ".GGGGGGGKG.", "RGGGGGGGGGP", "R.GLLLLLGG.", ".R.......R."};
const char *const MSE_NOD[7] = {"...........", ".....GG....", "..GGGPPG...", ".GGGGPPGG..", "RGGGGGGGKG.", "R.GLLLLGGGP", "...R...R..."};
const char *const MSE_NAP[6] = {".....GG....", "....GPPG...", "..GGGPPGG..", ".GGGGGGGGG.", "GGGGGGGKKGP", "RRGLLLLLGG."};
const char *const BIG_CHEESE[5] = {"....YY", "..YYYY", "YYYYHY", "YHYYYY", "YYYYYH"};
const char *const HEART5[5] = {".X.X.", "XWXXX", "XXXXX", ".XXX.", "..X.."};
const char *const ZED[3] = {"ZZ.", ".Z.", ".ZZ"};

// Draws art; wide is the whole figure's width, so its parts mirror together.
void kitArt(const char *const *art, int rows, int x, int y, bool left = false, int wide = 0, int at = 0) {
  static const char KEY[] = "ODWPTGLRKYHXZ";
  static const uint32_t PAL[] = {0xFF8C20, 0xC04808, 0xFFF4E0, 0xFF80A0, 0xFFF4E0, 0xB8C4F0, 0xF0F4FF, 0xF090B0, 0x100818, 0xFFD020, 0xD08800, 0xFF3060, 0xE0F0FF};
  if (!wide) wide = strlen(art[0]);
  for (int r = 0; r < rows; r++)
    for (int c = 0; art[r][c]; c++) {
      const char *k = strchr(KEY, art[r][c]);
      if (k) blendPx(x + (left ? wide - 1 - c - at : c + at), y + r, PAL[k - KEY], 1);
    }
}
enum KitEyes { KE_OPEN, KE_SHUT, KE_HUNT, KE_DIZZY, KE_SAD, KE_PEEK };
void kitHead(int x, int y, bool left, KitEyes e, int wide = 9, int at = 0) {
  kitArt(KIT_HEAD, 8, x, y, left, wide, at);
  auto dot = [&](int c, int r, uint32_t col) { blendPx(x + (left ? wide - 1 - c - at : c + at), y + r, col, 1); };
  const uint32_t G = 0x70F040, K = 0x180818;
  for (int s = 0; s < 2; s++) {
    int c = s ? 5 : 2;
    KitEyes m = e == KE_PEEK ? (s ? KE_OPEN : KE_SHUT) : e;
    if (m == KE_SHUT) dot(c, 5, K), dot(c + 1, 5, K);
    else if (m == KE_DIZZY) dot(c, 4, 0xFFFFFF), dot(c + 1, 5, 0xFFFFFF), dot(c + 1, 4, K), dot(c, 5, K);
    else {
      dot(c, 4, m == KE_OPEN ? G : m == KE_SAD ? 0xFF8C20 : K), dot(c + 1, 4, m == KE_SAD ? 0xFF8C20 : K);
      dot(c, 5, m == KE_SAD ? 0xFFFFFF : G), dot(c + 1, 5, K);
    }
  }
}

// The house wall and floor, seen from cam pixels along; falls: the picture's drop.
void catHouse(int cam, float t, int falls) {
  for (int x = 0; x < 32; x++) {
    int wx = x + cam;
    for (int y = 0; y < 32; y++) {
      uint32_t c;
      if (y < 24) {
        c = wx % 6 < 3 ? 0x2C5490 : 0x264A82;
        if (y % 6 == 2 && wx % 6 == 1) c = 0x4C78B4;
      } else if (y < 26) c = y == 24 ? 0xD8C8E0 : 0x9084A8;
      else c = y == 26 ? 0x40200C : (y - 27) % 2 && (wx + y * 7) % 14 == 0 ? 0x40200C : (y - 27) / 2 % 2 ? 0x74401C : 0x683818;
      fb[y][x] = c;
    }
  }
  auto box = [&](int x0, int y0, int x1, int y1, uint32_t c) {
    for (int y = max(0, y0); y <= min(31, y1); y++)
      for (int x = max(0, x0 - cam); x <= min(31, x1 - cam); x++) fb[y][x] = c;
  };
  for (int w : {18, 74}) {                         // windows with curtains; the moon outside
    if (w - cam > 34 || w + 13 - cam < 0) continue;
    box(w, 2, w + 12, 14, 0xF0E4D8), box(w + 1, 3, w + 11, 13, 0x101850);
    aaDisc(w + 8.5f - cam, 6.5f, 2.2f, 0xFFF4C0);
    box(w + 4, 5, w + 4, 5, 0xD0D8FF), box(w + 5, 11, w + 5, 11, 0xD0D8FF), box(w + 9, 11, w + 9, 11, 0xD0D8FF);
    box(w + 6, 3, w + 6, 13, 0xF0E4D8), box(w + 1, 9, w + 11, 9, 0xF0E4D8);
    for (int y = 2; y < 15; y++) { int d = y < 6 ? 2 : y < 9 ? 1 : 0; box(w - 1, y, w + d, y, 0xD83868), box(w + 12 - d, y, w + 13, y, 0xD83868); }
    box(w - 2, 1, w + 14, 1, 0xFFC840);
  }
  {                                                // the picture by the mouse hole
    int y = 4 + falls;
    box(8, y, 15, y + 7, 0xFFC040), box(9, y + 1, 14, y + 6, 0x70C8FF);
    box(9, y + 5, 14, y + 6, 0x40B050), box(12, y + 2, 13, y + 3, 0xFFF080), box(10, y + 4, 11, y + 4, 0x40B050);
  }
  for (int b : {40, 122}) {                        // bookcases
    if (b - cam > 32 || b + 13 - cam < 0) continue;
    box(b, 5, b + 12, 25, 0x8A4C20), box(b + 1, 6, b + 11, 24, 0x3A1C10);
    for (int s = 0; s < 3; s++) {
      for (int i = 0; i < 11; i++) {
        float h = fwHash(b + s * 31 + i / 2 * 7);
        if (h > 0.12f) box(b + 1 + i, 7 + s * 6 + (int)(h * 5) % 3, b + 1 + i, 11 + s * 6, hsv((uint32_t)(h * 196605), 200, i & 1 ? 200 : 255));
      }
      box(b, 12 + s * 6, b + 12, 12 + s * 6, 0xA86030);
    }
  }
  for (int p : {58, 110}) {                        // tall plants
    if (p - cam > 36 || p - cam < -5) continue;
    for (int i = -2; i <= 2; i++) {
      aaLine(p + 0.5f - cam, 20, p + 0.5f - cam + i * 2.2f, 9 + abs(i) * 2.2f, 0.7f, 0.9f, i & 1 ? 0x30A848 : 0x58D860);
    }
    box(p - 2, 20, p + 3, 21, 0xFF9060), box(p - 1, 22, p + 2, 26, 0xD86038);
  }
  if (cam > 60 && cam < 106) {                     // the grandfather clock
    box(94, 3, 101, 25, 0x9A5420), box(93, 2, 102, 3, 0xC87838), box(95, 12, 100, 23, 0x3A1C10);
    aaDisc(98 - cam, 7.5f, 3, 0xFFF4E0);
    box(97, 6, 97, 7, 0x201020), box(98, 7, 99, 7, 0x201020);
    int sw = roundf(1.6f * fsin(t * 5));
    box(97, 13, 97, 17, 0xFFC840), box(97 + sw, 18, 98 + sw, 20, 0xFFD860);
  }
  if (cam > 105) {                                 // the fireplace
    const int F = 154;
    box(F, 6, F + 16, 25, 0xB84838);
    for (int y = 8; y < 25; y++)
      for (int x = F; x <= F + 16; x++)
        if (y % 3 == 1 || (x + y / 3 * 2) % 5 == 0) box(x, y, x, y, 0x8A3028);
    box(F - 1, 5, F + 17, 7, 0xF0E0D0);
    box(F + 3, 11, F + 13, 24, 0x200808);
    box(F + 2, 2, F + 3, 4, 0xFFF4E0), box(F + 13, 1, F + 14, 4, 0x60D0E0), box(F + 7, 2, F + 9, 4, 0xFFC840);
    float cx = F + 8.5f - cam;
    glow32(cx, 19, 15, 0x803008, 0.8f + 0.12f * fsin(t * 9) + 0.08f * fsin(t * 14));
    for (int i = 0; i < 12; i++) {
      float u = pmod(t * 1.1f + i * 0.381f, 1), x = cx + (i % 5 - 2) * 1.5f * (1 - u * 0.7f) + 0.5f * fsin(t * 6 + i);
      aaDisc(x, 23 - u * 10, 1.6f * (1 - u) + 0.3f, u < 0.25f ? 0xFFF080 : u < 0.65f ? 0xFFA020 : 0xF04010, 0.9f * (1 - u * 0.6f));
    }
    box(F + 4, 23, F + 12, 24, 0x7A3C18);
  }
  if (cam < 7) {                                   // the mouse hole
    static const uint8_t TOP[7] = {17, 17, 17, 18, 19, 21, 27};
    for (int x = cam; x < 7; x++)
      for (int y = TOP[x]; y < 27; y++) fb[y][x - cam] = y == TOP[x] || x == 5 ? 0xD8A060 : 0x080410;
  }
}

void fxCat32() {
  storyStart(CAT_LEN);
  float t = storyT;
  // The house slides past during the chase.
  float a = constrain(t - 13.9f, 0.0f, 0.6f), d = constrain(t - 19.5f, 0.0f, 1.0f);
  int cam = 20 * a * a + 24 * constrain(t - 14.5f, 0.0f, 5.0f) + 24 * d - 12 * d * d;
  int falls = t < 8.9f ? 0 : min(14, (int)(sqf((t - 8.9f) * 6.5f)));
  catHouse(cam, t, falls);
  const int CATY = 21, MY = 22;                    // tops of the cat's body and of the mouse
  auto shadow = [&](int x0, int x1, int y) { for (int x = x0; x <= x1; x++) blendPx(x, y, 0x180808, 0.5f); };
  auto zeds = [&](int x, int y) {
    for (int i = 0; i < 2; i++) {
      float u = pmod(t * 0.45f + i * 0.5f, 1);
      if (u < 0.85f) kitArt(ZED, 3, x + (int)(u * 4), y - (int)(u * 10));
    }
  };

  // ---- Where the mouse is ----
  int mx = -20, my = MY, eaten = 0;
  bool mLeft = false, run = false, nod = false, carry = false, step = (int)(t * 12) & 1;
  if (t < 1.6f) {}
  else if (t < 3.6f) {                             // tiptoes out: go, stop, go
    float u = (t - 1.6f) / 2;
    mx = roundf(lerpf(-12, -3, u < 0.4f ? u * 1.25f : u < 0.6f ? 0.5f : 0.5f + (u - 0.6f) * 1.25f)), run = u < 0.4f || u > 0.6f, step = (int)(t * 6) & 1;
  } else if (t < 7.2f) mx = -3, nod = (int)(t * 5) & 1, eaten = 0;
  else if (t < 7.6f) mx = -3, my -= t < 7.4f ? 2 : 0;    // jumps at the sight of the cat
  else if (t < 8.1f) mx = roundf(lerpf(-3, -18, (t - 7.6f) / 0.5f)), mLeft = run = carry = true;
  else if (t < 10.4f) {}
  else if (t < 12.9f) mx = roundf(lerpf(-12, -3, clamp01((t - 10.4f) * 3))), my -= t > 11 && t < 12.6f ? (int)(t * 7) & 1 : 0;
  else if (t < 13.8f) mx = roundf(lerpf(-3, 20, (t - 12.9f) / 0.9f)), run = carry = true;
  else if (t < 20) {
    mx = 20 + (int)roundf(fsin(t * 2.3f)), run = carry = true;
    float j = (t - 18.75f) / 0.75f;                // hops over the yarn
    if (j > 0 && j < 1) my -= roundf(9 * 4 * j * (1 - j)), step = false;
  } else if (t < 21) mx = 20 + (t - 20) * 24, run = carry = true;
  else if (t < 23.2f) {}
  else if (t < 24.4f) mx = roundf(lerpf(34, 20, (t - 23.2f) / 1.2f)), mLeft = run = carry = true;
  else if (t < 29.6f) mx = 20, mLeft = true, carry = t < 25.2f, nod = t > 26.8f && t < 29 && ((int)(t * 5) & 1);
  else if (t < 30.6f) {                            // a hop up onto the cat's back
    float u = (t - 29.6f);
    mx = roundf(lerpf(20, 1, u)), my = roundf(lerpf(22, 18, u) - 40 * u * (1 - u)), mLeft = true, run = true, step = true;
  } else mx = 1, my = 18;

  // ---- The cushion, the cheese on the floor, and the yarn ----
  if (cam < 32) {
    for (int x = 14; x < 32; x++)
      for (int y = 28; y < 31; y++)
        if (!(x == 14 && y != 29)) blendPx(x - cam, y, y == 28 ? 0x9060F0 : y == 29 ? 0x7044D0 : 0x4C2C98, 1);
  }
  if (t < 7.6f) kitArt(BIG_CHEESE, 5, 8, 24);
  int yarn = 143 - cam;
  if (t < 19.5f && yarn < 38) {
    aaDisc(yarn, 27, 3, 0xFF50B0);
    aaLine(yarn - 2, 26, yarn + 1, 29, 0.3f, 0.3f, 0xFFA8E0), aaLine(yarn - 1, 24.8f, yarn + 2, 27.6f, 0.3f, 0.3f, 0xFFA8E0);
    for (int x = 3; x < 9; x++) blendPx(yarn + x, 29, 0xFF50B0, 1);
  }
  // Mouse eyes blinking in the dark hole.
  if (t > 0.3f && t < 1.6f && !(t > 0.9f && t < 1.05f)) blendPx(1, 22, 0xFFFFFF, 1), blendPx(3, 22, 0xFFFFFF, 1);

  auto drawMouse = [&]() {
    if (mx < -12 || mx > 31) return;
    if (t < 29.6f) shadow(max(0, mx + 1), mx + 9, 29);
    if (t > 30.6f) kitArt(MSE_NAP, 6, mx, my);
    else kitArt(nod ? MSE_NOD : run && step ? MSE_B : MSE_A, 7, mx, my, mLeft);
    if (carry) kitArt(BIG_CHEESE, 5, mx + (mLeft ? 1 : 4), my - 5, mLeft);
    if (t > 11 && t < 12.7f && ((int)(t * 3) & 1)) blendPx(mx + 10, my + 5, 0xFF2050, 1), blendPx(mx + 10, my + 6, 0xFF2050, 1);  // tongue out
  };
  bool behind = t > 12.9f && t < 14;               // slips past behind the cat
  if (behind) drawMouse();

  // ---- The cat ----
  if (t < 5) {                                     // asleep, one eye opening
    int br = fsin(t * 2.2f) > 0 ? 1 : 0;
    kitArt(KIT_LOAF, 7, 14, CATY + 1, true, 18, 0);
    kitHead(14, CATY - 1 + br, true, t > 4.2f ? KE_PEEK : KE_SHUT, 18, 9);
    if (t < 4) zeds(20, 16);
  } else if (t < 7.7f) {                           // crouches and wiggles
    int wig = t > 5.8f ? (int)(t * 8) & 1 : 0;
    kitArt(KIT_CROUCH, 9, 13 + wig, CATY, true, 19, 0);
    kitHead(13, CATY - 3 + (t > 5.8f ? 2 : 0), true, KE_HUNT, 19, 10);
  } else if (t < 8.3f) {                           // the pounce
    float u = (t - 7.7f) / 0.6f;
    int x = roundf(lerpf(13, 0, u)), y = CATY - (int)roundf(28 * u * (1 - u));
    shadow(max(0, x + 3), x + 15, 30);
    kitArt(KIT_RUN_A, 9, x, y, true, 19, 0), kitHead(x, y - 3, true, KE_HUNT, 19, 10);
  } else if (t < 13.7f) {                          // sees stars, then gets cross
    float u = clamp01((t - 8.3f) / 0.5f);
    int x = roundf(lerpf(3, 14, u)), y = CATY + 1 - (int)roundf(16 * u * (1 - u));
    bool dizzy = t < 11.6f;
    shadow(x, x + 11, 30);
    kitArt(KIT_SIT, 8, x, y);
    kitHead(x + 1 + (dizzy && u >= 1 ? (int)roundf(fsin(t * 5)) : 0), y - 7, true, dizzy ? KE_DIZZY : KE_HUNT);
    if (dizzy)
      for (int i = 0; i < 4; i++) {
        float g = t * 4.5f + i * 1.571f;
        int sx = roundf(x + 5 + 7 * fcos(g)), sy = roundf(y - 8 + 1.8f * fsin(g));
        blendPx(sx, sy, 0xFFF060, 1);
        if (i & 1) blendPx(sx - 1, sy, 0xFFC020, 0.8f), blendPx(sx + 1, sy, 0xFFC020, 0.8f), blendPx(sx, sy - 1, 0xFFC020, 0.8f), blendPx(sx, sy + 1, 0xFFC020, 0.8f);
      }
    else if (t < 12.9f) blendPx(x + 11, y - 7, 0xFF3020, 1), blendPx(x + 12, y - 8, 0xFF3020, 1), blendPx(x + 11, y - 9, 0xFF3020, 1);  // cross
  } else if (t < 19.5f) {                          // the chase
    int x = roundf(lerpf(12, 0, smooth01((t - 13.7f) / 0.8f)) - 1 + 1.5f * fsin(t * 1.7f));
    bool st = (int)(t * 7) & 1;
    int y = CATY - (st ? 1 : 0);
    shadow(max(0, x + 1), x + 14, 30);
    kitArt(st ? KIT_RUN_A : KIT_RUN_B, 9, x, y, false, 19, 0), kitHead(x, y - 3, false, KE_HUNT, 19, 10);
    for (int i = 0; i < 4; i++) {                  // dust from its paws
      float u = pmod(t * 2.2f + i * 0.25f, 1);
      aaDisc(x + 2 - 7 * u, 29.5f - 2.5f * u, 0.8f + 0.8f * u, 0xE0D0C0, 0.6f * (1 - u));
    }
  } else if (t > 20.7f && t < 29) {                // sits in a tangle; then shares the cheese
    bool sad = t < 25.6f, munch = t > 26.8f && t < 28.8f;
    shadow(1, 12, 30);
    kitArt(KIT_SIT, 8, 1, CATY + 1);
    kitHead(2, CATY - 6 + (sad ? 1 : 0) + (munch ? (int)(t * 5) & 1 : 0), false, sad ? KE_SAD : t < 26.6f ? KE_OPEN : KE_SHUT);
    float w = clamp01((26.4f - t) * 2);            // the yarn round it, and an end trailing off
    if (w > 0) {
      for (int y = 0; y < 8; y++)
        for (int x = 0; x < 11; x++)
          if (KIT_SIT[y][x] != '.' && (x + y * 2) % 6 < 2 && y != 7) blendPx(1 + x, CATY + 1 + y, x & 1 ? 0xFF50B0 : 0xFF80D0, w);
      for (int k = 0; k < 6; k++) blendPx(3 + k, CATY - 5 - (k == 0 || k == 5 ? 0 : 1), 0xFF50B0, w);
      for (int k = 0; k < 6; k++) blendPx(13 + k, 29 - (k / 2 & 1), 0xFF50B0, w);
    }
    if (t > 21.5f && t < 25) {                     // a tear
      float u = pmod(t * 0.8f, 1);
      blendPx(10, CATY + 1 + (int)(u * 5), 0x80D8FF, 1 - u * u);
    }
  } else if (t >= 29) {                            // curls up, purring
    int br = fsin(t * 2) > 0 ? 1 : 0;
    shadow(1, 19, 30);
    kitArt(KIT_LOAF, 7, 1, CATY + 2);
    kitHead(10, CATY - 0 + br, false, KE_SHUT);
    if (t > 31.4f) zeds(19, 17);
  }
  // The tumble: a rolling cloud of fur, paws and yarn.
  if (t >= 19.4f && t < 21) {
    float u = (t - 19.4f) / 1.6f, k = u < 0.7f ? 1 : (1 - u) / 0.3f, cx = lerpf(13, 7, smooth01(u)), cy = 22;
    for (int i = 0; i < 9; i++) {
      float g = i * 0.698f + t * 7;
      aaDisc(cx + 6 * fcos(g), cy + 4.5f * fsin(g), 3.4f, i & 1 ? 0xF4ECF0 : 0xD0C8D8, k);
    }
    aaDisc(cx, cy, 5, 0xF4ECF0, k);
    for (int i = 0; i < 14; i++) {                 // a swirl inside it
      float g = i * 0.42f + t * 10, r = 0.5f + i * 0.42f;
      aaDisc(cx + r * fcos(g), cy + r * 0.85f * fsin(g), 0.7f, 0x9088B0, k * 0.9f);
    }
    for (int i = 0; i < 5; i++) {
      float g = i * 1.257f + t * 9;
      int x = roundf(cx + 9 * fcos(g)), y = roundf(cy + 7 * fsin(g));
      uint32_t c = i % 3 == 0 ? 0xFF8C20 : i % 3 == 1 ? 0xFF50B0 : 0xFFE040;
      blendPx(x, y, c, k), blendPx(x + 1, y, c, k), blendPx(x, y + 1, c, k), blendPx(x + 1, y + 1, c, k);
    }
  }

  if (!behind) drawMouse();
  // The cheese is broken in two, half each, and nibbled away.
  if (t > 25.2f && t < 28.9f) {
    int bites = constrain((int)((t - 26.8f) * 2), 0, 3), slide = 4 * smooth01((t - 25.6f) / 0.6f);
    for (int r = 0; r < 5; r++)
      for (int c = 0; c < 6; c++) {
        char k = BIG_CHEESE[r][c];
        bool half = c >= 3;
        if (k == '.' || (half ? c >= 6 - bites : c < bites)) continue;
        blendPx((half ? 15 : 14 - slide + 1) + c, 25 + r, k == 'Y' ? 0xFFD020 : 0xD08800, 1);
      }
  }
  if (t > 7 && t < 7.6f)                           // "!"
    for (int y = 11; y < 18; y++) if (y != 16) blendPx(4, y, 0xFF3020, 1), blendPx(5, y, 0xFF3020, 1);
  for (float h0 : {26.4f, 27.6f, 31.2f, 32.4f, 33.4f}) {  // hearts
    float u = (t - h0) / 1.8f;
    if (u > 0 && u < 1) kitArt(HEART5, 5, 12 + (int)roundf(1.4f * fsin(u * 7)), 15 - (int)(u * 14));
  }
  // The bump against the wall.
  if (t > 8.25f && t < 8.65f) {
    float u = (t - 8.25f) / 0.4f;
    for (int i = 0; i < 8; i++) {
      float g = i * 0.785f, r = 3 + 8 * u;
      aaLine(3 + r * 0.6f * fcos(g), 18 + r * 0.6f * fsin(g), 3 + r * fcos(g), 18 + r * fsin(g), 0.5f, 0.4f, i & 1 ? 0xFFF060 : 0xFFFFFF, 1 - u);
    }
    fbShift(0, (int)(t * 25) & 1);
  }
  gammaAll();
  storyFade(CAT_LEN);
}

// ---- Tube Slide: down a long twisting playground slide, seen through the
// rider's own eyes. Striped, spiral, see-through, neon and rainbow stretches,
// then out into the sunshine and a splash into the ball pit.
// Lengths are in tube radii; the tube's walls are found along each pixel's ray.
#pragma GCC push_options
#pragma GCC optimize("O3", "fast-math")
inline float sldMod(float a, float m) { float k = a / m; return a - m * (int)k; }  // for a >= 0
inline uint32_t sldMix(uint32_t a, uint32_t b, float f) {
  int k = f <= 0 ? 0 : f >= 1 ? 256 : (int)(f * 256);
  uint32_t rb = a & 0xFF00FF, g = a & 0xFF00;
  return ((rb + ((((b & 0xFF00FF) - rb) * k) >> 8)) & 0xFF00FF) | ((g + ((((b & 0xFF00) - g) * k) >> 8)) & 0xFF00);
}
inline float sldAngle(float x, float y) {          // atan2(x, y), near enough
  float ax = fabsf(x), ay = fabsf(y), hi = ax > ay ? ax : ay, lo = ax > ay ? ay : ax, k = lo / (hi + 1e-6f);
  float g = k * (1.0584f - 0.273f * k);
  if (ax > ay) g = 1.5708f - g;
  if (y < 0) g = 3.14159f - g;
  return x < 0 ? -g : g;
}
const float SLD_LEN = 36, SLD_GO = 2.4f, SLD_RIDE = 26, SLD_F = 0.72f;
// Where the tube bends: from, to, right(+)/left(-), up(+)/down(-).
const float SLD_TURN[][4] = {{5, 15, -0.26f, -0.02f}, {17, 27, 0.30f, 0}, {30, 37, -0.08f, -0.26f}, {39, 47, 0.22f, -0.03f}, {48, 58, 0.25f, -0.05f}, {61, 69, -0.33f, 0},
                             {71, 78, 0.34f, 0.04f}, {80, 87, -0.34f, 0}, {90, 97, 0.05f, -0.30f}, {98, 104, 0, 0.24f}, {123, 132, 0.33f, -0.04f}, {134, 143, -0.32f, 0}};
void slideBend(float s, float &kx, float &ky) {
  kx = ky = 0;
  for (auto &b : SLD_TURN) {
    if (s < b[0] || s > b[1] + 2) continue;
    float e = smooth01((s - b[0]) * 0.5f) * smooth01((b[1] + 2 - s) * 0.5f);
    kx += b[2] * e, ky += b[3] * e;
  }
  if (s > 105 && s < 122) {                        // the corkscrew
    float e = smooth01((s - 105) * 0.5f) * smooth01((122 - s) * 0.5f), g = (s - 105) * 0.55f;
    kx += 0.32f * e * fcos(g), ky += 0.28f * e * fsin(g);
  }
}
// How far down the slide we are, t seconds after pushing off.
float slideAt(float t) {
  float s = t < 2 ? 1.5f * t * t : 6 + 6 * (t - 2);
  return s + 1.8f * (1 - fcos(max(0.0f, t - 1) * 0.72f));
}
// The park outside, in the direction dx, dy (0 is the horizon).
uint32_t slidePark(float dx, float dy) {
  float tree = 0.10f + 0.05f * fsin(dx * 7) + 0.03f * fsin(dx * 17 + 1);
  if (dy < tree) {
    if (dy < -0.04f) return sldMix(0x70E050, 0x30A838, clamp01(-dy * 2));
    return fsin(dx * 23) + fsin(dy * 60 + dx * 9) > 0.3f ? 0x30B048 : 0x188038;
  }
  if (dy < 0.02f) dy = 0.02f;
  float cloud = fsin(dx * 3.1f + 1) + fsin(dx * 6.7f + dy * 5) * 0.6f + fsin(dy * 8 - dx * 1.3f + 4);
  uint32_t c = sldMix(0x90DCFF, 0x2878F0, clamp01(dy * 1.1f));
  float sun = sqrtf(sqf(dx - 0.55f) + sqf(dy - 0.72f));
  if (sun < 0.42f) c = sldMix(0xFFF8A0, c, clamp01((sun - 0.16f) * 4.5f));
  return sldMix(c, 0xFFFFFF, clamp01((cloud - 1.0f) * 2.2f) * clamp01(dy * 4));
}
// The tube's wall at sw along it and angle a round it (0 the top). py: height
// in the tube; z: how far ahead; dx, dy: the way we are looking.
uint32_t slideWall(float sw, float a, float py, float z, float dx, float dy, float t, float end) {
  float sharp = clamp01(1.25f - z / 9), lit = 0.8f + 0.2f * py, side = fabsf(a);
  uint32_t c, deep;
  bool glows = false;
  float p = sldMod(sw, 2.5f), seam = clamp01((0.16f + z * 0.02f - min(p, 2.5f - p)) * 9) * sharp;
  bool odd = (int)(sw / 2.5f) & 1;
  if (sw < 30) {                                   // red and orange, with portholes
    c = sldMix(0xFF7018, odd ? 0xFF2818 : 0xFFA820, sharp), deep = 0x601008;
    c = sldMix(c, 0xFFF0C0, seam);
  } else if (sw < 60) {                            // teal hoops, with a yellow ribbon winding round
    float g = sldMod(a * 0.159155f + sw * 0.09f + 1, 1), k = clamp01((0.13f - fabsf(g - 0.5f)) * 14 + 0.5f);
    c = sldMix(0x14B0A8, odd ? 0x088890 : 0x28E0C8, sharp), deep = 0x02282C;
    c = sldMix(c, odd ? 0xFFB810 : 0xFFE030, k * (0.4f + 0.6f * sharp));
    c = sldMix(c, 0xF0FFF0, seam);
  } else if (sw < 90) {                            // see-through, with white ribs
    c = sldMix(slidePark(dx * 0.9f + sw * 0.012f, dy), 0x40E0FF, 0.22f), deep = 0x3078C0;
    if (side > 0.5f && side < 0.75f) c = sldMix(c, 0xFFFFFF, 0.55f * sharp);  // glints
    c = sldMix(c, 0xFFFFFF, seam), lit = 0.85f + 0.15f * py;
    if (side > 2.7f) c = sldMix(c, 0x2098E0, 0.6f);
  } else if (sw < 120) {                           // dark, with neon hoops and stars
    float r = sldMod(sw, 2.0f), h = fabsf(r - 1);
    uint32_t neon = hsv((uint32_t)((int)(sw / 2) * 9000 + (int)(t * 9000)));
    c = sldMix(0x140838, neon, max(clamp01((0.24f + z * 0.02f - h) * 9), 0.35f * clamp01(1 - h * 1.4f)));
    deep = 0x100828, lit = 1, glows = true;
    int cu = sw * 2.5f, cv = a * 3.2f + 20;
    if (h > 0.4f && fwHash(cu * 31 + cv * 7 + 2000) > 0.9f) c = sldMix(c, 0xFFFFFF, sharp * clamp01((z - 1.4f) * 0.7f));
  } else {                                         // a rainbow
    c = hsv((uint32_t)((int)(sw / 1.25f) * 5461), 235), deep = 0x601070;
    if (sldMod(sw, 1.25f) < 0.14f) c = sldMix(c, 0xFFFFFF, 0.7f * sharp);
  }
  if (sw < 60 || sw >= 120) {                      // round windows on both sides
    float ds = sldMod(sw, 5) - 2.5f, da = side - 1.15f, r = sqrtf(ds * ds + da * da);
    if (r < 0.72f) c = r < 0.5f ? slidePark(dx + sw * 0.05f, 0.25f + py * 0.5f) : 0xFFFFFF, lit = max(lit, 0.9f);
  }
  if (!glows && side < 0.16f && sw >= 30) c = sldMix(c, 0xFFFFFF, 0.45f * sharp);  // light along the top
  float k = lit / (1 + (sw >= 30 && sw < 60 ? 0.035f : 0.012f) * z * z);
  c = sldMix(deep, c, clamp01(k));
  float out = end - sw;                            // daylight pours in at the end
  if (out < 10) c = sldMix(c, 0xFFF8D8, 0.75f * sqf(1 - max(0.0f, out) / 10));
  return c;
}

void fxSlide() {
  static float roll, sway;
  if (storyStart(SLD_LEN)) roll = sway = 0;
  float t = storyT, dt = sdt(), q = W / 32.0f, ride = t - SLD_GO;
  const float END = slideAt(SLD_RIDE), OUT = SLD_GO + SLD_RIDE, LAND = OUT + 1.1f;
  float s = ride < 0 ? lerpf(-3.4f, -1.5f, smooth01(t / 2.2f)) : ride < 0.7f ? lerpf(-1.5f, slideAt(0.7f), sqf(ride / 0.7f)) : slideAt(ride);
  float kx = 0, ky = 0;
  if (s > 0 && t < OUT) slideBend(s + 0.6f, kx, ky);
  // Turns throw the rider up the outside wall.
  float push = ride > 1 ? 1 : 0;
  roll += (constrain(-kx * 3.4f, -1.0f, 1.0f) * push - roll) * min(1.0f, dt * 4.5f);
  sway += (constrain(-kx * 9, -2.4f, 2.4f) - sway) * min(1.0f, dt * 6);

  // ---- Outside: the sky and park, and the ball pit or the platform ----
  bool tube = t < OUT + 0.02f, outside = t > OUT - 3;
  float drop = clamp01((t - OUT) / (LAND - OUT));
  // Out of the end: up a little, then down into the balls.
  float eye = t < SLD_GO + 2 ? 0.05f : t < OUT ? 0.18f : 0.18f + 0.5f * drop * (1 - drop) - 0.28f * drop * drop;
  if (t < LAND + 0.1f && t > LAND) eye -= 0.05f;
  if (t < SLD_GO + 2 || outside) {
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) fb[y][x] = slidePark(((x + 0.5f) / q - 16) / 16, (13 - (y + 0.5f) / q) / 16 + eye);
    float hy = 13 + eye * 16;                      // the horizon's row
    if (!outside) {
      for (int y = 21 * q; y < H; y++)             // the platform's boards
        for (int x = 0; x < W; x++) fb[y][x] = (int)(y / q) == 21 ? 0xFFD040 : (int)(x / q) % 6 == 2 ? 0x8040C8 : 0xA860F0;
    } else {
      static const uint32_t BALL[6] = {0xFF2828, 0xFFD018, 0x2080FF, 0x30D048, 0xFF50B0, 0xFF8818};
      for (int r = 0; r < 8; r++) {                // rows of balls, nearer and bigger
        float u = r / 7.0f, size = 1.15f + 2.4f * u * u, y = hy + 2 + (30 - hy) * powf(u, 1.35f);
        for (int i = -1; i * size * 1.75f < 34; i++) {
          float bob = t > LAND ? fsin(t * 14 + i + r) * 0.8f * clamp01(1 - (t - LAND) * 0.8f) : 0;
          float bx = (i + (r & 1) * 0.5f) * size * 1.75f, by = y + bob;
          uint32_t c = BALL[(int)(fwHash(r * 41 + i * 7 + 2100) * 5.99f)];
          aaDisc(bx * q, by * q, size * q, scale(c, 175, 165, 190));
          aaDisc((bx - size * 0.1f) * q, (by - size * 0.14f) * q, size * 0.84f * q, c);
          if (size > 1.2f) aaDisc((bx - size * 0.35f) * q, (by - size * 0.4f) * q, size * 0.24f * q, 0xFFFFFF, 0.85f);
        }
      }
    }
  }

  // ---- The tube ----
  if (tube) {
    const int N = 30;
    static float zs[N], ox[N], oy[N];              // the tube's middle at each distance ahead
    float hx = 0, hy = 0, x = 0, y = 0, z = 0, ahead = END - s;
    for (int i = 0; i < N; i++) {
      float to = 0.34f * powf(1.14f, i);
      if (to > ahead) to = max(ahead, 0.01f);
      int n = 1 + (to - z) / 0.35f;
      float ds = (to - z) / n;
      for (int j = 0; j < n; j++) {
        float bx, by;
        slideBend(s + z, bx, by);
        hx += bx * ds, hy += by * ds, x += hx * ds, y += hy * ds, z += ds;
      }
      zs[i] = to, ox[i] = x, oy[i] = y;
    }
    float cr = fcos(roll), sr = fsin(roll), camX = 0.32f * sr, camY = -0.32f * cr;
    float in = -s;                                 // how far off the way in still is
    float safe[N];                                 // rays flatter than this can't have hit yet
    for (int i = 0; i < N; i++) {
      safe[i] = (0.99f - sqrtf(sqf(camX - ox[i]) + sqf(camY - oy[i]))) / zs[i];
      if (i && safe[i] > safe[i - 1]) safe[i] = safe[i - 1];
    }
    const uint32_t NONE = 0xFF000000;              // nothing of the tube here
    auto look = [&](float sx, float sy) -> uint32_t {
      float u = (sx / q - 16) * (0.0625f / SLD_F), v = (14 - sy / q) * (0.0625f / SLD_F);
      float dx = u * cr - v * sr, dy = u * sr + v * cr, X = camX, Y = camY, was = 0, wasZ = 0;
      int i = 0;
      if (in > 0) {                                // still outside: through the way in, or not?
        X += dx * in, Y += dy * in, wasZ = in, was = X * X + Y * Y;
        if (was > 1.9f) return NONE;
        if (was > 1) return was > 1.7f || was < 1.12f ? 0xFFFFFF : 0x2060FF;
        while (i < N && zs[i] <= in) i++;
      } else {
        float d = sqrtf(dx * dx + dy * dy);
        while (i < N && d < safe[i]) i++;
        if (i) {
          wasZ = zs[i - 1], X = camX + dx * wasZ - ox[i - 1], Y = camY + dy * wasZ - oy[i - 1], was = X * X + Y * Y;
        }
      }
      for (; i < N; i++) {
        float ax = camX + dx * zs[i] - ox[i], ay = camY + dy * zs[i] - oy[i], r2 = ax * ax + ay * ay;
        if (r2 >= 1) {
          float f = clamp01((1 - was) / (r2 - was + 1e-5f));
          X += (ax - X) * f, Y += (ay - Y) * f, wasZ += (zs[i] - wasZ) * f;
          break;
        }
        X = ax, Y = ay, was = r2, wasZ = zs[i];
      }
      if (i == N && ahead <= zs[N - 1] + 0.01f) return NONE;  // out of the far end
      return slideWall(max(0.0f, s + wasZ), sldAngle(X, Y), Y, wasZ, dx, dy, t, END);
    };
    static uint32_t first[MAXN][MAXN];
    for (int py = 0; py < H; py++)
      for (int px = 0; px < W; px++) first[py][px] = look(px + 0.5f, py + 0.5f);
    auto differ = [](uint32_t a, uint32_t b) {
      if (a == b) return false;
      if ((a ^ b) >> 24) return true;
      return abs((int)(a >> 16 & 255) - (int)(b >> 16 & 255)) + abs((int)(a >> 8 & 255) - (int)(b >> 8 & 255)) + abs((int)(a & 255) - (int)(b & 255)) > 110;
    };
    for (int py = 0; py < H; py++)
      for (int px = 0; px < W; px++) {
        uint32_t c = first[py][px];
        bool edge = (px && differ(c, first[py][px - 1])) || (px < W - 1 && differ(c, first[py][px + 1])) || (py && differ(c, first[py - 1][px])) || (py < H - 1 && differ(c, first[py + 1][px]));
        if (!edge) {
          if (c != NONE) fb[py][px] = c;
          continue;
        }
        int R = 0, G = 0, B = 0, hit = 0;
        for (int k = 0; k < 4; k++) {
          c = look(px + 0.25f + 0.5f * (k & 1), py + 0.25f + 0.5f * (k >> 1));
          if (c != NONE) R += c >> 16, G += c >> 8 & 255, B += c & 255, hit++;
        }
        if (hit) blendPx(px, py, rgb(R / hit, G / hit, B / hit), hit * 0.25f);
      }
    // Speed lines, flying out from the way ahead.
    if (ride > 2 && s < END - 6)
      for (int i = 0; i < 6; i++) {
        float ph = t * 2.1f + i * 0.167f, u = ph - floorf(ph), g = fwHash(i * 17 + (int)floorf(ph) * 5 + 2200) * 6.283f, r = 5 + 17 * u * u;
        aaLine(16 + r * fcos(g), 13 + r * fsin(g), 16 + (r + 2 + 3 * u) * fcos(g), 13 + (r + 2 + 3 * u) * fsin(g), 0.3f, 0.35f, 0xFFFFFF, 0.55f * u);
      }
  }

  // ---- Our own feet, out in front ----
  static const char *const SHOE[11] = {"...WWWW..", "..WLLLLW.", ".WLLLLLLW", ".WLLLLLLW", ".WDWWWWDW", "..LLLLLL.", "..DWWWWD.", "..LLLLLL.", "...SSSS..", "..JJJJJ..", ".JJJJJJJ."};
  static const char KEY[] = "WLDSJ";
  static const uint32_t PAL[] = {0xFFFFFF, 0xA0F020, 0x50A010, 0xFFFFFF, 0x3058D8};
  for (int f = 0; f < 2; f++) {
    float up = 0;
    if (t < SLD_GO) up = t > 1.2f ? 0.9f * fsin(t * 9 + f * PI) : 0;             // a wriggle to push off
    else if (t < OUT) up = 0.7f * fsin(t * 7.3f + f * 2) + (ky < -0.12f ? 2 : 0);  // feet fly up on the drops
    else up = t < LAND ? 4 * fsin(PI * drop) : -4 * smooth01((t - LAND) * 3) + 1.6f * fabsf(fsin((t - LAND) * 5 + f * 1.57f)) * smooth01(t - LAND - 1);
    int x0 = (f ? 17 : 6) + (int)roundf(sway), y0 = 21 - (int)roundf(up);
    if (t > LAND) x0 += f ? 1 : -1;
    if (q < 1) x0 &= ~1, y0 |= 1;                  // whole pixels on one panel
    for (int py = 0; py < H; py++)
      for (int px = 0; px < W; px++) {
        int c = (int)(px / q) - x0, r = (int)(py / q) - y0;
        if (r > 10 && r < 16) r = 10;
        if (c < 0 || c > 8 || r < 0 || r > 10) continue;
        const char *k = strchr(KEY, SHOE[r][f ? c : 8 - c]);
        if (k && *k) fb[py][px] = PAL[k - KEY];
      }
  }

  // ---- Splash: balls fly up past us, and some settle on our legs ----
  if (t > LAND - 0.05f) {
    static const uint32_t BALL[6] = {0xFF2828, 0xFFD018, 0x2080FF, 0x30D048, 0xFF50B0, 0xFF8818};
    float e = t - LAND + 0.05f;
    auto ball = [&](float x, float y, float r, int i) {
      uint32_t c = BALL[i % 6];
      aaDisc(x * q, y * q, r * q, scale(c, 175, 165, 190));
      aaDisc((x - r * 0.1f) * q, (y - r * 0.14f) * q, r * 0.84f * q, c);
      aaDisc((x - r * 0.35f) * q, (y - r * 0.4f) * q, r * 0.25f * q, 0xFFFFFF, 0.85f);
    };
    for (int i = 0; i < 7; i++) ball(i * 5.3f, 31.5f + 0.8f * fsin(e * 12 + i) * clamp01(1 - e * 0.7f) + 6 * clamp01(1 - e * 5), 3.1f, i * 5 + 1);
    for (int i = 0; i < 26; i++) {
      float et = e - 0.12f * fwHash(i + 2300) - (i > 15 ? 0.6f : 0), vy = 17 + 15 * fwHash(i + 2340);
      if (et < 0) continue;
      float y = 29 - vy * et + 9 * et * et, x = 16 + (fwHash(i + 2380) - 0.5f) * (18 + 20 * et);
      if (y < 34) ball(x, y, 1.7f + 1.5f * fwHash(i + 2420), i);
    }
  }
  // A flash of daylight on the way out.
  if (t > OUT - 0.25f && t < OUT + 0.45f) {
    float k = t < OUT ? (t - OUT + 0.25f) * 4 : 1 - (t - OUT) / 0.45f;
    for (int y = 0; y < H; y++)
      for (int x = 0; x < W; x++) blendPx(x, y, 0xFFFFF0, 0.6f * k);
  }
  gammaAll();
  storyFade(SLD_LEN);
}
#pragma GCC pop_options
