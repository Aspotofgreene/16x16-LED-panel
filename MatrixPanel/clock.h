// ============================================================================
// Clock: the time over a little sky that follows the real time of day.
// Dawn, day, sunset and night with the sun or moon (in its real phase) on its
// arc, stars at night, a light that runs round the edge once a minute for the
// seconds, and digits that roll over when they change. 32x32 on four panels
// (with the date and hills), 16x16 on one.
// ============================================================================

// Big digits for 32x32: 6 wide, 11 tall.
static const char *const CLK_BIG[10][11] = {
    {".####.", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", "##..##", ".####."},
    {"..##..", ".###..", "####..", "..##..", "..##..", "..##..", "..##..", "..##..", "..##..", "..##..", "######"},
    {".####.", "##..##", "....##", "....##", "...##.", "..##..", ".##...", "##....", "##....", "##....", "######"},
    {".####.", "##..##", "....##", "....##", "..###.", "....##", "....##", "....##", "....##", "##..##", ".####."},
    {"##..##", "##..##", "##..##", "##..##", "##..##", "######", "....##", "....##", "....##", "....##", "....##"},
    {"######", "##....", "##....", "##....", "#####.", "....##", "....##", "....##", "....##", "##..##", ".####."},
    {".####.", "##..##", "##....", "##....", "#####.", "##..##", "##..##", "##..##", "##..##", "##..##", ".####."},
    {"######", "....##", "....##", "...##.", "...##.", "..##..", "..##..", "..##..", "..##..", "..##..", "..##.."},
    {".####.", "##..##", "##..##", "##..##", ".####.", "##..##", "##..##", "##..##", "##..##", "##..##", ".####."},
    {".####.", "##..##", "##..##", "##..##", "##..##", ".#####", "....##", "....##", "....##", "##..##", ".####."}};
// Small digits for 16x16: 5 wide, 7 tall.
static const char *const CLK_SMALL[10][7] = {
    {".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."},
    {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."},
    {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"},
    {"#####", "...#.", "..#..", "...#.", "....#", "#...#", ".###."},
    {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."},
    {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."},
    {"..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###."},
    {"#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."},
    {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."},
    {".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.."}};

static uint8_t clkInk[32][32];  // which pixels the digits cover this frame

// Marks one digit (or a dash) in clkInk, shifted down by dy and clipped to
// its own box so a rolling digit slides in and out of a window.
void clkGlyph(char ch, int x, int y, int dy, bool big) {
  int w = big ? 6 : 5, h = big ? 11 : 7;
  for (int r = 0; r < h; r++) {
    int yy = y + r + dy;
    if (yy < y || yy >= y + h || yy < 0 || yy >= H) continue;
    for (int k = 0; k < w; k++) {
      bool on;
      if (ch == '-') on = r == h / 2 && k > 0 && k < w - 1;
      else if (ch < '0' || ch > '9') on = false;
      else on = (big ? CLK_BIG[ch - '0'][r][k] : CLK_SMALL[ch - '0'][r][k]) == '#';
      if (on && x + k >= 0 && x + k < W) clkInk[yy][x + k] = 1;
    }
  }
}

// Each digit position remembers what it shows and rolls to a new value.
struct ClkDigit {
  char now = ' ', was = ' ';
  float t = 1;
  void set(char c) {
    if (c != now) was = now, now = c, t = now == ' ' || was == ' ' ? 1 : 0;
  }
  void draw(int x, int y, bool big) {
    t = min(1.0f, t + frameDt * 3.2f);
    int h = big ? 11 : 7;
    if (t >= 1) {
      clkGlyph(now, x, y, 0, big);
      return;
    }
    float e = ease(t);
    clkGlyph(was, x, y, (int)lroundf(-e * (h + 1)), big);      // the old one rises out
    clkGlyph(now, x, y, (int)lroundf((1 - e) * (h + 1)), big);  // the new one rises in
  }
};
static ClkDigit clkD[4];

// Where the sun is: e from -1 (midnight) through 0 (sunrise/sunset) to 1
// (noon), and u, how far across the sky it is (0..1) during the day or night.
void clkSun(const struct tm &ti, float hr, float &e, float &u, bool &day) {
  float len = 12 + 2.8f * cosf((ti.tm_yday - 172) * 2 * PI / 365);  // hours of daylight
  float rise = 12.75f - len / 2, set = 12.75f + len / 2;
  day = hr >= rise && hr < set;
  if (day) u = (hr - rise) / len;
  else u = pmod(hr - set, 24) / (24 - len);
  e = (day ? 1 : -1) * sinf(PI * u);
}

// The moon's phase from the date: 0 new, 0.5 full.
float clkMoonPhase(time_t now) { return pmod((now - 947182440L) / 86400.0f / 29.530588f, 1); }

// One pixel along the edge, counted clockwise from the top middle.
void clkEdge(int i, int n, int &x, int &y) {
  int P = 4 * (n - 1), j = ((i + n / 2) % P + P) % P, s = n - 1;
  if (j < s) x = j, y = 0;
  else if (j < 2 * s) x = s, y = j - s;
  else if (j < 3 * s) x = s - (j - 2 * s), y = s;
  else x = 0, y = s - (j - 3 * s);
}

void drawClock() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  struct tm ti;
  bool known = getLocalTime(&ti, 0);
  bool big = W >= 32;
  float sec = known ? ti.tm_sec + tv.tv_usec / 1e6f : 0;
  float hr = known ? ti.tm_hour + ti.tm_min / 60.0f + sec / 3600 : 21;
  float e = -0.6f, u = 0.5f;
  bool day = false;
  if (known) clkSun(ti, hr, e, u, day);

  // The sky: night, twilight glow near sunrise and sunset, and day, kept dim
  // so the digits stand out.
  float dayK = clamp01(e * 4), twK = clamp01(1 - fabsf(e) / 0.22f), nightK = clamp01(-e * 4);
  uint32_t top = lerpColor(lerpColor(0x020310, 0x0C2A66, dayK), 0x1A1848, twK * 0.8f);
  uint32_t low = lerpColor(lerpColor(0x070A22, 0x2A62A0, dayK), 0x8A3418, twK * 0.85f);
  for (int y = 0; y < H; y++) {
    uint32_t c = lerpColor(top, low, sqf(y / (H - 1.0f)));
    for (int x = 0; x < W; x++) fb[y][x] = c;
  }
  // Stars that twinkle at night.
  int stars = big ? 22 : 9;
  for (int i = 0; i < stars && nightK > 0; i++) {
    float tw = 0.45f + 0.55f * fsin(tsec * (1.3f + fwHash(i + 610)) + i * 2.1f);
    blendPx(fwHash(i + 600) * W, fwHash(i + 620) * H * (big ? 0.8f : 1), 0xC8D0FF, nightK * tw * 0.8f);
  }
  float S2 = W / 16.0f;  // 1 on one panel, 2 on four
  // The sun (or moon) on its arc across the top.
  float bx = (1.5f + u * 13) * S2, by = (3.6f - 2.6f * sinf(PI * u)) * S2;
  if (day) {
    softGlow(bx / S2, by / S2, 2.4f, 0x403010, 0.9f);
    aaDisc(bx, by, big ? 1.9f : 0.9f, 0xFFC848);
  } else if (known) {
    float ph = clkMoonPhase(tv.tv_sec), r = big ? 1.8f : 0.9f;
    float lit = 1 - fabsf(ph - 0.5f) * 2;  // 0 new .. 1 full
    softGlow(bx / S2, by / S2, 2, 0x18181C, 0.4f + 0.6f * lit);
    aaDisc(bx, by, r, mix8(0x807C70, 0xF0ECD8, lit * 256));
    if (lit < 0.95f)  // the dark part: a sky-coloured disc slid across it
      aaDisc(bx + (ph < 0.5f ? -1 : 1) * r * 2 * lit, by, r * 1.02f, lerpColor(top, low, sqf(by / H)), 0.85f);
  }
  // Day: two small clouds drifting by. 32x32 also gets hills and a cottage.
  if (big) {
    for (int i = 0; i < 2 && dayK + twK > 0; i++) {
      float cx = pmod(tsec * (0.5f + i * 0.3f) + i * 19, W + 14) - 7;
      uint32_t lit = lerpColor(0x6A7890, 0xA05A48, twK), sh = lerpColor(0x3A4A68, 0x5A2A38, twK);
      puffCloud(cx, 4 + i * 2.5f, 0.7f, lit, sh, 0.55f * clamp01(dayK + twK));
    }
    uint32_t farC = lerpColor(0x06100C, 0x184420, dayK), nearC = lerpColor(0x030806, 0x0E3014, dayK);
    for (int x = 0; x < W; x++) {
      float f = 27.2f + 1.4f * fsin(x * 0.23f + 1) + 0.6f * fsin(x * 0.61f);
      float n = 29.4f + 1.1f * fsin(x * 0.37f + 4) + 0.4f * fsin(x * 0.9f);
      for (int y = 0; y < H; y++) {
        if (y + 1 > n) fb[y][x] = lerpColor(fb[y][x], nearC, clamp01(y + 1 - n));
        else if (y + 1 > f) fb[y][x] = lerpColor(fb[y][x], farC, clamp01(y + 1 - f));
      }
    }
    // A cottage whose window glows when it gets dark.
    for (int y = 24; y < 30; y++)
      for (int x = 23; x < 30; x++) {
        int d = abs(x - 26);
        if (y < 27 ? d <= y - 24 : d <= 2) setPx(x, y, y < 27 ? 0x2A1210 : 0x160E0A);  // roof, walls
      }
    setPx(28, 24, 0x160E0A);  // chimney
    uint32_t win = lerpColor(0x0A0806, 0xFFB040, clamp01(nightK + twK * 0.6f));
    setPx(25, 28, win), setPx(27, 28, win), setPx(26, 29, 0x0A0604);  // windows, door
  }

  // The seconds: a light with a fading tail runs round the edge once a minute.
  int n = W, P = 4 * (n - 1), tail = big ? 16 : 9;
  float head = sec / 60 * P;
  uint32_t sc = cfg.rainbowText ? hsv((uint16_t)(tsec * 6000)) : cfg.textColor;
  for (int k = 0; k <= tail; k++) {
    int i = (int)floorf(head) - k, x, y;
    float d = head - i, b = d < 1 ? d : sqf(1 - (d - 1) / tail);
    if (b <= 0 || i < 0) continue;
    clkEdge(i, n, x, y);
    blendPx(x, y, k == 0 ? 0xFFFFFF : mix8(sc, 0xFFFFFF, 80), b * (k == 0 ? 1 : 0.85f));
  }
  // A pulse round the whole edge at the top of each minute.
  if (known && sec < 0.6f)
    for (int i = 0; i < P; i++) {
      int x, y;
      clkEdge(i, n, x, y);
      blendPx(x, y, sc, (0.6f - sec) * 0.8f);
    }

  // The digits.
  char hh[3] = "--", mm[3] = "--";
  if (known) {
    int h = ti.tm_hour;
    if (!cfg.clock24) h = h % 12 ? h % 12 : 12;
    snprintf(hh, 3, cfg.clock24 ? "%02d" : "%2d", h);
    snprintf(mm, 3, "%02d", ti.tm_min);
  }
  clkD[0].set(hh[0]), clkD[1].set(hh[1]), clkD[2].set(mm[0]), clkD[3].set(mm[1]);
  memset(clkInk, 0, sizeof(clkInk));
  bool one = hh[0] == ' ';  // a single-digit hour: centre what's there
  int y0 = big ? 7 : 0;
  if (big) {
    // Two-digit hours: 1-6, 8-13, colon 15-16, 18-23, 25-30. One digit: shifted to centre.
    if (one) {
      clkD[1].draw(5, y0, true), clkD[2].draw(15, y0, true), clkD[3].draw(22, y0, true);
    } else {
      clkD[0].draw(1, y0, true), clkD[1].draw(8, y0, true), clkD[2].draw(18, y0, true), clkD[3].draw(25, y0, true);
    }
  } else {  // hours above minutes
    if (!one) clkD[0].draw(2, 0, false);
    clkD[1].draw(one ? 5 : 8, 0, false);
    clkD[2].draw(2, 9, false);
    clkD[3].draw(8, 9, false);
  }
  if (big) {  // the colon, outlined like the digits
    int cx = one ? 12 : 15;
    for (int j = 0; j < 2; j++)
      for (int dy = 0; dy < 2; dy++)
        for (int dx = 0; dx < 2; dx++) clkInk[y0 + 2 + j * 5 + dy][cx + dx] = 2;
  }
  // A dark outline so the digits read on any sky, then the digits themselves.
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      if (clkInk[y][x]) continue;
      bool near = false;
      for (int j = -1; j <= 1 && !near; j++)
        for (int i = -1; i <= 1; i++) {
          int X = x + i, Y = y + j;
          if (X >= 0 && Y >= 0 && X < W && Y < H && clkInk[Y][X]) {
            near = true;
            break;
          }
        }
      if (near) fb[y][x] = mix8(fb[y][x], 0, 200);
    }
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++)
      if (clkInk[y][x]) {
        uint32_t c = cfg.rainbowText ? hsv((uint16_t)(tsec * 6000) + x * (big ? 1250 : 2500) + y * (big ? 400 : 800)) : cfg.textColor;
        int r = big ? y - y0 : y % 9;  // a little lighter at the top of each digit
        if (clkInk[y][x] == 2) {  // the colon blinks with the seconds
          float k = 0.3f + 0.7f * clamp01(1.4f - fmodf(sec, 1) * 2);
          fb[y][x] = mix8(0x000000, c, k * 256);
        } else fb[y][x] = mix8(c, 0xFFFFFF, max(0, 60 - r * (big ? 9 : 14)));
      }
  if (big) {
    // The date underneath, e.g. "SAT 13".
    if (known) {
      static const char *const DAYS[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
      char d[8];
      snprintf(d, sizeof(d), "%s %d", DAYS[ti.tm_wday], ti.tm_mday);
      int w = strlen(d) * 4 - 1, x = (W - w) / 2;
      for (int y = 19; y < 26; y++)
        for (int xx = x - 1; xx <= x + w; xx++) blendPx(xx, y, 0, 0.55f);
      tinyText(d, x, 20, mix8(cfg.rainbowText ? 0xC0C0C0 : cfg.textColor, 0xFFFFFF, 90));
    }
  }
}
