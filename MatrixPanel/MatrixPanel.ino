// Matrix Panel firmware for a 16x16 WS2812B matrix on an ESP32-S3.
// Effects, clock, scrolling text and pixel art, controlled from a phone web page.
//
// First boot: join the Wi-Fi hotspot "Matrix-Panel" ("Matrix-Panel-2" on the C6) on your phone, the control
// page opens automatically (or browse to http://192.168.4.1). Enter your home
// Wi-Fi under Settings. After that, open http://matrix.local (http://matrix2.local on the C6) (or the IP address
// that scrolls across the panel at startup).

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Adafruit_NeoPixel.h>
#include <Adafruit_GFX.h>
#include <time.h>
#include <esp_task_wdt.h>
#include <Update.h>
// Each board gets its own names so two panels can share a Wi-Fi network:
// the ESP32-S3 is "matrix", the ESP32-C6 is "matrix2".
#if CONFIG_IDF_TARGET_ESP32C6
#define AP_NAME        "Matrix-Panel-2"
#define HOSTNAME       "matrix2"
#else
#define AP_NAME        "Matrix-Panel"
#define HOSTNAME       "matrix"
#endif
#if CONFIG_IDF_TARGET_ESP32C6
#define CHIP_NAME      "ESP32-C6"
#else
#define CHIP_NAME      "ESP32-S3"
#endif
#define FW_INFO        "built " __DATE__ " for " CHIP_NAME  // shown on the Settings page
#include "webpage.h"

// ---- Fast maths ---------------------------------------------------------------
// The chip's hardware random() waits for fresh noise each call, which is far
// too slow for effects that roll dice for every pixel; a small xorshift
// generator (seeded from the hardware) is plenty for pictures.
uint32_t rngState = 0x9E3779B9;
inline uint32_t frand() {
  rngState ^= rngState << 13;
  rngState ^= rngState >> 17;
  rngState ^= rngState << 5;
  return rngState;
}
inline long fastRandom(long hi) { return hi > 0 ? (long)(frand() % (uint32_t)hi) : 0; }
inline long fastRandom(long lo, long hi) { return hi > lo ? lo + (long)(frand() % (uint32_t)(hi - lo)) : lo; }
#define random fastRandom
// Quick sine and cosine (within about 0.001), much cheaper than sinf/cosf.
inline float fsin(float x) {
  x *= 0.15915494f;
  x -= floorf(x + 0.5f);
  float y = 8 * x - 16 * x * fabsf(x);
  return 0.225f * (y * fabsf(y) - y) + y;
}
inline float fcos(float x) { return fsin(x + 1.5707963f); }

// ---- Hardware ---------------------------------------------------------------
#if CONFIG_IDF_TARGET_ESP32S3
#define RMT_BLOCKS RMT_MEM_NUM_BLOCKS_4
#else
#define RMT_BLOCKS RMT_MEM_NUM_BLOCKS_2  // e.g. the ESP32-C6 has smaller RMT memory
#endif
#define LED_PIN        4      // matrix DIN
#define PW             16     // one panel is PW x PW
#define MAXN           32     // the biggest canvas: four panels in a square
#define NUM_LEDS       (PW * PW)
// The LEDs' current is capped at about two-thirds of the power supply's rating
// (set on the web page). A full-white 16x16 panel can pull ~15 A, far more than
// a USB-C supply gives: a 3 A supply caps the LEDs at 2000 mA.
#define PSU_AMPS_DEFAULT 3
// Four panels can be chained into a 32x32 square (a setting on the web page).
// With four panels, effects that know how draw on a 32x32 canvas; the rest
// (and text, clock and pictures) draw on 16x16, which is scaled up 2x.
#define MAX_LEDS       (NUM_LEDS * 4)

// Small boards with chip antennas often fail to broadcast at full power.
#define TX_POWER       WIFI_POWER_8_5dBm
#define IMG_SLOTS      8
#define IMG_BYTES      (NUM_LEDS * 3)
#define LIVE_SLOT      255

enum Mode { MODE_EFFECT, MODE_CLOCK, MODE_TEXT, MODE_IMAGE };
enum Effect {
  FX_SOLID, FX_RAINBOW, FX_PLASMA, FX_FIRE, FX_MATRIX, FX_TWINKLE, FX_LIFE,
  FX_AURORA, FX_LAVA, FX_OCEAN, FX_SUNSET, FX_BALLOONS,
  FX_STARS, FX_FIREWORKS, FX_RAIN, FX_BOUNCE, FX_SPIRAL, FX_RIPPLES, FX_SNAKE,
  FX_HALLOWEEN, FX_SNOW, FX_CHASE, FX_HEARTS,
  FX_GARDEN, FX_ROCKET, FX_FISH, FX_DAY, FX_CAT, FX_SNOWMAN,  // stories (keep together)
  FX_DREAM,
  FX_HATCH, FX_UFO, FX_SHOWER, FX_VOLCANO, FX_FETCH,  // more stories, added after Dream to keep saved numbers
  // (Hatching and Fetch were removed; their numbers stay empty so saved playlists still line up)
  FX_RACE, FX_BRICKS,  // retro arcade stories
  FX_PUNCH, FX_WEB, FX_IRON, FX_SKY, FX_BAT, FX_SHIELD, FX_SMASH, FX_SPARK, FX_ANT, FX_THUNDER, FX_ARROW, FX_BARK,  // heroes
  FX_CLOUDS,
  FX_FIREFLIES, FX_KOI, FX_LEAVES, FX_CANDLE, FX_CAMPFIRE, FX_RAINYWIN, FX_MOONRISE, FX_JELLY,
  FX_INK, FX_TIDEPOOL, FX_KALEIDO, FX_GALAXY, FX_BEACH, FX_HOURGLASS, FX_BREATHEGUIDE,  // more calm
  FX_NEWYEAR, FX_BIRTHDAY, FX_ANNIVERSARY,  // more seasonal
  FX_DRIVE,  // Sunset Drive
  FX_WAVE,   // Great Wave
  FX_TRAIN,  // Mountain Train
  FX_DRAGON, // Moon Dragon
  FX_SLIDE,  // Tube Slide
  FX_COUNT
};

// Playlist entries: effect numbers, or one of these.
#define PL_CLOCK       200
#define PL_TEXT        201
#define PL_IMG         210    // + picture slot
#define MAX_PL         128    // room for every effect, the clock, text and all pictures

Adafruit_NeoPixel strip(MAX_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);
WebServer server(80);
DNSServer dns;
Preferences prefs;

struct Config {
  bool on;
  uint8_t mode, effect, brightness, speed, slot;
  uint32_t color, textColor;
  bool rainbowText, autoCycle, clock24, shuffle;  // autoCycle = playlist playing
  uint16_t cycleSecs;
  String text, tz;
  uint8_t corner;          // where pixel 0 sits: 0 TL, 1 TR, 2 BL, 3 BR
  uint8_t rotate;          // turns the picture clockwise in 90-degree steps (0-3)
  bool vertical, serpentine;
  uint8_t panels;          // 1, or 4 chained into a 32x32 square
  uint8_t tilePos[4];      // where each panel in the chain sits: 0 TL, 1 TR, 2 BL, 3 BR
  uint8_t tileRot[4];      // how each panel is turned, in 90-degree steps
  uint8_t psuAmps;         // the power supply's rating, for the current cap
} cfg;
uint32_t tileTestUntil = 0;  // while set, four panels show their numbers instead

// The canvas effects draw on: W x H pixels, either 16 or 32 square.
// S is pixels per 16th of the canvas (1 or 2), SK its inverse, so effects can
// keep working in 0..16 units: cx(x) turns a pixel into those units.
int W = PW, H = PW;
float S = 1, SK = 1;
inline float cx(int x) { return (x + 0.5f) * SK - 0.5f; }
// How much of pixel row (or column) p lies past edge e, an edge in 16ths
// (for S = 1 that is y + 1 - e). Gives smooth edges at any canvas size.
inline float covAt(int p, float e) { return constrain(p + 1 - e * S, 0.0f, 1.0f); }
// The other way: a position in 16ths to canvas pixels (for drawing).
inline float nx(float u) { return (u + 0.5f) * S - 0.5f; }
uint32_t fb[MAXN][MAXN];     // frame buffer, 0xRRGGBB, (0,0) = top-left
uint8_t imgBuf[IMG_BYTES];
bool apMode = false;
uint32_t saveAt = 0;
String notice;               // one-off message scrolled over everything (IP etc.)
int noticeRepeats = 0;

float frameDt = 0, tsec = 0;
float textX = PW, noticeX = PW;
uint32_t lastFrame = 0, lastCycle = 0;
float fpsNow = 0, drawMs = 0;  // measured frame rate, and time spent drawing each frame
uint8_t lastMode = 255, lastEffect = 255;
bool fxFresh = true;         // true on the first frame of an effect
uint8_t fadeLevel = 255;     // dims the whole panel (kept at full; transitions blend instead)
// Transitions: when the picture changes, the last frame shown gives way to
// the new one with a randomly chosen style (slide, iris, melt, blinds, clock
// sweep, sparkle or zoom).
#define TRANS_MS       1600
// These are at the LEDs' size (16 or 32 square), whatever the canvas is.
int ON = PW;                 // output size: PW, or 2 * PW for four panels
uint32_t shownFb[MAXN][MAXN];  // what is on the LEDs right now
uint32_t prevFb[MAXN][MAXN];   // the frame we are transitioning away from
uint8_t transN[MAXN][MAXN];    // per-pixel delay for the current transition style
uint32_t transTmp[MAXN][MAXN]; // the new frame, while a transition moves it about
uint8_t transStyle = 0, transDir = 0;
uint32_t transAt = 0;
uint8_t lastSlot = 255;

uint8_t playlist[MAX_PL];
int plLen = 0, plPos = -1;
uint8_t bag[MAX_PL];         // shuffle order: every item plays once before any repeats
int bagLen = 0, bagPos = 0;
bool textPassDone = false;

// ---- Pixel helpers ----------------------------------------------------------
// Turns (x, y) clockwise on an n x n square, in 90-degree steps.
inline void turnXY(int &x, int &y, int n, int turns) {
  for (int r = 0; r < turns; r++) {
    int t = x;
    x = n - 1 - y;
    y = t;
  }
}
// The LED number of (x, y) within one panel, from its wiring settings.
uint16_t wireIndex(int x, int y) {
  if (cfg.corner & 1) x = PW - 1 - x;
  if (cfg.corner & 2) y = PW - 1 - y;
  int major = cfg.vertical ? x : y;
  int minor = cfg.vertical ? y : x;
  if (cfg.serpentine && (major & 1)) minor = PW - 1 - minor;
  return major * PW + minor;
}
uint16_t ledIndex(int x, int y) {
  turnXY(x, y, PW, cfg.rotate);
  return wireIndex(x, y);
}
// Four panels: (X, Y) on the 32x32 square. Also says which panel in the chain
// it lands on and where on that panel, for the panel test.
int tK, tLX, tLY;
uint16_t ledIndex4(int X, int Y) {
  turnXY(X, Y, 2 * PW, cfg.rotate);
  int pos = (Y >= PW ? 2 : 0) + (X >= PW ? 1 : 0), k = 0;
  while (k < 3 && cfg.tilePos[k] != pos) k++;
  int lx = X % PW, ly = Y % PW;
  tK = k, tLX = lx, tLY = ly;
  turnXY(lx, ly, PW, cfg.tileRot[k]);
  return k * NUM_LEDS + wireIndex(lx, ly);
}
// The panel test: each panel shows its place in the chain as a big number,
// with a red line along its top, a green line down its left and a white dot
// in its top-left corner.
uint32_t tileTestColor(int k, int x, int y) {
  static const char *const DIG[4][5] = {{".X.", "XX.", ".X.", ".X.", "XXX"},
                                        {"XX.", "..X", ".X.", "X..", "XXX"},
                                        {"XX.", "..X", ".X.", "..X", "XX."},
                                        {"X.X", "X.X", "XXX", "..X", "..X"}};
  static const uint32_t BG[4] = {0x001060, 0x400040, 0x004030, 0x402000};
  if (x == 0 && y == 0) return 0xFFFFFF;
  if (y == 0) return 0xFF0000;
  if (x == 0) return 0x00FF00;
  if (x >= 5 && y >= 3 && x < 11 && y < 13 && DIG[k][(y - 3) / 2][(x - 5) / 2] == 'X') return 0xFFFFFF;
  return BG[k];
}
// Sends the strip's colours to the LEDs. The NeoPixel library's own show()
// waits forever on the chip's RMT peripheral with its smallest buffer; with
// 1024 LEDs and busy Wi-Fi that could stall now and then until the watchdog
// restarted the panel. This uses a bigger buffer and gives up after 100 ms,
// so a hiccup costs one frame instead. The send runs in the background, so
// the next frame is drawn while this one goes out.
rmt_data_t *ledBits = nullptr;
uint32_t ledErrors = 0;  // sends that failed or timed out (shown in /api/state)
size_t ledBitsN = 0;
bool ledRmtReady = false;
void ledShow() {
  // Wait for the last frame to finish going out before reusing its buffer
  // (skip this frame if it seems stuck).
  for (uint32_t w0 = millis(); ledRmtReady && !rmtTransmitCompleted(LED_PIN);) {
    if (millis() - w0 > 100) {
      ledErrors++;
      return;
    }
    delayMicroseconds(50);
  }
  size_t need = strip.numPixels() * 24;
  if (need > ledBitsN) {
    free(ledBits);
    ledBits = (rmt_data_t *)malloc(need * sizeof(rmt_data_t));
    ledBitsN = ledBits ? need : 0;
    if (!ledBits) return;
  }
  if (!ledRmtReady) {
    ledRmtReady = rmtInit(LED_PIN, RMT_TX_MODE, RMT_BLOCKS, 10000000);  // 0.1 us ticks
    if (!ledRmtReady) return;
  }
  const uint8_t *px = strip.getPixels();  // already in the LEDs' GRB order
  rmt_data_t *b = ledBits;
  for (size_t i = 0; i < strip.numPixels() * 3; i++)
    for (int k = 7; k >= 0; k--, b++) {
      bool one = px[i] >> k & 1;
      b->level0 = 1, b->duration0 = one ? 8 : 4, b->level1 = 0, b->duration1 = one ? 4 : 8;
    }
  if (!rmtWriteAsync(LED_PIN, ledBits, need)) ledErrors++;
}

// Sets how many LEDs the strip drives. Going down to one panel blanks the
// other three first, so they don't freeze on an old frame.
void applyPanels() {
  uint16_t want = cfg.panels == 4 ? MAX_LEDS : NUM_LEDS;
  ON = cfg.panels == 4 ? 2 * PW : PW;
  if (strip.numPixels() == want) return;
  transAt = 0;  // the old frame was a different size
  memset(shownFb, 0, sizeof(shownFb));
  if (strip.numPixels() > want) {
    strip.clear();
    ledShow();
  }
  strip.updateLength(want);
}

inline void setPx(int x, int y, uint32_t c) {
  if (x >= 0 && y >= 0 && x < W && y < H) fb[y][x] = c;
}

void fill(uint32_t c) {
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) fb[y][x] = c;
}

uint32_t scale(uint32_t c, uint8_t r, uint8_t g, uint8_t b) {
  return (((c >> 16 & 0xFF) * r >> 8) << 16) | (((c >> 8 & 0xFF) * g >> 8) << 8) | ((c & 0xFF) * b >> 8);
}

void fadeAll(uint8_t r, uint8_t g, uint8_t b) {
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) fb[y][x] = scale(fb[y][x], r, g, b);
}

uint32_t hsv(uint16_t hue, uint8_t sat = 255, uint8_t val = 255) {
  return Adafruit_NeoPixel::gamma32(Adafruit_NeoPixel::ColorHSV(hue, sat, val));
}

// Push what is shown (shownFb, ON x ON) to the LEDs with brightness and the
// power limit applied. Four panels can show the panel test instead.
void pushFrame() {
  bool four = ON == 2 * PW;
  bool test = four && tileTestUntil && (int32_t)(millis() - tileTestUntil) < 0;
  if (!test) tileTestUntil = 0;
  auto px = [&](int X, int Y, uint16_t &idx) -> uint32_t {
    if (!four) return idx = ledIndex(X, Y), shownFb[Y][X];
    idx = ledIndex4(X, Y);
    return test ? tileTestColor(tK, tLX, tLY) : shownFb[Y][X];
  };
  uint16_t idx;
  uint32_t sum = 0;
  for (int Y = 0; Y < ON; Y++)
    for (int X = 0; X < ON; X++) {
      uint32_t c = px(X, Y, idx);
      sum += (c >> 16 & 0xFF) + (c >> 8 & 0xFF) + (c & 0xFF);
    }
  // Brightness times transition fade, out of 255 * 255.
  uint32_t bri = cfg.on ? cfg.brightness * fadeLevel : 0;
  // Each channel at full is roughly 20 mA.
  uint32_t ma = (uint64_t)sum * 20 * bri / (255UL * 255UL * 255UL);
  uint32_t limit = cfg.psuAmps * 2000UL / 3;
  if (ma > limit) bri = (uint64_t)bri * limit / ma;
  const uint32_t FULL = 255UL * 255UL;
  for (int Y = 0; Y < ON; Y++)
    for (int X = 0; X < ON; X++) {
      uint32_t c = px(X, Y, idx);
      strip.setPixelColor(idx, (c >> 16 & 0xFF) * bri / FULL, (c >> 8 & 0xFF) * bri / FULL, (c & 0xFF) * bri / FULL);
    }
  ledShow();
}

// Copies the canvas into shownFb at the LEDs' size. A 16x16 canvas on four
// panels is doubled with a pixel-art scaler (EPX) that rounds off staircase
// diagonals, so sprites and text look drawn rather than blown up. Photos are
// doubled plainly.
void presentCanvas(bool smooth = true) {
  int k = ON / W;
  if (k == 1) {
    for (int Y = 0; Y < ON; Y++) memcpy(shownFb[Y], fb[Y], ON * sizeof(uint32_t));
    return;
  }
  for (int y = 0; y < W; y++)
    for (int x = 0; x < W; x++) {
      uint32_t E = fb[y][x], *o0 = &shownFb[2 * y][2 * x], *o1 = &shownFb[2 * y + 1][2 * x];
      o0[0] = o0[1] = o1[0] = o1[1] = E;
      if (!smooth) continue;
      uint32_t B = y > 0 ? fb[y - 1][x] : E, D = x > 0 ? fb[y][x - 1] : E;
      uint32_t F = x < W - 1 ? fb[y][x + 1] : E, Hh = y < W - 1 ? fb[y + 1][x] : E;
      if (B == Hh || D == F) continue;
      if (D == B) o0[0] = D;
      if (B == F) o0[1] = F;
      if (D == Hh) o1[0] = D;
      if (Hh == F) o1[1] = F;
    }
}

// Sets the canvas size. Effects that can draw at 32x32 get it on four panels.
void setCanvas(int n) {
  W = H = n;
  S = n / (float)PW;
  SK = 1 / S;
}

// Adafruit_GFX target that draws text into the frame buffer in full colour.
class FbGfx : public Adafruit_GFX {
 public:
  FbGfx() : Adafruit_GFX(PW, PW) {}
  uint32_t ink = 0xFFFFFF;
  bool rainbow = false;
  void drawPixel(int16_t x, int16_t y, uint16_t) override {
    setPx(x, y, rainbow ? hsv((uint16_t)(tsec * 6000) + x * 2500 + y * 800) : ink);
  }
} gfx;

// Advances a step counter for effects that move in discrete steps.
int ticks(float &acc, float perSec) {
  acc += frameDt * perSec * cfg.speed / 50.0f;
  int n = (int)acc;
  acc -= n;
  return min(n, 4);
}

// ---- Effects ----------------------------------------------------------------
void fxPlasma() {
  float t = tsec;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float X = cx(x), Y = cx(y), dx = X - 7.5f, dy = Y - 7.5f;
      float v = fsin(X * 0.35f + t) + fsin(Y * 0.3f - t * 0.8f) + fsin((X + Y) * 0.25f + t * 0.6f) +
                fsin(sqrtf(dx * dx + dy * dy) * 0.45f - t * 1.2f);
      fb[y][x] = hsv((uint16_t)((v + 4) * 8192));
    }
}

uint8_t heat[MAXN][MAXN];  // y = 0 is the bottom row
uint32_t heatColor(uint8_t t) {
  uint8_t t192 = t * 191 / 255, ramp = (t192 & 63) << 2;
  if (t192 >= 128) return 0xFFFF00 | ramp;
  if (t192 >= 64) return 0xFF0000 | (ramp << 8);
  return (uint32_t)ramp << 16;
}

// The full-screen fire on the 32x32 canvas. Heat rises a row per step,
// blending with its neighbours, and is eaten away by a smooth pattern of
// cool patches that drifts upwards with it, so solid tongues of flame
// lick upwards, sway and break off.
float vnoise(float x, float y);
void fxFire32() {
  static float acc;
  static uint32_t s;
  static uint8_t fuel[MAXN];
  if (fxFresh) memset(heat, 0, sizeof(heat));
  for (int n = ticks(acc, 26); n > 0; n--) {
    s++;
    float drift = s * 0.011f;
    for (int y = H - 1; y >= 2; y--)
      for (int x = 0; x < W; x++) {
        int l = heat[max(x - 1, 0)][y - 1], r = heat[min(x + 1, W - 1)][y - 1];
        float v = vnoise(x * 0.42f + drift, (y - (int)s) * 0.11f);
        int cool = 4 + 36 * v * v * v + y / 4;
        heat[x][y] = max(0, (heat[x][y - 1] * 2 + l + r + heat[x][y - 2] * 2) / 6 - cool);
      }
    for (int x = 0; x < W; x++) {
      if (random(5) == 0) fuel[x] = random(170, 256);  // the logs flare and settle unevenly
      heat[x][1] = (heat[x][1] + fuel[x]) / 2, heat[x][0] = fuel[x];
    }
  }
  for (int x = 0; x < W; x++)
    for (int y = 0; y < H; y++) fb[H - 1 - y][x] = heatColor(heat[x][y]);
}

void fxFire() {
  static float acc;
  if (S > 1) return fxFire32();
  // On a taller canvas the fire steps twice as often and cools half as much
  // per step, so the flames still reach the same height on the panel.
  for (int n = ticks(acc, 25 * S); n > 0; n--) {
    for (int x = 0; x < W; x++)
      for (int y = 0; y < H; y++) heat[x][y] = max(0, heat[x][y] - (int)random(0, S > 1 ? 21 : 30));
    uint8_t next[MAXN][MAXN];
    memcpy(next, heat, sizeof(heat));
    for (int x = 0; x < W; x++)
      for (int y = H - 1; y >= 2; y--) {
        int l = heat[max(x - 1, 0)][y - 1], r = heat[min(x + 1, W - 1)][y - 1];
        next[x][y] = (heat[x][y - 1] * 2 + l + r + heat[x][y - 2] * 2) / 6;
      }
    memcpy(heat, next, sizeof(heat));
    for (int x = 0; x < W; x++)
      if (random(255) < 170) heat[x][random(2)] = min(255, heat[x][0] + (int)random(160, 255));
  }
  for (int x = 0; x < W; x++)
    for (int y = 0; y < H; y++) fb[H - 1 - y][x] = heatColor(heat[x][y]);
}

int8_t drops[MAXN];
// The digital rain at 32x32 with depth: far columns are dim, thin, slow
// and short; near ones are bright, wide, fast and long, and pass in front.
float fwHash(uint32_t i);
uint32_t lerpColor(uint32_t a, uint32_t b, float f);
// Mixes colour c into the pixel by amount a (0..1), skipping pixels off the canvas.
void mixPx(int x, int y, uint32_t c, float a) {
  if (x >= 0 && y >= 0 && x < W && y < H && a > 0) fb[y][x] = lerpColor(fb[y][x], c, min(a, 1.0f));
}
struct CodeDrop {
  float y, v;
  int8_t x, len, z;
  void reset(bool anywhere);
};
CodeDrop code[40];
void CodeDrop::reset(bool anywhere) {
  CodeDrop &r = *this;
  int z = random(10) < 5 ? 0 : random(10) < 7 ? 1 : 2;  // half far, then middle, a few near
  r.z = z, r.x = random(W - (z == 2 ? 1 : 0));
  // Tails vary a lot: some drops are short flickers, others long streaks.
  int lo = z == 0 ? 2 : z == 1 ? 3 : 5, hi = z == 0 ? 14 : z == 1 ? 24 : 32;
  r.len = 2 * (random(10) < 3 ? random(lo, lo + 4) : random(lo + 3, hi));  // doubled: longer streaks
  r.v = (z == 0 ? rnd(5, 8) : z == 1 ? rnd(10, 15) : rnd(20, 28));
  r.y = anywhere ? rnd(0, H + r.len) : -rnd(0, 12);
}
void fxMatrix32() {
  if (fxFresh)
    for (auto &r : code) r.reset(true);
  float dt = sdt();
  fill(0);
  static const uint32_t TAIL[3] = {0x041C08, 0x0C7020, 0x38FF68}, HEAD[3] = {0x1A4824, 0x80E090, 0xFFFFFF};
  for (int z = 0; z < 3; z++)  // far first, so near columns cover them
    for (auto &r : code) {
      if (r.z != z) continue;
      r.y += r.v * dt;
      if (r.y - r.len > H) r.reset(false);
      int hy = r.y;
      for (int k = 0; k < r.len; k++) {
        int y = hy - k;
        if (y < 0 || y >= H) continue;
        // Each cell is a "character" that flickers as it changes.
        float g = fwHash(r.x * 131 + y * 17 + ((int)(tsec * 7) + r.x) * 7919);
        float b = (1 - (float)k / r.len) * (z == 2 ? 0.75f + 0.25f * g : 0.5f + 0.5f * g);
        if (z == 2 && y % 4 == 3) b *= 0.45f;  // gaps between the big near characters
        uint32_t c = k == 0 ? HEAD[z] : scale(TAIL[z], 255 * b, 255 * b, 255 * b);
        mixPx(r.x, y, c, k == 0 ? 1 : min(1.0f, b * 1.6f));
        if (z == 2) mixPx(r.x + 1, y, k == 0 ? 0xC0FFD0 : scale(c, 190, 190, 190), k == 0 ? 1 : min(1.0f, b * 1.6f));
      }
    }
}

void fxMatrix() {
  if (S > 1) return fxMatrix32();
  static float acc;
  bool hi = S > 1;  // twice the rows: step twice as often with shorter fades
  for (int n = ticks(acc, 12 * S); n > 0; n--) {
    if (hi) fadeAll(175, 226, 175);
    else fadeAll(120, 200, 120);
    for (int x = 0; x < W; x++) {
      if (drops[x] >= 0) {
        setPx(x, drops[x] - 1, 0x00C828);
        setPx(x, drops[x], 0xB4FFB4);
        if (++drops[x] > H + 2) drops[x] = -1;
      } else if (random(100) < (hi ? 3 : 6)) {
        drops[x] = 0;
      }
    }
  }
}

void fxTwinkle() {
  static float acc;
  for (int n = ticks(acc, 20); n > 0; n--) {
    fadeAll(225, 225, 225);
    for (int k = 0; k < 2 * S * S - (S > 1 ? 2 : 0); k++) setPx(random(W), random(H), hsv(random(65536), 200));
  }
}

// ---- More helpers -----------------------------------------------------------
#define CLEAR 0xFFFFFFFF

inline uint16_t hueOf(float v) { return (uint16_t)(int32_t)v; }
inline uint32_t rgb(uint8_t r, uint8_t g, uint8_t b) { return (uint32_t)r << 16 | g << 8 | b; }
inline float rnd(float a, float b) { return a + (b - a) * (frand() / 4294967295.0f); }
// Repeatable pseudo-random 0..1 for fixed scenery.
float fwHash(uint32_t i) {
  i = (i ^ 61) ^ (i >> 16);
  i *= 9;
  i ^= i >> 4;
  i *= 0x27d4eb2d;
  i ^= i >> 15;
  return (i & 0xFFFF) / 65535.0f;
}
inline float pmod(float a, float m) {
  float r = fmodf(a, m);
  return r < 0 ? r + m : r;
}
inline float sdt() { return frameDt * cfg.speed / 50.0f; }  // speed-scaled seconds this frame

uint32_t lerpColor(uint32_t a, uint32_t b, float f) {
  f = constrain(f, 0.0f, 1.0f);
  int ar = a >> 16 & 0xFF, ag = a >> 8 & 0xFF, ab = a & 0xFF;
  return rgb(ar + ((int)(b >> 16 & 0xFF) - ar) * f, ag + ((int)(b >> 8 & 0xFF) - ag) * f,
             ab + ((int)(b & 0xFF) - ab) * f);
}

// Draws over the pixel, keeping the brighter value of each channel.
void addPx(int x, int y, uint32_t c) {
  if (x < 0 || y < 0 || x >= W || y >= H) return;
  uint32_t o = fb[y][x];
  fb[y][x] = max(o & 0xFF0000, c & 0xFF0000) | max(o & 0xFF00, c & 0xFF00) | max(o & 0xFF, c & 0xFF);
}

// Adds light to a pixel without going past full brightness.
void fbAdd(int x, int y, uint32_t c) {
  if (x < 0 || y < 0 || x >= W || y >= H) return;
  uint32_t o = fb[y][x];
  fb[y][x] = rgb(min(255, (int)(o >> 16 & 255) + (int)(c >> 16 & 255)), min(255, (int)(o >> 8 & 255) + (int)(c >> 8 & 255)),
                 min(255, (int)(o & 255) + (int)(c & 255)));
}
// Adds light at a sub-pixel position, shared over the four nearest pixels.
void addAA(float x, float y, uint32_t c) {
  int x0 = floorf(x), y0 = floorf(y);
  float fx = x - x0, fy = y - y0;
  uint8_t w[4] = {(uint8_t)((1 - fx) * (1 - fy) * 255), (uint8_t)(fx * (1 - fy) * 255), (uint8_t)((1 - fx) * fy * 255), (uint8_t)(fx * fy * 255)};
  for (int i = 0; i < 4; i++) fbAdd(x0 + (i & 1), y0 + (i >> 1), scale(c, w[i], w[i], w[i]));
}

// Drawing in 16ths, for effects that place things on a 16x16 grid: on a
// 32x32 canvas a pixel becomes a 2x2 block and a point stays one pixel.
inline void setPxU(int x, int y, uint32_t c) {
  int n = S;
  for (int j = 0; j < n; j++)
    for (int i = 0; i < n; i++) setPx(x * n + i, y * n + j, c);
}
inline void fbAddU(int x, int y, uint32_t c) {
  int n = S;
  for (int j = 0; j < n; j++)
    for (int i = 0; i < n; i++) fbAdd(x * n + i, y * n + j, c);
}
inline void addAAU(float x, float y, uint32_t c) { addAA(nx(x), nx(y), c); }


// Sprites are rows of characters; 'X' uses spriteInk, '.' is see-through.
uint32_t spriteInk, candle, eyeWhite, pupil;
uint32_t spritePal(char c) {
  switch (c) {
    case 'X': return spriteInk;
    case 'O': return 0xFF4800;
    case 'G': return 0x208000;
    case 'K': return candle;
    case 'W': return 0xA0B4FF;
    case 'B': return 0x000060;
    case 'M': return 0x100020;
    case 'E': return eyeWhite;
    case 'P': return pupil;
    default:  return CLEAR;
  }
}

void drawSprite(const char *const *rows, int n, int ox, int oy) {
  for (int y = 0; y < n; y++)
    for (int x = 0; rows[y][x]; x++) {
      uint32_t c = spritePal(rows[y][x]);
      if (c != CLEAR) setPx(ox + x, oy + y, c);
    }
}

// ---- Calm effects -----------------------------------------------------------
// Silk: wavy colour bands that slowly turn, with a glossy shine sweeping across.
// Instead of every hue (like Plasma) it uses one colour family at a time,
// moving on to the next family every 14 seconds or so.
void fxRainbow() {
  static const uint32_t THEMES[][4] = {
      {0xFF1040, 0xFF7000, 0xFFD020, 0xC00070},  // sunset: red, orange, gold, magenta
      {0x0030FF, 0x00B0FF, 0x30FFC0, 0x3000B0},  // ocean: blue, sky, aqua, indigo
      {0xFF3090, 0xFFA0C0, 0x9040FF, 0x40D0FF},  // candy: pink, blush, purple, ice blue
      {0x00E030, 0xB0FF00, 0x007850, 0x30FFA0},  // forest: green, lime, pine, mint
      {0xFF2000, 0xFF9000, 0xFFF080, 0x900000},  // ember: red, amber, pale gold, dark red
  };
  const int N = 5;
  float t = tsec, a = t * 0.13f, ca = fcos(a), sa = fsin(a);
  float ft = t / 14, fr = ft - floorf(ft), mix = fr < 0.75f ? 0 : (fr - 0.75f) * 4;
  int i0 = (int)floorf(ft) % N, i1 = (i0 + 1) % N;
  mix = mix * mix * (3 - 2 * mix);
  uint32_t pal[4];
  for (int k = 0; k < 4; k++) pal[k] = lerpColor(THEMES[i0][k], THEMES[i1][k], mix);
  float shine = pmod(t * 0.35f, 6) * 8 - 12;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float px = cx(x) - 7.5f, py = cx(y) - 7.5f;
      float u = px * ca + py * sa, v = -px * sa + py * ca;
      float w = u + 1.6f * fsin(v * 0.45f + t * 1.1f) + 0.6f * fsin(v * 0.9f - t * 0.7f);
      float p = pmod(w * 0.2f + t * 0.55f, 4);  // position in the 4-colour loop
      int k = (int)p;
      float f = p - k;
      f = f * f * (3 - 2 * f);
      uint32_t c = Adafruit_NeoPixel::gamma32(lerpColor(pal[k & 3], pal[(k + 1) & 3], f));
      float q = (px + py) * 0.7071f - shine, s = expf(-q * q * 0.45f);
      float rip = 0.5f + 0.5f * fsin(w * 0.8f - t * 2);
      uint8_t lv = min(255.0f, 185 + 45 * rip + s * 25);
      fb[y][x] = lerpColor(scale(c, lv, lv, lv), 0xFFFFFF, s * 0.5f);
    }
}

// Game of Life with glowing cells: births bloom in and deaths leave fading trails.
uint8_t lifeAge[MAXN][MAXN], lifeTone[MAXN][MAXN];
float lifeGlow[MAXN][MAXN];
uint16_t lifeGen, lifeHue, lifeStale, lifeLow;
uint32_t lifeHist[6];
void lifeSeed() {
  bool mirror = random(2);
  for (int x = 0; x < W; x++)
    for (int y = 0; y < H; y++) lifeAge[x][y] = random(100) < 33;
  if (mirror)  // a mirrored start grows into symmetric patterns
    for (int x = 0; x < W / 2; x++)
      for (int y = 0; y < H; y++) lifeAge[W - 1 - x][y] = lifeAge[x][y];
  lifeGen = lifeStale = lifeLow = 0;
  lifeHue = random(65536);
  memset(lifeHist, 0, sizeof(lifeHist));
}

void fxLife() {
  static float acc;
  if (fxFresh) memset(lifeGlow, 0, sizeof(lifeGlow));
  for (int n = ticks(acc, 6); n > 0; n--) {
    uint8_t next[MAXN][MAXN];
    int pop = 0;
    for (int x = 0; x < W; x++)
      for (int y = 0; y < H; y++) {
        int nb = 0;
        for (int dx = -1; dx <= 1; dx++)
          for (int dy = -1; dy <= 1; dy++)
            if ((dx || dy) && lifeAge[(x + dx + W) % W][(y + dy + H) % H]) nb++;
        bool alive = lifeAge[x][y], live = alive ? (nb == 2 || nb == 3) : nb == 3;
        next[x][y] = live ? min(255, lifeAge[x][y] + 1) : 0;
        pop += live;
      }
    memcpy(lifeAge, next, sizeof(lifeAge));
    // Spot still lifes and short loops (blinkers etc.) and start again.
    uint32_t h = 2166136261u;
    for (int x = 0; x < W; x++)
      for (int y = 0; y < H; y++) h = (h ^ (lifeAge[x][y] > 0)) * 16777619u;
    bool seen = false;
    for (int i = 0; i < 6; i++) seen |= lifeHist[i] == h;
    for (int i = 5; i > 0; i--) lifeHist[i] = lifeHist[i - 1];
    lifeHist[0] = h;
    lifeStale = seen ? lifeStale + 1 : 0;
    lifeLow = pop < 10 ? lifeLow + 1 : 0;
    if (lifeStale > 18 || lifeLow > 40 || pop < 3 || ++lifeGen > 500) lifeSeed();
  }
  float dt = sdt();
  uint16_t base = lifeHue + (uint16_t)(tsec * 800);
  for (int x = 0; x < W; x++)
    for (int y = 0; y < H; y++) {
      float &g = lifeGlow[x][y];
      uint8_t age = lifeAge[x][y];
      if (age) {
        g = min(1.0f, g + dt * 7);
        lifeTone[x][y] = min((int)age, 30);
      } else {
        g = max(0.0f, g - dt * 1.6f);
      }
      if (g <= 0) fb[y][x] = 0;
      else if (age) fb[y][x] = hsv(base + lifeTone[x][y] * 900, age < 2 ? 110 : 245, g * 255);
      else fb[y][x] = hsv(base + lifeTone[x][y] * 900 + 9000, 255, g * g * 150);
    }
}

// Northern lights: two folding curtains of rays over a starry sky and dark hills.
void fxAurora() {
  float t = tsec;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      uint32_t c = lerpColor(0x000002, 0x01030A, cx(y) / 15.0f), s = x * 31 + y * 7;
      if (cx(y) < 10.5f && fwHash(s) > 1 - 0.07f * SK * SK) {
        float tw = 0.5f + 0.5f * fsin(t * (1 + fwHash(s + 99) * 2) + fwHash(s + 7) * 6.28f);
        c = lerpColor(c, 0xFFFFFF, (0.08f + 0.18f * fwHash(s + 3)) * tw);
      }
      fb[y][x] = c;
    }
  for (int L = 0; L < 2; L++) {  // L = 1 is the fainter curtain further back
    float ph = L * 2.7f, base = L ? 5.5f : 8.8f, amp = L ? 0.7f : 1.0f;
    for (int x = 0; x < W; x++) {
      float X = cx(x);
      float edge = base + 1.8f * fsin(X * 0.28f + t * (L ? 0.28f : 0.35f) + ph) + 0.9f * fsin(X * 0.61f - t * 0.5f + ph * 2);
      float ray = 0.7f + 0.18f * fsin(X * 1.3f + t * 1.5f + ph) + 0.12f * fsin(X * 2.3f - t * 2.1f);
      float pulse = 0.6f + 0.4f * powf(0.5f + 0.5f * fsin(X * 0.35f - t * 1.2f + ph), 3);
      float len = 2.6f + 1.2f * fsin(X * 0.4f + t * 0.7f + ph);
      for (int y = 0; y < H; y++) {
        float d = edge - cx(y);  // height above the curtain's bright lower edge
        float v = (d >= 0 ? expf(-d / len) * (d < 1 ? 1.25f : 1) : expf(-d * d * 2.2f)) * ray * pulse * amp;
        if (v < 0.03f) continue;
        float up = constrain(d / 5.0f, 0.0f, 1.0f);
        uint32_t col = L ? lerpColor(0x10E0A0, 0x6020C0, up) : lerpColor(0x30FF60, 0xA02090, up * up);
        uint8_t k = 255 * min(1.0f, v * v * 1.2f);
        fbAdd(x, y, scale(col, k, k, k));
      }
    }
  }
  for (int x = 0; x < W; x++) {  // hills in silhouette
    float X = cx(x), hh = 13.2f + 1.1f * fsin(X * 0.5f + 1) + 0.5f * fsin(X * 1.3f);
    for (int y = 0; y < H; y++) {
      float cov = covAt(y, hh);
      if (cov > 0) fb[y][x] = lerpColor(fb[y][x], 0x000000, cov);
    }
  }
}

void fxLava() {
  float t = tsec * 0.6f, bx[5], by[5];
  for (int i = 0; i < 5; i++) {
    bx[i] = 7.5f + 5.5f * fsin(t * (0.3f + i * 0.13f) + i * 2.1f);
    by[i] = 7.5f + 6.5f * fsin(t * (0.23f + i * 0.17f) + i * 1.3f);
  }
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float f = 0;
      for (int i = 0; i < 5; i++) {
        float dx = cx(x) - bx[i], dy = cx(y) - by[i];
        f += 6.0f / (dx * dx + dy * dy + 1);
      }
      fb[y][x] = f < 1 ? lerpColor(0x08000C, 0x400010, f * f) : hsv(hueOf(min(f - 1, 2.0f) * 4500));
    }
}

// The sea from the side: two rolling wave layers with foam, and sunbeams, bubbles and sand below.
float oceanFoam[MAXN];
struct OBub { float x, y, v, ph; } obub[7];
void fxOcean() {
  float dt = sdt(), t = tsec;
  if (fxFresh) {
    for (auto &f : oceanFoam) f = 0;
    for (auto &b : obub) b.y = -9;
  }
  float front[MAXN];
  for (int x = 0; x < W; x++) {
    float X = cx(x);
    front[x] = 7.4f + 1.5f * fsin(X * 0.42f - t * 1.4f) + 0.7f * fsin(X * 0.85f + t * 0.8f) + 0.35f * fsin(X * 1.9f - t * 2.2f);
    oceanFoam[x] *= expf(-dt * 1.4f);
    if (front[x] < 6.2f) oceanFoam[x] = max(oceanFoam[x], (6.2f - front[x]) * 1.3f);
  }
  for (int x = 0; x < W; x++) {
    float X = cx(x), back = 5.3f + 0.8f * fsin(X * 0.55f - t * 1.1f + 1) + 0.4f * fsin(X * 1.2f + t * 0.9f), fr = front[x];
    for (int y = 0; y < H; y++) {
      float Y = cx(y);
      uint32_t c = lerpColor(0x000104, 0x030A1C, Y / 6.0f);  // sky
      c = lerpColor(c, 0x041A30, covAt(y, back));  // the wave behind
      float df = Y - fr;
      uint32_t water = lerpColor(0x0E6488, 0x010514, df / 6.0f);
      float beam = powf(0.5f + 0.5f * fsin(X * 0.7f + Y * 0.45f - t * 0.5f) * fsin(X * 0.31f - t * 0.23f + 1), 4);
      uint8_t bk = 255 * beam * expf(-max(0.0f, df) / 4.5f);
      water = lerpColor(water, 0x3A90A8, bk / 255.0f * 0.4f);
      if (Y > 14.5f) water = lerpColor(water, 0x1A1408, 0.6f + 0.25f * fsin(X * 1.3f + 2));  // sand
      c = lerpColor(c, water, covAt(y, fr));
      if (df > -1 && df < 1.2f) {  // a bright line along the surface, white where it foams
        float e = 1 - fabsf(df - 0.1f) / 1.1f;
        c = lerpColor(c, 0x2A88B0, e * 0.55f);
        c = lerpColor(c, 0xC8E4F0, min(1.0f, oceanFoam[x]) * e);
      }
      fb[y][x] = c;
    }
  }
  for (auto &b : obub) {  // bubbles rise and pop at the surface
    if (b.y < -5) {
      if (random(1000) < 30 * dt * 50) b = {rnd(1, 14), 15.5f, rnd(1.8f, 3.2f), rnd(0, 6.28f)};
      continue;
    }
    b.y -= b.v * dt;
    float bx = b.x + 0.4f * fsin(b.ph + t * 4);
    int ix = constrain((int)((bx + 0.5f) * S), 0, W - 1);
    if (b.y < front[ix] + 0.8f) {
      b.y = -9;
      continue;
    }
    addAA((bx + 0.5f) * S - 0.5f, (b.y + 0.5f) * S - 0.5f, S > 1 ? 0x4A8090 : 0x305868);
  }
}

void fxSunset() {
  float p = 0.5f - 0.5f * fcos(tsec * 0.12f);  // 0 = sun high, 1 = sun set
  uint32_t top = lerpColor(0x1050C0, 0x100030, p), horizon = lerpColor(0xFFD080, 0xFF2000, p);
  uint32_t sun = lerpColor(0xFFFFA0, 0xFF5000, p), sea = lerpColor(0x103060, 0x000818, p);
  float sunY = 2.5f + p * 12;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float X = cx(x), Y = cx(y);
      if (Y < 11.5f) {
        uint32_t c = lerpColor(top, horizon, Y / 11.0f);
        float dx = X - 7.5f, dy = Y - sunY, d = sqrtf(dx * dx + dy * dy);
        uint32_t glow = lerpColor(c, sun, (4.5f - d) / 4.5f * 0.5f);
        fb[y][x] = lerpColor(glow, sun, constrain((2.6f - d) * S + 0.5f, 0.0f, 1.0f));
      } else {
        bool shimmer = fabsf(X - 7.5f) < 3 - (Y - 12) * 0.4f && fsin(X * 3 + Y * 5 + tsec * 6) > -0.2f;
        fb[y][x] = shimmer && sunY < 12 ? lerpColor(sea, sun, 0.55f) : sea;
      }
    }
}

// fxBalloons lives in calm.h.

// ---- Lively effects ---------------------------------------------------------
// Warp flight: stars streak past, with a faint nebula and the odd hyperspace jump.
struct Star { float x, y, z; uint32_t tint; } stars[36];
float starClock;
void starSpawn(int i, float z) {  // by index: Arduino can't prototype Star&
  static const uint32_t TINTS[] = {0xFFFFFF, 0xC0D8FF, 0xFFE8C0, 0xA0C0FF, 0xFFFFFF};
  stars[i] = {rnd(-1, 1), rnd(-1, 1), z, TINTS[random(5)]};
}
void fxStars() {
  float dt = sdt();
  if (fxFresh) {
    for (int i = 0; i < 36; i++) starSpawn(i, rnd(0.1f, 1));
    starClock = 0;
  }
  starClock += dt;
  float ph = fmodf(starClock, 18), boost = ph > 14 ? fsin((ph - 14) / 4 * PI) : 0;
  float v = 0.35f + 0.12f * fsin(starClock * 0.4f) + 2.2f * boost * boost;
  float ox = 7.5f + 1.5f * fsin(starClock * 0.21f), oy = 7.5f + 1.2f * fsin(starClock * 0.17f + 1);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float X = cx(x), Y = cx(y);
      float n = fsin(X * 0.35f + starClock * 0.15f) + fsin(Y * 0.3f - starClock * 0.11f) + fsin((X - Y) * 0.22f + starClock * 0.07f);
      uint32_t c = n > 0.6f ? hsv(48000 + n * 4000, 220, (n - 0.6f) * 9) : 0;
      fb[y][x] = boost > 0 ? lerpColor(c, 0x000A20, boost * 0.8f) : c;
    }
  for (int i = 0; i < 36; i++) {
    Star &s = stars[i];
    s.z -= v * dt;
    if (s.z <= 0.04f) {
      starSpawn(i, 1);
      continue;
    }
    float hx = ox + s.x / s.z * 7, hy = oy + s.y / s.z * 7;
    if (hx < -1 || hx > PW || hy < -1 || hy > PW) {
      starSpawn(i, rnd(0.8f, 1));
      continue;
    }
    float tz = s.z + v * 0.06f + 0.005f, tx = ox + s.x / tz * 7, ty = oy + s.y / tz * 7;
    float b = powf(min(1.0f, (1 - s.z) * 1.2f), 2.2f);
    int steps = max(1, (int)ceilf(sqrtf((hx - tx) * (hx - tx) + (hy - ty) * (hy - ty)) * 2 * S));
    for (int j = 0; j <= steps; j++) {
      float f = (float)j / steps;
      uint8_t k = 255 * b * (0.25f + 0.75f * f) * (steps > 1 ? 0.7f : 1);
      addAA(nx(tx + (hx - tx) * f), nx(ty + (hy - ty) * f), scale(s.tint, k, k, k));
    }
  }
}


// ---- Fireworks: rockets with glowing trails over a sleeping town -----------
enum { SP_ROCKET, SP_STAR, SP_WILLOW, SP_CRACKLE, SP_EMBER };
struct Spark { float x, y, vx, vy, life, decay; uint16_t hue; uint8_t sat, kind; } sparks[128];
uint8_t fwTrail[MAXN][MAXN][3];  // glowing light that fades a little every frame
float fwNext, fwFlash, fwFlashX, fwFlashY;
uint32_t fwFlashC;
int fwVolley;

// Adds light at a sub-pixel position, shared over the four nearest pixels.
void fwAdd(float x, float y, uint32_t c) {  // x, y in 16ths
  x = nx(x), y = nx(y);
  int x0 = floorf(x), y0 = floorf(y);
  float fx = x - x0, fy = y - y0;
  float w[4] = {(1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy};
  int ch[3] = {(int)(c >> 16 & 255), (int)(c >> 8 & 255), (int)(c & 255)};
  for (int i = 0; i < 4; i++) {
    int px = x0 + (i & 1), py = y0 + (i >> 1);
    if (px < 0 || px >= W || py < 0 || py >= H) continue;
    uint8_t *p = fwTrail[py][px];
    float wi = w[i];
    for (int k = 0; k < 3; k++) p[k] = min(255, p[k] + (int)(ch[k] * wi));
  }
}
// A free slot in sparks[] (Arduino's prototype generator can't handle Spark* here).
int fwFree() {
  for (int i = 0; i < 128; i++)
    if (sparks[i].life <= 0) return i;
  return -1;
}
void fwLaunch() {
  int i = fwFree();
  if (i >= 0) sparks[i] = {rnd(3, 12), (float)PW, rnd(-1.2f, 1.2f), -rnd(13, 15.5f), 1, 0, (uint16_t)random(65536), 255, SP_ROCKET};
}
// Bursts: peony (filled ball), ring, golden willow, or two-colour; some crackle.
void fwBurst(float rx, float ry, float rvx, uint16_t rhue) {
  int type = random(100);
  bool ring = type >= 40 && type < 60, willow = type >= 60 && type < 80, twoTone = type >= 80;
  bool crackle = !willow && random(4) == 0;
  int n = ring ? 22 : willow ? 26 : 30;
  for (int i = 0; i < n; i++) {
    int k = fwFree();
    if (k < 0) break;
    Spark *s = &sparks[k];
    float a = ring ? i * 2 * PI / n : rnd(0, 2 * PI);
    float sp = ring ? 7.5f + rnd(-0.2f, 0.2f) : sqrtf(rnd(0.05f, 1)) * (willow ? 6 : 8.5f);
    uint16_t hue = rhue + random(-1500, 1500);
    uint8_t sat = 230, kind = crackle ? SP_CRACKLE : SP_STAR;
    float decay = rnd(0.7f, 0.95f);
    if (willow) hue = 7000 + random(-800, 800), sat = 170, kind = SP_WILLOW, decay = rnd(0.35f, 0.5f);
    if (twoTone && (i & 1)) hue += 32768;
    *s = {rx, ry, fcos(a) * sp + rvx * 0.3f, fsin(a) * sp - 0.5f, 1, decay, hue, sat, kind};
  }
  fwFlash = 1, fwFlashX = rx, fwFlashY = ry;
  fwFlashC = willow ? 0xFFC060 : hsv(rhue, 120, 255);
}

void fxFireworks() {
  float dt = sdt();
  if (fxFresh) {
    for (auto &s : sparks) s.life = 0;
    memset(fwTrail, 0, sizeof(fwTrail));
    fwNext = 0.3f, fwFlash = 0, fwVolley = 0;
  }
  // Trails fade at the same rate whatever the frame rate.
  uint16_t keep = 256 * powf(0.00002f, dt);
  for (auto &row : fwTrail)
    for (auto &p : row)
      for (auto &v : p) v = v * keep >> 8;
  // Launch rockets, with the odd quick-fire finale.
  fwNext -= dt;
  if (fwNext <= 0) {
    fwLaunch();
    if (fwVolley > 0) fwVolley--, fwNext = rnd(0.15f, 0.3f);
    else if (random(9) == 0) fwVolley = 4 + random(4), fwNext = 0.25f;
    else fwNext = rnd(0.7f, 1.8f);
  }
  for (auto &s : sparks) {
    if (s.life <= 0) continue;
    if (s.kind == SP_ROCKET) {
      s.vy += 9 * dt, s.x += s.vx * dt, s.y += s.vy * dt;
      fwAdd(s.x, s.y, 0xC08850);
      int e = random(4) == 0 ? fwFree() : -1;
      if (e >= 0) sparks[e] = {s.x + rnd(-0.3f, 0.3f), s.y + 0.5f, rnd(-0.6f, 0.6f), rnd(0.5f, 2), 1, 3.5f, 6000, 255, SP_EMBER};
      if (s.vy >= -1.5f) {  // top of the climb
        s.life = 0;
        fwBurst(s.x, s.y, s.vx, s.hue);
      }
      continue;
    }
    bool willow = s.kind == SP_WILLOW;
    float drag = willow ? 1.6f : 1.0f, grav = willow ? 4 : s.kind == SP_EMBER ? 6 : 5.5f;
    s.vx -= s.vx * drag * dt, s.vy -= s.vy * drag * dt, s.vy += grav * dt;
    s.x += s.vx * dt, s.y += s.vy * dt;
    s.life -= s.decay * dt;
    if (s.life <= 0 || s.y > PW + 1) {
      s.life = 0;
      continue;
    }
    float L = s.life;
    uint32_t c;
    if (s.kind == SP_EMBER) c = hsv(6000, 255, 90 * L);
    else if (willow) c = hsv(s.hue - (uint16_t)((1 - L) * 4000), s.sat, 220 * min(1.0f, L * 1.3f));
    else {
      c = hsv(s.hue, s.sat, 220 * min(1.0f, L * 1.6f));
      if (L > 0.92f) c = lerpColor(c, 0xFFFFFF, (L - 0.92f) / 0.08f);  // white-hot at first
      if (s.kind == SP_CRACKLE && L < 0.45f) c = random(3) ? 0 : 0xFFFFE0;  // glittering crackle
    }
    fwAdd(s.x, s.y, c);
  }
  // Night sky (lit up briefly by each burst), the glowing light, then the town.
  fwFlash = max(0.0f, fwFlash - dt * 5);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      uint32_t bg = lerpColor(0x000008, 0x060A1C, cx(y) / 15.0f);
      if (fwFlash > 0) {
        float dx = cx(x) - fwFlashX, dy = cx(y) - fwFlashY;
        float near = max(0.0f, 1 - sqrtf(dx * dx + dy * dy) / 5);
        bg = lerpColor(bg, fwFlashC, fwFlash * (0.04f + 0.35f * near * near));
      }
      uint8_t *p = fwTrail[y][x];
      fb[y][x] = rgb(min(255, (int)(bg >> 16 & 255) + p[0]), min(255, (int)(bg >> 8 & 255) + p[1]), min(255, (int)(bg & 255) + p[2]));
    }
  for (int i = 0; i < 9; i++) {
    uint8_t v = 16 + 14 * fsin(tsec * (1 + fwHash(i)) * 2 + i);
    addPx(fwHash(i * 7 + 1) * W, fwHash(i * 7 + 2) * 10 * S, v * 0x010101u);
  }
  for (int x = 0; x < W; x++) {
    int h = (1 + (int)(fwHash((int)(x * SK) / 2 + 300) * 3)) * S;
    for (int y = H - h; y < H; y++)
      fb[y][x] = (x + y) % 3 == 0 && fwHash(x * 16 + y) > 0.55f ? 0x281804 : 0x020206;
  }
}

// A stormy night: two layers of wind-blown rain, splashes and lightning.
struct Drop { float x, y, v; bool near; } rain[26];
struct Splash { float x, age; } splashes[10];
struct Droplet { float x, y, vx, vy, life; } droplets[16];
float boltTimer, boltAge;
int8_t boltX[MAXN], boltBranchY, boltBranchDir;
int splashNext, dropletNext;
void rainSpawn(int i, bool top) {  // by index: Arduino can't prototype Drop&
  Drop &d = rain[i];
  d.near = random(100) < 35;
  d.x = rnd(-4, 16), d.y = top ? rnd(-6, -1) : rnd(-6, 14);
  d.v = d.near ? rnd(15, 19) : rnd(8, 11);
}
float rainFlash() {
  float a = boltAge;
  if (a < 0.07f) return 1;
  if (a < 0.14f) return 0.15f;
  if (a < 0.24f) return 0.9f;
  return a < 1 ? 0.45f * (1 - (a - 0.24f) / 0.76f) : 0;
}
void fxRain() {
  float dt = sdt();
  if (fxFresh) {
    for (int i = 0; i < 26; i++) rainSpawn(i, false);
    for (auto &s : splashes) s.age = 9;
    for (auto &p : droplets) p.life = 0;
    boltTimer = rnd(4, 9), boltAge = 99;
  }
  float wind = 0.18f + 0.14f * fsin(tsec * 0.35f) + 0.06f * fsin(tsec * 1.3f);
  // Lightning: a jagged bolt with a side branch, and a double flash.
  boltTimer -= dt, boltAge += dt;
  if (boltTimer <= 0) {
    boltTimer = rnd(6, 14), boltAge = 0;
    int x = random(3, 13);
    for (int y = 0; y < H; y++) boltX[y] = x, x = constrain(x + (int)random(-1, 2), 1, 14);
    boltBranchY = random(4, 8), boltBranchDir = random(2) ? 1 : -1;
  }
  float flash = rainFlash();
  // Sky with drifting clouds, and a puddle along the bottom.
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      uint32_t c;
      float X = cx(x), Y = cx(y);
      if (Y > 13.5f) c = lerpColor(0x010103, 0x04060C, 0.5f + 0.5f * fsin(X * 1.3f + tsec * 2 + Y));
      else {
        c = lerpColor(0x000002, 0x020308, Y / 13.0f);
        if (Y < 4.5f) {
          float n = fsin(X * 0.6f + tsec * 0.4f) + fsin(X * 0.27f - tsec * 0.25f + Y);
          c = lerpColor(c, 0x0A0C14, max(0.0f, (n + 1) / 3) * (1 - Y / 5.0f));
        }
      }
      fb[y][x] = flash > 0 ? lerpColor(c, 0x707890, flash * (Y < 13.5f ? 0.6f : 0.35f)) : c;
    }
  // Rain: far drops are dim and slow and stop short, near ones hit the puddle.
  for (int i = 0; i < 26; i++) {
    Drop &d = rain[i];
    d.y += d.v * dt, d.x += d.v * wind * dt;
    if (d.x >= 17) d.x -= 21;
    if (d.y >= (d.near ? 14 : 12.5f)) {
      if (d.near && d.x >= 0 && d.x < PW) {
        splashes[splashNext++ % 10] = {d.x, 0};
        for (int j = 0; j < 2; j++) droplets[dropletNext++ % 16] = {d.x, 13.6f, rnd(-3, 3), -rnd(5, 8), 1};
      }
      rainSpawn(i, true);
      continue;
    }
    float len = d.near ? 2.6f : 1.4f;
    uint32_t col = lerpColor(d.near ? 0x4A6CA8 : 0x1A2440, 0xC0C8E0, flash * 0.6f);
    int n = 4 * S;
    for (int j = 0; j <= n; j++) {
      float f = j / (float)n;
      uint8_t k = 255 * (0.2f + 0.8f * f) * 0.45f;
      addAA(nx(d.x - wind * len * (1 - f)), nx(d.y - len * (1 - f)), scale(col, k, k, k));
    }
  }
  for (auto &s : splashes) {
    if (s.age > 0.45f) continue;
    s.age += dt;
    float rx = 0.6f + s.age * 5, k = max(0.0f, 1 - s.age / 0.45f);
    uint32_t c = scale(0x406090, k * 255, k * 255, k * 255);
    addAA(nx(s.x - rx), nx(14), c), addAA(nx(s.x + rx), nx(14), c);
    addAA(nx(s.x - rx * 0.7f), nx(15), c), addAA(nx(s.x + rx * 0.7f), nx(15), c);
    if (s.age < 0.08f) addAA(nx(s.x), nx(14), 0x8090C0);
  }
  for (auto &p : droplets) {
    if (p.life <= 0) continue;
    p.vy += 30 * dt, p.x += p.vx * dt, p.y += p.vy * dt, p.life -= dt * 2.5f;
    if (p.y > 15 || p.life <= 0) p.life = 0;
    else addAA(nx(p.x), nx(p.y), scale(0x6080B0, p.life * 255, p.life * 255, p.life * 255));
  }
  if (flash > 0.5f) {  // drawn as a thin line joining the bolt's points
    for (int y = 0; y < 14 * S; y++) {
      float u = y * SK, f = u - (int)u;
      fbAdd(nx(boltX[(int)u] + (boltX[min(13, (int)u + 1)] - boltX[(int)u]) * f) + 0.5f, y, 0xE0E0FF);
    }
    for (int i = 1; i <= 4 * S; i++)
      fbAdd(nx(boltX[boltBranchY] + boltBranchDir * i * SK) + 0.5f, nx(boltBranchY + i * SK) + 0.5f, 0x8080C0);
  }
}

// ---- Bounce: shiny balls bounce around a little room. They squash when they
// land, knock into each other, kick up sparks, cast shadows and reflect in the
// glossy floor ----------------------------------------------------------------
void gammaAll();
struct Ball { float x, y, vx, vy, r, squash, hit; uint32_t c; float hx[6], hy[6]; } balls[4];
struct BSpark { float x, y, vx, vy, life; uint32_t c; } bSparks[28];
void bSpray(float x, float y, uint32_t c, int n, float up, int side) {
  for (auto &s : bSparks) {
    if (s.life > 0) continue;
    float a = side < 0 ? rnd(-PI * 0.95f, -PI * 0.65f) : side > 0 ? rnd(-PI * 0.35f, -PI * 0.05f) : rnd(-PI * 0.95f, -PI * 0.05f);
    float v = rnd(3, 9) * up;
    s = {x, y, fcos(a) * v, fsin(a) * v, 1, c};
    if (--n <= 0) break;
  }
}
static void bBlend(int x, int y, uint32_t c, float a) {
  if (x < 0 || y < 0 || x >= W || y >= H || a <= 0) return;
  fb[y][x] = lerpColor(fb[y][x], c, a > 1 ? 1 : a);
}
static uint32_t bScale(uint32_t c, float k) {
  k = constrain(k, 0.0f, 1.0f);
  return scale(c, k * 255, k * 255, k * 255);
}
static inline float bClamp(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
void fxBounce() {
  const int FLOOR = 14;  // the first floor row
  static const uint32_t COL[4] = {0xFF3020, 0xFFC818, 0x20C8FF, 0xD040FF};
  static const float RAD[4] = {2.2f, 1.8f, 2.0f, 1.6f};
  if (fxFresh) {
    for (int i = 0; i < 4; i++) {
      Ball &b = balls[i];
      b.x = 2.5f + i * 3.6f, b.y = rnd(1, 6), b.vx = rnd(2.5f, 5.5f) * (i & 1 ? -1 : 1), b.vy = 0;
      b.r = RAD[i], b.squash = 0, b.hit = 0, b.c = COL[i];
      for (int k = 0; k < 6; k++) b.hx[k] = b.x, b.hy[k] = b.y;
    }
    for (auto &s : bSparks) s.life = 0;
  }
  float dt = min(sdt(), 0.05f);
  // Move the balls in small steps so fast ones don't pass through each other.
  for (int step = 0; step < 2; step++) {
    float h = dt / 2;
    for (auto &b : balls) {
      b.vy += 34 * h, b.x += b.vx * h, b.y += b.vy * h;
      if (b.x < b.r) b.x = b.r, b.vx = fabsf(b.vx), b.squash = max(b.squash, 0.3f);
      if (b.x > PW - b.r) b.x = PW - b.r, b.vx = -fabsf(b.vx), b.squash = max(b.squash, 0.3f);
      if (b.y < b.r - 1) b.y = b.r - 1, b.vy = fabsf(b.vy) * 0.7f;  // a soft ceiling keeps them in view
      if (b.y > FLOOR - b.r) {
        float hit = b.vy;
        b.y = FLOOR - b.r, b.vy = -b.vy * 0.84f;
        if (hit > 6) {
          b.squash = bClamp(hit / 22), b.hit = bClamp(hit / 20);
          bSpray(b.x - b.r * 0.9f, FLOOR - 0.5f, b.c, 1 + (int)(hit / 10), 0.5f + hit / 40, -1);
          bSpray(b.x + b.r * 0.9f, FLOOR - 0.5f, b.c, 1 + (int)(hit / 10), 0.5f + hit / 40, 1);
        }
        if (fabsf(b.vy) < 10) b.vy = -rnd(17, 24);  // keep them bouncing, to different heights
        b.vx = constrain(b.vx + rnd(-1.2f, 1.2f), -7.0f, 7.0f);
        if (fabsf(b.vx) < 1.5f) b.vx = b.vx < 0 ? -1.5f : 1.5f;
      }
    }
    // Balls knock into each other.
    for (int i = 0; i < 4; i++)
      for (int j = i + 1; j < 4; j++) {
        Ball &a = balls[i], &b = balls[j];
        float dx = b.x - a.x, dy = b.y - a.y, d = sqrtf(dx * dx + dy * dy), md = a.r + b.r;
        if (d >= md || d < 0.001f) continue;
        float nx = dx / d, ny = dy / d, ma = a.r * a.r, mb = b.r * b.r;
        float push = (md - d) / (ma + mb);
        a.x -= nx * push * mb, a.y -= ny * push * mb, b.x += nx * push * ma, b.y += ny * push * ma;
        float rel = (a.vx - b.vx) * nx + (a.vy - b.vy) * ny;
        if (rel <= 0) continue;
        float imp = 1.9f * rel / (ma + mb);
        a.vx -= imp * mb * nx, a.vy -= imp * mb * ny, b.vx += imp * ma * nx, b.vy += imp * ma * ny;
        if (rel > 4) {
          a.squash = max(a.squash, 0.35f), b.squash = max(b.squash, 0.35f);
          bSpray(a.x + nx * a.r, a.y + ny * a.r, lerpColor(a.c, b.c, 0.5f), 3, 0.5f, 0);
        }
      }
  }
  // Safety: if a ball's numbers ever go bad, put it back in play.
  for (auto &b : balls) {
    if (!isfinite(b.x) || !isfinite(b.y) || !isfinite(b.vx) || !isfinite(b.vy)) b.x = 8, b.y = 4, b.vx = 3, b.vy = 0;
    b.x = constrain(b.x, b.r, PW - b.r), b.y = constrain(b.y, -4.0f, FLOOR - b.r);
    b.vx = constrain(b.vx, -30.0f, 30.0f), b.vy = constrain(b.vy, -40.0f, 40.0f);
  }
  // Remember where each ball has been, for its trail.
  static float histT = 0;
  histT += dt;
  if (histT > 0.025f) {
    histT = 0;
    for (auto &b : balls) {
      for (int k = 5; k > 0; k--) b.hx[k] = b.hx[k - 1], b.hy[k] = b.hy[k - 1];
      b.hx[0] = b.x, b.hy[0] = b.y;
    }
  }

  // The room: a dim back wall lit softly from above, and a glossy floor.
  auto wall = [](int x, int y) {
    float ex = (cx(x) - 7.5f) * 0.7f, ey = cx(y) + 2.0f;
    float k = bClamp(1 - sqrtf(ex * ex + ey * ey) / 15);
    return lerpColor(0x161236, 0x54448A, k);
  };
  const int FL = FLOOR * S;  // the first floor row on the canvas
  for (int y = 0; y < FL; y++)
    for (int x = 0; x < W; x++) fb[y][x] = wall(x, y);
  // Faint trails behind fast balls.
  for (auto &b : balls) {
    float sp = sqrtf(b.vx * b.vx + b.vy * b.vy);
    if (sp < 8) continue;
    for (int k = 1; k < 6; k++) {
      float a = (1 - k / 6.0f) * 0.3f * bClamp((sp - 8) / 10);
      int tx = floorf(b.hx[k]) * S - S, ty = floorf(b.hy[k]) * S - S, n = 2 * S;
      for (int e = 0; e < n * n; e++) bBlend(tx + e % n, ty + e / n, b.c, a);
    }
  }
  // Sparks from the landings and knocks.
  for (auto &s : bSparks) {
    if (s.life <= 0) continue;
    s.vy += 30 * dt, s.x += s.vx * dt, s.y += s.vy * dt, s.life -= dt * 1.8f;
    if (s.y > FLOOR - 0.2f && s.vy > 0) s.y = FLOOR - 0.2f, s.vy *= -0.4f, s.vx *= 0.7f;
    if (!isfinite(s.x) || !isfinite(s.y) || s.x < -2 || s.x > PW + 2) s.life = 0;
    if (s.life > 0) addAA(s.x * S - 0.5f, s.y * S - 0.5f, bScale(lerpColor(s.c, 0xFFFFFF, 0.35f), s.life * 0.8f));
  }
  // The balls: shaded spheres lit from the top left, with a bright highlight.
  for (auto &b : balls) {
    b.squash = max(0.0f, b.squash - dt * 4.5f);
    float s = b.squash * 0.45f, rx = b.r * (1 + s), ry = b.r * (1 - s);
    float cy = b.y + (b.y > FLOOR - b.r - 0.3f ? b.r - ry : 0);  // squash down onto the floor
    int y0 = max(0, (int)floorf((cy - ry - 1) * S)), y1 = min(H - 1, (int)((cy + ry + 1) * S));
    int x0 = max(0, (int)floorf((b.x - rx - 1) * S)), x1 = min(W - 1, (int)((b.x + rx + 1) * S));
    for (int y = y0; y <= y1; y++)
      for (int x = x0; x <= x1; x++) {
        float dx = ((x + 0.5f) * SK - b.x) / rx, dy = ((y + 0.5f) * SK - cy) / ry, d = sqrtf(dx * dx + dy * dy);
        float cov = bClamp((1 - d) * min(rx, ry) * S + 0.5f);
        if (cov <= 0) continue;
        float nz = sqrtf(max(0.0f, 1 - min(1.0f, d * d)));
        float diff = max(0.0f, -0.48f * dx - 0.62f * dy + 0.62f * nz);
        float spec = powf(max(0.0f, -0.4f * dx - 0.5f * dy + 0.77f * nz), 14);
        uint32_t c = lerpColor(bScale(b.c, 0.22f + 0.95f * diff), 0xFFFFFF, spec * 0.9f);
        c = lerpColor(c, 0xFFFFFF, b.hit * 0.25f);
        bBlend(x, y, c, cov);
      }
    b.hit = max(0.0f, b.hit - dt * 3);
  }
  // The floor: a polished surface that mirrors the balls, with soft shadows.
  for (int y = FL; y < H; y++)
    for (int x = 0; x < W; x++) {
      float k = (1 - (y - FL) * SK * 0.35f) * bClamp(1 - fabsf(cx(x) - 7.5f) / 11);
      fb[y][x] = lerpColor(0x2A2040, 0x6A5888, k);
      int my = 2 * FL - 1 - y;  // the row it mirrors
      uint32_t m = fb[my][x], w = wall(x, my);
      int dr = max(0, (int)(m >> 16 & 255) - (int)(w >> 16 & 255)), dg = max(0, (int)(m >> 8 & 255) - (int)(w >> 8 & 255)),
          db = max(0, (int)(m & 255) - (int)(w & 255));
      float rk = y < FL + S ? 0.45f : 0.22f;
      fbAdd(x, y, rgb(dr * rk, dg * rk, db * rk));
    }
  // A soft pool of coloured light where a ball has just landed.
  for (auto &b : balls)
    if (b.hit > 0)
      for (int y = FL; y < H; y++)
        for (int x = 0; x < W; x++) {
          float g = b.hit * bClamp(1 - fabsf((x + 0.5f) * SK - b.x) / (b.r + 2.5f)) * (y < FL + S ? 0.55f : 0.3f);
          if (g > 0) bBlend(x, y, lerpColor(b.c, 0xFFFFFF, 0.2f), g);
        }
  for (auto &b : balls) {
    float lift = bClamp((FLOOR - b.r - b.y) / 11), w = b.r * (1.3f - lift * 0.5f), a = 0.6f * (1 - lift * 0.8f);
    for (int x = max(0, (int)floorf((b.x - w - 1) * S)); x <= min(W - 1, (int)((b.x + w + 1) * S)); x++)
      for (int y = FL; y < FL + S; y++)
        bBlend(x, y, 0x000000, a * bClamp((w - fabsf((x + 0.5f) * SK - b.x)) * S + 0.5f));
  }
  gammaAll();
}

void fxSpiral() {
  float t = tsec;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float dx = cx(x) - 7.5f, dy = cx(y) - 7.5f, d = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx);
      float v = 0.5f + 0.5f * fsin(3 * a + d * 0.9f - t * 3);
      fb[y][x] = hsv(hueOf(a * 10430 + d * 3000 - t * 6000), 255, v * 255);
    }
}

// Raindrops on a pond: overlapping wave rings on a shaded water surface.
struct Ripple { float x, y, age, amp; } ripples[8];
float rippleNext;
void fxRipples() {
  float dt = sdt();
  if (fxFresh) {
    for (auto &r : ripples) r.age = 99;
    rippleNext = 0;
  }
  rippleNext -= dt;
  if (rippleNext <= 0) {
    int old = 0;
    for (int i = 1; i < 8; i++)
      if (ripples[i].age > ripples[old].age) old = i;
    ripples[old] = {rnd(1, 14), rnd(1, 14), 0, rnd(0.7f, 1.2f)};
    rippleNext = rnd(0.25f, 1.3f);
  }
  // Water height: each drop sends out a short train of waves that fades.
  static float h[MAXN + 2][MAXN + 2];
  for (int y = -1; y <= H; y++)
    for (int x = -1; x <= W; x++) {
      float sum = 0;
      for (auto &r : ripples) {
        if (r.age > 6) continue;
        float dx = cx(x) - r.x, dy = cx(y) - r.y, d = sqrtf(dx * dx + dy * dy), u = d - 5 * r.age;
        if (u > 1.5f || u < -7) continue;
        float e = expf(-(u + 1.5f) * (u + 1.5f) / 5);
        sum += r.amp * e * fcos(u * 2) * expf(-r.age * 0.7f) / (1 + d * 0.15f);
      }
      h[y + 1][x + 1] = sum;
    }
  for (auto &r : ripples) r.age += dt;
  // Shade by height and slope (light from the top-left), with glints.
  float hueBase = 34000 + 5000 * fsin(tsec * 0.05f);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      float hc = h[y + 1][x + 1], slope = (h[y][x] - h[y + 2][x + 2]) * S;
      float shade = constrain(0.35f + hc * 0.35f + slope * 0.5f, 0.0f, 1.0f);
      uint32_t c = hsv(hueBase + hc * 3000, 230, 25 + shade * 150);
      float spec = slope - 0.35f;
      if (spec > 0) c = lerpColor(c, 0xFFFFFF, min(1.0f, spec * 1.5f));
      fb[y][x] = c;
    }
  for (auto &r : ripples)
    if (r.age < 0.18f) {
      float k = 1 - r.age / 0.18f;
      addAA(nx(r.x), nx(r.y), scale(0xFFFFFF, k * 255, k * 255, k * 255));
    }
}

// A snake that plays itself: heads for the food, avoiding walls and its body.
int8_t snakeX[256], snakeY[256];
int snakeLen, foodX, foodY, snakeDir, snakeDead;
bool snakeHits(int x, int y) {
  if (x < 0 || y < 0 || x >= W || y >= H) return true;
  for (int i = 0; i < snakeLen - 1; i++)  // the tail moves away, so skip it
    if (snakeX[i] == x && snakeY[i] == y) return true;
  return false;
}

void placeFood() {
  do {
    foodX = random(W);
    foodY = random(H);
  } while (snakeHits(foodX, foodY));
}

void snakeReset() {
  snakeLen = 3;
  for (int i = 0; i < snakeLen; i++) snakeX[i] = 7 - i, snakeY[i] = 8;
  snakeDir = 0;
  snakeDead = 0;
  placeFood();
}

void fxSnake() {
  static const int DX[4] = {1, 0, -1, 0}, DY[4] = {0, 1, 0, -1};
  static float acc;
  if (fxFresh) snakeReset();
  for (int n = ticks(acc, 10); n > 0; n--) {
    if (snakeDead) {
      if (--snakeDead == 0) snakeReset();
      continue;
    }
    int best = -1;
    float bestScore = 1e9;
    for (int d = 0; d < 4; d++) {
      if (d == (snakeDir + 2) % 4) continue;
      int nx = snakeX[0] + DX[d], ny = snakeY[0] + DY[d];
      if (snakeHits(nx, ny)) continue;
      int free = 0;
      for (int k = 0; k < 4; k++) free += !snakeHits(nx + DX[k], ny + DY[k]);
      float score = abs(nx - foodX) + abs(ny - foodY) + (free <= 1 ? 50 : 0) + rnd(0, 0.5f);
      if (score < bestScore) bestScore = score, best = d;
    }
    if (best < 0 || snakeLen > 80) {
      snakeDead = 15;  // flash, then start over
      continue;
    }
    snakeDir = best;
    int nx = snakeX[0] + DX[best], ny = snakeY[0] + DY[best];
    bool grow = nx == foodX && ny == foodY;
    for (int i = snakeLen - (grow ? 0 : 1); i > 0; i--) snakeX[i] = snakeX[i - 1], snakeY[i] = snakeY[i - 1];
    snakeX[0] = nx;
    snakeY[0] = ny;
    if (grow) {
      snakeLen++;
      placeFood();
    }
  }
  fill(0);
  uint8_t pulse = 150 + 100 * fsin(tsec * 8);
  setPx(foodX, foodY, rgb(pulse, 0, 0));
  for (int i = snakeLen - 1; i >= 0; i--) {
    uint32_t c = i == 0 ? 0xC0FFC0 : hsv(hueOf(21000 + i * 400), 255, max(80, 255 - i * 3));
    if (snakeDead) c = snakeDead & 2 ? 0xFF0000 : 0x200000;
    setPx(snakeX[i], snakeY[i], c);
  }
}

struct Flake { float x, y, v; } flakes[48];
uint8_t snowPile[MAXN];
void softGlow(float gx, float gy, float r, uint32_t c, float k);
// The four-panel Snow: a three-tier tree with garland lights and a glowing
// star, finer snow (some flakes near and big, most far and small), and a
// soft drift that builds up and melts away.
void fxSnow32() {
  static bool melting;
  if (fxFresh) {
    for (int i = 0; i < 48; i++) flakes[i] = {rnd(0, W - 0.01f), rnd(-H, 0), i % 4 == 0 ? rnd(7, 10) : rnd(3, 6)};
    memset(snowPile, 0, sizeof(snowPile));
    melting = false;
  }
  for (int y = 0; y < H; y++) {
    uint32_t c = lerpColor(0x000006, 0x040A20, y / (float)H);
    for (int x = 0; x < W; x++) fb[y][x] = c;
  }
  const float TX = 16;
  for (int k = 0; k < 3; k++) {
    int top = 4 + 6 * k, bot = top + 10;
    float wid = 5 + k * 3.5f;
    for (int y = top; y <= bot; y++) {
      float f = (y - top) / (float)(bot - top);
      for (int x = 0; x < W; x++) {
        float u = x + 0.5f - TX, hw = f * wid + 0.6f;
        if (fabsf(u) > hw + 0.5f) continue;
        if (y >= bot - 1 && y > bot - 0.2f - 1.2f * fabsf(fsin(u * 0.9f))) continue;  // a scalloped hem
        float cov = constrain(hw + 0.5f - fabsf(u), 0.0f, 1.0f);
        float sh = 0.5f + 0.35f * (u / hw) * 0.6f - 0.25f * f + 0.25f * ((x * 7 + y * 13) % 5 == 0);
        uint32_t c = lerpColor(0x02300A, 0x1A8A30, constrain(sh, 0.0f, 1.0f));
        fb[y][x] = lerpColor(fb[y][x], c, cov);
      }
    }
    // A garland of lights draped across this tier.
    for (int i = 0; i < 6 + 2 * k; i++) {
      float f = (i + 0.5f) / (6 + 2 * k), u = (f * 2 - 1) * wid * 0.85f;
      int lx = roundf(TX - 0.5f + u), ly = top + 7 + (int)roundf(1.6f * (1 - fabsf(f * 2 - 1)) - 1.2f * (u / wid));
      float tw = 0.55f + 0.45f * fsin(tsec * 3 + i * 1.9f + k * 2.3f);
      uint32_t lc = hsv(hueOf((i * 3 + k) % 5 * 13107 + 2000), 220, 255);
      addPx(lx, ly, scale(lc, 255 * tw, 255 * tw, 255 * tw));
      fbAdd(lx + 1, ly, scale(lc, 50 * tw, 50 * tw, 50 * tw)), fbAdd(lx - 1, ly, scale(lc, 50 * tw, 50 * tw, 50 * tw));
    }
  }
  for (int y = 25; y < 29; y++)
    for (int x = 14; x < 18; x++) fb[y][x] = x == 14 ? 0x2A1000 : 0x502008;
  // The star on top, with a soft twinkling glow.
  float st = 0.75f + 0.25f * fsin(tsec * 3);
  softGlow(7.75f, 1.75f, 3.2f, 0x806000, st);
  static const char *const STAR[] = {"..X..", "XXXXX", ".XXX.", "X...X"};
  for (int r = 0; r < 4; r++)
    for (int c = 0; c < 5; c++)
      if (STAR[r][c] == 'X') fb[1 + r][14 + c] = rgb(255 * st, 210 * st, 40 * st);
  // The drift builds up, then melts away.
  int total = 0;
  for (int x = 0; x < W; x++) total += snowPile[x];
  if (total > W * 5) melting = true;
  if (melting && rnd(0, 1) < sdt() * 30) {
    int x = random(W);
    if (snowPile[x]) snowPile[x]--;
  }
  if (melting && total == 0) melting = false;
  for (int x = 0; x < W; x++) {
    float h = (snowPile[max(0, x - 1)] + 2 * snowPile[x] + snowPile[min(W - 1, x + 1)]) / 4.0f;
    for (int k = 0; k < (int)ceilf(h); k++) {
      float cov = min(1.0f, h - k);
      fb[H - 1 - k][x] = lerpColor(fb[H - 1 - k][x], k + 1 >= h ? 0xE0E4F4 : 0xA8AEC8, cov);
    }
  }
  for (int i = 0; i < 48; i++) {
    Flake &f = flakes[i];
    bool big = f.v > 6.5f;
    f.y += f.v * sdt();
    f.x = fmodf(f.x + fsin(tsec * (big ? 1.6f : 2) + i) * sdt() * (big ? 2.4f : 1.4f) + W, W);
    int fx = f.x;
    if (f.y >= H - 1 - snowPile[fx]) {
      if (!melting && snowPile[fx] < 8) {
        snowPile[fx]++;
        if (big) snowPile[(fx + 1) % W] = min(8, snowPile[(fx + 1) % W] + 1);
      }
      f = {rnd(0, W - 0.01f), rnd(-6, 0), big ? rnd(7, 10) : rnd(3, 6)};
    } else if (f.y >= 0) {
      if (big) addAA(f.x - 0.5f, f.y - 0.5f, 0xF0F0FF), addAA(f.x + 0.5f, f.y - 0.5f, 0x303040), addAA(f.x - 0.5f, f.y + 0.5f, 0x303040);
      else addPx(fx, f.y, 0x9090A8);
    }
  }
}

void fxSnow() {
  if (S > 1) return fxSnow32();
  static bool melting;
  if (fxFresh) {
    for (auto &f : flakes) f = {rnd(0, W - 0.01f), rnd(-16, 0), rnd(2, 4)};
    memset(snowPile, 0, sizeof(snowPile));
    melting = false;
  }
  fill(0);
  // Tree with a star and twinkling lights.
  for (int y = 2; y <= 12; y++)
    for (int x = 0; x < W; x++)
      if (fabsf(x - 7.5f) <= (y - 2) * 0.5f + 0.5f) {
        if ((x * 7 + y * 3) % 5 == 0)
          setPx(x, y, hsv(hueOf(x * 9000 + y * 5000 + tsec * 2000), 200, 128 + 127 * fsin(tsec * 4 + x * 1.7f + y * 2.3f)));
        else
          setPx(x, y, 0x005010);
      }
  setPx(7, 13, 0x401800); setPx(8, 13, 0x401800);
  setPx(7, 14, 0x401800); setPx(8, 14, 0x401800);
  uint8_t star = 180 + 75 * fsin(tsec * 3);
  setPx(7, 1, rgb(star, star * 0.8f, 0)); setPx(8, 1, rgb(star, star * 0.8f, 0));
  // Snow piling up, then melting away.
  int total = 0;
  for (int x = 0; x < W; x++) total += snowPile[x];
  if (total > W * 3) melting = true;
  if (melting && rnd(0, 1) < sdt() * 8) {
    int x = random(W);
    if (snowPile[x]) snowPile[x]--;
  }
  if (melting && total == 0) melting = false;
  for (int x = 0; x < W; x++)
    for (int k = 0; k < snowPile[x]; k++) setPx(x, H - 1 - k, 0xA0A0B0);
  for (int i = 0; i < 24; i++) {
    Flake &f = flakes[i];
    f.y += f.v * sdt();
    f.x = fmodf(f.x + fsin(tsec * 2 + i) * sdt() * 0.8f + W, W);
    int fx = f.x;
    if (f.y >= H - 1 - snowPile[fx]) {
      if (!melting && snowPile[fx] < 4) snowPile[fx]++;
      f = {rnd(0, W - 0.01f), rnd(-4, 0), rnd(2, 4)};
    } else if (f.y >= 0) {
      setPx(fx, f.y, 0xD0D0E0);
    }
  }
}

const char *const CHASE_GHOST[2][7] = {
  {"..XXX..", ".XXXXX.", "XEPXEPX", "XXXXXXX", "XXXXXXX", "XXXXXXX", "X.X.X.X"},
  {"..XXX..", ".XXXXX.", "XEPXEPX", "XXXXXXX", "XXXXXXX", "XXXXXXX", ".X.X.X."},
};

void drawChomper(float cx, int dir) {
  float mouth = 0.1f + 0.7f * fabsf(fsin(tsec * 9));
  for (int y = 4; y < 12; y++)
    for (int x = (int)cx - 4; x <= (int)cx + 4; x++) {
      float dx = x - cx, dy = y - 7.5f;
      if (dx * dx + dy * dy > 14 || fabsf(atan2f(dy, dx * dir)) < mouth) continue;
      setPx(x, y, 0xFFD800);
    }
}

// A chomper runs right with a ghost behind it, then chases a scared ghost back.
void fxChase() {
  const float L = 44;
  float pos = fmodf(tsec * 7, 2 * L);
  int frame = (int)(tsec * 6) % 2;
  fill(0);
  if (pos < L) {
    float cx = pos - 6;
    for (int x = 1; x < W; x += 3)
      if (x > cx + 1) setPx(x, 7, 0x806040), setPx(x, 8, 0x806040);
    drawChomper(cx, 1);
    spriteInk = 0xFF0000, eyeWhite = 0xFFFFFF, pupil = 0x2020FF;
    drawSprite(CHASE_GHOST[frame], 7, (int)cx - 14, 4);
  } else {
    float gx = W + 2 - (pos - L);
    spriteInk = 0x2030FF, eyeWhite = pupil = 0xFFC0C0;
    drawSprite(CHASE_GHOST[frame], 7, (int)gx, 4);
    drawChomper(gx + 15, -1);
  }
}

// ---- Clouds: soft, puffy clouds drifting across a slowly changing sky -----
// Each cloud is a few overlapping puffs; far clouds are smaller, fainter and
// slower than near ones, which gives a gentle sense of depth.
struct Cloud { float x, y, s, v, a, px[4], py[4], pr[4]; };
Cloud clouds[5];  // 0-2 far, 3-4 near
float cloudSky = 0;

void cloudNew(int i, bool anywhere) {
  Cloud &c = clouds[i];
  bool nearLayer = i >= 3;
  c.s = nearLayer ? rnd(0.8f, 1.0f) : rnd(0.5f, 0.65f);
  c.v = nearLayer ? rnd(0.7f, 1.0f) : rnd(0.3f, 0.45f);
  c.a = nearLayer ? 0.95f : 0.7f;
  c.y = nearLayer ? rnd(6, 12) : rnd(1.5f, 8);
  c.x = anywhere ? (i % 3) * 6.5f + rnd(-2, 2) - 2 : -6 * c.s - rnd(0, 10);
  for (int k = 0; k < 4; k++) {
    c.px[k] = ((k - 1.5f) * 2.2f + rnd(-0.5f, 0.5f)) * c.s;
    c.py[k] = (rnd(-0.4f, 0.3f) - (k == 1 || k == 2 ? 1.1f : 0)) * c.s;
    c.pr[k] = (k == 1 || k == 2 ? rnd(2.1f, 2.7f) : rnd(1.5f, 2)) * c.s;
  }
}

void fxClouds() {
  // Sky moods, each with its own cloud lighting and sun: top, horizon,
  // sunlit cloud, cloud shadow, sun.
  static const uint32_t SKY[][5] = {
      {0x0838B0, 0x58A8F0, 0xFFFFFF, 0x7890B8, 0xFFF4C0},  // clear day
      {0x203888, 0xF0A050, 0xFFE0A8, 0x7A5878, 0xFFC060},  // golden hour
      {0x241450, 0xE07090, 0xFFC0D0, 0x5A3C70, 0xFF9070},  // pink dusk
      {0x2858B8, 0xD0C0E0, 0xFFF8F0, 0x8888B0, 0xFFF0D0},  // soft morning
  };
  const int MOODS = 4;
  float dt = sdt();
  if (fxFresh) {
    for (int i = 0; i < 5; i++) cloudNew(i, true);
    cloudSky = esp_random() % MOODS;
  }
  // Each mood holds for a while, then melts into the next.
  cloudSky = fmodf(cloudSky + dt / 24, MOODS);
  int m0 = (int)cloudSky, m1 = (m0 + 1) % MOODS;
  float f = constrain((cloudSky - m0 - 0.7f) / 0.3f, 0.0f, 1.0f);
  f = f * f * (3 - 2 * f);
  uint32_t mood[5];
  for (int k = 0; k < 5; k++) mood[k] = lerpColor(SKY[m0][k], SKY[m1][k], f);

  for (int y = 0; y < H; y++) {
    uint32_t c = lerpColor(mood[0], mood[1], cx(y) / 15.0f);
    for (int x = 0; x < W; x++) fb[y][x] = c;
  }
  // A soft sun with a glow, behind the clouds.
  for (int y = 0; y < 9 * S; y++)
    for (int x = 7 * S; x < W; x++) {
      float d = sqrtf((cx(x) - 12.0f) * (cx(x) - 12.0f) + (cx(y) - 3.5f) * (cx(y) - 3.5f));
      if (d < 5) fb[y][x] = lerpColor(fb[y][x], mood[4], 0.45f * (1 - (d - 1.6f) / 3.4f));
      fb[y][x] = lerpColor(fb[y][x], mood[4], constrain((1.6f - d) * S + 0.5f, 0.0f, 1.0f));
    }

  for (int i = 0; i < 5; i++) {
    Cloud &c = clouds[i];
    c.x += c.v * dt;
    if (c.x - 6 * c.s > PW) cloudNew(i, false);
    float cy = c.y + 0.25f * fsin(tsec * 0.4f + i * 1.7f);
    int x0 = max(0, (int)((c.x - 6 * c.s) * S)), x1 = min(W - 1, (int)((c.x + 6 * c.s + 1) * S));
    int y0 = max(0, (int)((cy - 4 * c.s) * S)), y1 = min(H - 1, (int)((cy + 3 * c.s + 1) * S));
    for (int y = y0; y <= y1; y++)
      for (int x = x0; x <= x1; x++) {
        float d = 0, X = cx(x), Y = cx(y);
        for (int k = 0; k < 4; k++) {
          float dx = X - (c.x + c.px[k]), dy = (Y - (cy + c.py[k])) * 1.25f;
          d = max(d, 1 - sqrtf(dx * dx + dy * dy) / c.pr[k]);
        }
        if (d <= 0) continue;
        float al = min(1.0f, d * 2.4f * (S > 1 ? 0.8f : 1));
        al = al * al * (3 - 2 * al) * c.a;
        // Lit from above: bright tops, shadowed undersides.
        float h = constrain((Y - (cy - 2.6f * c.s)) / (4.2f * c.s), 0.0f, 1.0f);
        uint32_t col = lerpColor(mood[2], mood[3], h * h);
        if (i < 3) col = lerpColor(col, mood[1], 0.3f);  // far clouds fade into the haze
        fb[y][x] = lerpColor(fb[y][x], col, al);
      }
  }
  // Gamma for deeper, richer sky colours on the LEDs.
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) fb[y][x] = Adafruit_NeoPixel::gamma32(fb[y][x]);
}

#include "stories.h"
#include "calm.h"
#include "clock.h"

// Starts a transition away from whatever is on the LEDs now.
#define TRANS_STYLES 7
void startTransition(uint32_t now) {
  memcpy(prevFb, shownFb, sizeof(shownFb));  // includes any transition still in progress
  transAt = now ? now : 1;
  uint8_t st = esp_random() % (TRANS_STYLES - 1);
  transStyle = st >= transStyle ? st + 1 : st;  // never the same one twice running
  transDir = esp_random() % 4;
  for (int y = 0; y < ON; y++)
    for (int x = 0; x < ON; x++) transN[y][x] = esp_random() & 0xFF;
}

// Mixes the old frame (prevFb) with the new one (in shownFb) at progress tp
// (0..1), writing the result back into shownFb.
void applyTransition(float tp) {
  memcpy(transTmp, shownFb, sizeof(shownFb));
  const int N = ON;
  const float m = (N - 1) / 2.0f;
  float e = tp * tp * (3 - 2 * tp);  // eased
  auto oldAt = [&](int x, int y) -> uint32_t { return x < 0 || y < 0 || x >= N || y >= N ? 0 : prevFb[y][x]; };
  auto newAt = [&](int x, int y) -> uint32_t { return x < 0 || y < 0 || x >= N || y >= N ? 0 : transTmp[y][x]; };
  auto add = [](uint32_t c, uint32_t g, float k) -> uint32_t {  // brightens c by glow g * k
    int r = (c >> 16 & 0xFF) + (int)((g >> 16 & 0xFF) * k), gg = (c >> 8 & 0xFF) + (int)((g >> 8 & 0xFF) * k), b = (c & 0xFF) + (int)((g & 0xFF) * k);
    return (uint32_t)min(r, 255) << 16 | (uint32_t)min(gg, 255) << 8 | (uint32_t)min(b, 255);
  };
  for (int y = 0; y < N; y++)
    for (int x = 0; x < N; x++) {
      uint32_t c;
      switch (transStyle) {
        case 0: {  // slide: the new picture pushes the old one off the side
          float ee = tp < 0.5f ? 4 * tp * tp * tp : 1 - 4 * (1 - tp) * (1 - tp) * (1 - tp);
          float o = ee * N;
          int u = transDir & 1 ? y : x, v = transDir & 1 ? x : y;
          // Old and new side by side on one strip; this pixel looks at it shifted by o.
          float sp = transDir & 2 ? u + N - o : u + o;
          int i0 = (int)floorf(sp);
          float f = sp - i0;
          auto at = [&](int i) -> uint32_t {
            if (i < 0 || i >= 2 * N) return 0;
            bool isOld = (i < N) != (bool)(transDir & 2);
            int k = i < N ? i : i - N;
            return isOld ? (transDir & 1 ? oldAt(v, k) : oldAt(k, v)) : (transDir & 1 ? newAt(v, k) : newAt(k, v));
          };
          c = lerpColor(at(i0), at(i0 + 1), f);
          break;
        }
        case 1: {  // iris: the new picture opens out from the middle behind a glowing ring
          float d = sqrtf(sqf(x - m) + sqf(y - m)), r = e * (m * 1.45f + 2.5f) - 1;
          c = lerpColor(oldAt(x, y), newAt(x, y), clamp01((r - d) / 1.5f + 0.5f));
          float ring = 1 - fabsf(d - r) / 1.6f;
          if (ring > 0 && tp < 0.97f) c = add(c, 0xFFD890, ring * ring * 0.8f);
          break;
        }
        case 2: {  // melt: each column of the old picture slides down and away
          float q = clamp01((tp - transN[0][x] / 255.0f * 0.45f) / 0.55f);
          float drop = q * q * (N + 2);
          int sy = (int)floorf(y - drop);
          float f = (y - drop) - sy;
          if (sy >= 0) c = lerpColor(oldAt(x, sy), sy + 1 < N ? oldAt(x, sy + 1) : newAt(x, y), f);
          else if (sy == -1) c = lerpColor(newAt(x, y), oldAt(x, 0), f);
          else c = newAt(x, y);
          break;
        }
        case 3: {  // blinds: strips flip over one after another to show the new side
          int bh = N / 8, band = y / bh;
          float q = clamp01((tp - band * 0.06f) / 0.55f);
          float cy = band * bh + (bh - 1) / 2.0f, h = fabsf(fcos(q * PI));
          bool front = q < 0.5f;
          if (h < 0.05f) { c = 0; break; }
          float sy = cy + (y - cy) / h;
          int iy = (int)roundf(sy);
          if (iy < band * bh || iy >= band * bh + bh) { c = 0; break; }
          c = front ? oldAt(x, iy) : newAt(x, iy);
          c = lerpColor(0, c, 0.35f + 0.65f * h);
          break;
        }
        case 4: {  // clock sweep: a bright hand sweeps round, uncovering the new picture
          float a = atan2f(x - m, -(y - m)) / (2 * PI);
          if (a < 0) a += 1;
          if (transDir & 1) a = 1 - a;
          float sw = e * 1.08f - 0.04f, k = (sw - a) * 24;
          c = lerpColor(oldAt(x, y), newAt(x, y), clamp01(k + 0.5f));
          float hand = 1 - fabsf(k) / 1.2f;
          if (hand > 0 && tp < 0.97f) c = add(c, 0xFFF0D0, hand * 0.6f * clamp01(sqrtf(sqf(x - m) + sqf(y - m)) / 3));
          break;
        }
        case 5: {  // sparkle: pixels swap over one by one, each with a little flash
          float k = (tp * 1.35f - transN[y][x] / 255.0f * 0.35f) * 9 - 4.5f;
          c = lerpColor(oldAt(x, y), newAt(x, y), clamp01(k + 0.5f));
          float fl = 1 - fabsf(k) / 1.2f;
          if (fl > 0) c = add(c, 0xFFF0D8, fl * fl * 0.35f);
          break;
        }
        default: {  // zoom: the old picture rushes past as the new one settles in
          float z = 1 + e * e * 2.5f;
          int sx = (int)roundf(m + (x - m) / z), sy = (int)roundf(m + (y - m) / z);
          float z2 = 1.6f - 0.6f * e;
          int nx2 = (int)roundf(m + (x - m) * z2), ny2 = (int)roundf(m + (y - m) * z2);
          c = lerpColor(oldAt(sx, sy), newAt(nx2, ny2), clamp01(tp * 1.5f - 0.2f));
          break;
        }
      }
      shownFb[y][x] = c;
    }
}

void resetEffect() {
  fill(0);
  memset(heat, 0, sizeof(heat));
  memset(drops, -1, sizeof(drops));
  lifeSeed();
  fxFresh = true;
}

// Effects that draw in full detail on a 32x32 canvas (four panels).
bool fxHiRes(uint8_t e) {
  switch (e) {
    case FX_RAINBOW: case FX_PLASMA: case FX_FIRE: case FX_MATRIX: case FX_TWINKLE: case FX_LIFE:
    case FX_AURORA: case FX_LAVA: case FX_OCEAN: case FX_SUNSET: case FX_STARS: case FX_FIREWORKS:
    case FX_RAIN: case FX_BOUNCE: case FX_SPIRAL: case FX_RIPPLES: case FX_CLOUDS: case FX_BALLOONS:
    case FX_FIREFLIES: case FX_KOI: case FX_LEAVES: case FX_CANDLE: case FX_CAMPFIRE: case FX_RAINYWIN:
    case FX_MOONRISE: case FX_JELLY: case FX_INK: case FX_SHOWER: case FX_TIDEPOOL: case FX_KALEIDO: case FX_GALAXY:
    case FX_BEACH: case FX_HOURGLASS: case FX_BREATHEGUIDE:
    case FX_HALLOWEEN: case FX_SNOW: case FX_HEARTS: case FX_NEWYEAR: case FX_BIRTHDAY: case FX_ANNIVERSARY:
    case FX_DREAM: case FX_VOLCANO: case FX_ROCKET: case FX_FISH: case FX_GARDEN: case FX_DAY: case FX_DRIVE: case FX_SNOWMAN: case FX_WAVE: case FX_TRAIN: case FX_RACE: case FX_CAT: case FX_UFO: case FX_DRAGON: case FX_SLIDE:
      return true;
    default: return false;
  }
}

void drawEffect() {
  switch (cfg.effect) {
    case FX_SOLID:     fill(cfg.color); break;
    case FX_RAINBOW:   fxRainbow(); break;
    case FX_PLASMA:    fxPlasma(); break;
    case FX_FIRE:      fxFire(); break;
    case FX_MATRIX:    fxMatrix(); break;
    case FX_TWINKLE:   fxTwinkle(); break;
    case FX_LIFE:      fxLife(); break;
    case FX_AURORA:    fxAurora(); break;
    case FX_LAVA:      fxLava(); break;
    case FX_OCEAN:     fxOcean(); break;
    case FX_SUNSET:    fxSunset(); break;
    case FX_BALLOONS:  fxBalloons(); break;
    case FX_STARS:     fxStars(); break;
    case FX_FIREWORKS: fxFireworks(); break;
    case FX_RAIN:      fxRain(); break;
    case FX_BOUNCE:    fxBounce(); break;
    case FX_SPIRAL:    fxSpiral(); break;
    case FX_RIPPLES:   fxRipples(); break;
    case FX_SNAKE:     fxSnake(); break;
    case FX_HALLOWEEN: fxHalloween(); break;
    case FX_SNOW:      fxSnow(); break;
    case FX_CHASE:     fxChase(); break;
    case FX_HEARTS:    fxHearts(); break;
    case FX_GARDEN:    fxGarden(); break;
    case FX_ROCKET:    fxRocket(); break;
    case FX_FISH:      fxFish(); break;
    case FX_DAY:       fxDay(); break;
    case FX_CAT:       fxCat(); break;
    case FX_SNOWMAN:   fxSnowman(); break;
    case FX_DREAM:     fxDream(); break;
    case FX_UFO:       fxUfo(); break;
    case FX_SHOWER:    fxShower(); break;
    case FX_VOLCANO:   fxVolcano(); break;
    case FX_RACE:      fxRace(); break;
    case FX_BRICKS:    fxBricks(); break;
    case FX_PUNCH:     fxPunch(); break;
    case FX_WEB:       fxWeb(); break;
    case FX_IRON:      fxIron(); break;
    case FX_SKY:       fxSky(); break;
    case FX_BAT:       fxBat(); break;
    case FX_SHIELD:    fxShield(); break;
    case FX_SMASH:     fxSmash(); break;
    case FX_SPARK:     fxSpark(); break;
    case FX_ANT:       fxAnt(); break;
    case FX_THUNDER:   fxThunder(); break;
    case FX_ARROW:     fxArrow(); break;
    case FX_BARK:      fxBark(); break;
    case FX_CLOUDS:    fxClouds(); break;
    case FX_FIREFLIES: fxFireflies(); break;
    case FX_KOI: fxKoi(); break;
    case FX_LEAVES: fxLeaves(); break;
    case FX_CANDLE: fxCandle(); break;
    case FX_CAMPFIRE: fxCampfire(); break;
    case FX_RAINYWIN: fxRainyWindow(); break;
    case FX_MOONRISE: fxMoonrise(); break;
    case FX_JELLY: fxJellyfish(); break;
    case FX_INK: fxLighthouse(); break;  // Lighthouse took the Ink in Water slot
    case FX_TIDEPOOL: fxTidePool(); break;
    case FX_KALEIDO: fxKaleido(); break;
    case FX_GALAXY: fxGalaxy(); break;
    case FX_BEACH: fxBeach(); break;
    case FX_HOURGLASS: fxHourglass(); break;
    case FX_BREATHEGUIDE: fxBreatheGuide(); break;
    case FX_NEWYEAR: fxNewYear(); break;
    case FX_BIRTHDAY: fxBirthday(); break;
    case FX_ANNIVERSARY: fxAnniversary(); break;
    case FX_DRIVE:     fxDrive(); break;
    case FX_WAVE:      fxGreatWave(); break;
    case FX_TRAIN:     fxTrain(); break;
    case FX_DRAGON:    fxDragon(); break;
    case FX_SLIDE:     fxSlide(); break;
  }
  fxFresh = false;
}

// ---- Text, clock, image -----------------------------------------------------
// Draws a line of text; short text is centred, long text scrolls.
// Returns true each time a scroll pass completes.
bool drawScroll(const String &s, float &x, uint32_t ink, bool rainbow) {
  gfx.ink = ink;
  gfx.rainbow = rainbow;
  int w = s.length() * 6 - 1;
  if (w <= W) {
    gfx.setCursor((W - w) / 2, 4);
    gfx.print(s);
    return true;
  }
  gfx.setCursor((int)x, 4);
  gfx.print(s);
  x -= frameDt * (4 + cfg.speed * 0.25f);
  if (x < -w) {
    x = W;
    return true;
  }
  return false;
}

// drawClock() is in clock.h.

void drawImage() {
  for (int i = 0; i < NUM_LEDS; i++)
    fb[i / PW][i % PW] = (uint32_t)imgBuf[i * 3] << 16 | imgBuf[i * 3 + 1] << 8 | imgBuf[i * 3 + 2];
}

String slotKey(int slot) { return "img" + String(slot); }

bool loadImage(int slot) {
  if (slot < 0 || slot >= IMG_SLOTS || !prefs.isKey(slotKey(slot).c_str())) return false;
  prefs.getBytes(slotKey(slot).c_str(), imgBuf, IMG_BYTES);
  return true;
}

// ---- Playlist ---------------------------------------------------------------
// Effects that were removed but keep their numbers.
inline bool fxGone(int fx) { return fx == FX_HATCH || fx == FX_FETCH; }
// Drops removed effects from the playlist.
void prunePlaylist() {
  int n = 0;
  for (int i = 0; i < plLen; i++)
    if (!fxGone(playlist[i])) playlist[n++] = playlist[i];
  plLen = n;
}
bool playItem(uint8_t item) {
  textPassDone = false;
  if (item < FX_COUNT) {
    if (fxGone(item)) return false;
    cfg.mode = MODE_EFFECT;
    cfg.effect = item;
  } else if (item == PL_CLOCK) {
    cfg.mode = MODE_CLOCK;
  } else if (item == PL_TEXT) {
    cfg.mode = MODE_TEXT;
    textX = W;
  } else if (item >= PL_IMG && item < PL_IMG + IMG_SLOTS && loadImage(item - PL_IMG)) {
    cfg.mode = MODE_IMAGE;
    cfg.slot = item - PL_IMG;
  } else {
    return false;  // e.g. an empty picture slot
  }
  return true;
}

void nextItem() {
  lastCycle = millis();
  for (int tries = 0; tries < plLen; tries++) {
    if (cfg.shuffle && plLen > 1) {
      // Deal from a shuffled deck so nothing comes round again until
      // everything else has had a turn.
      if (bagPos >= bagLen || bagLen != plLen) {
        bagLen = plLen, bagPos = 0;
        for (int i = 0; i < bagLen; i++) bag[i] = i;
        for (int i = bagLen - 1; i > 0; i--) {
          int j = esp_random() % (i + 1);
          uint8_t tmp = bag[i];
          bag[i] = bag[j], bag[j] = tmp;
        }
        if (bag[0] == plPos) {  // don't repeat across the reshuffle either
          uint8_t tmp = bag[0];
          bag[0] = bag[bagLen - 1], bag[bagLen - 1] = tmp;
        }
      }
      plPos = bag[bagPos++];
    } else {
      plPos = (plPos + 1) % plLen;
    }
    if (playItem(playlist[plPos])) return;
  }
}

void defaultPlaylist() {
  plLen = 0;
  for (int i = 1; i < FX_COUNT; i++)
    if (!fxGone(i)) playlist[plLen++] = i;
  playlist[plLen++] = PL_CLOCK;
}

// ---- Settings storage -------------------------------------------------------
void loadCfg() {
  cfg.on = prefs.getBool("on", true);
  cfg.mode = prefs.getUChar("mode", MODE_EFFECT);
  cfg.effect = prefs.getUChar("fx", FX_RAINBOW) % FX_COUNT;
  cfg.brightness = prefs.getUChar("bri", 80);
  cfg.speed = prefs.getUChar("speed", 50);
  cfg.slot = prefs.getUChar("slot", 0);
  cfg.color = prefs.getULong("color", 0xFF8030);
  cfg.textColor = prefs.getULong("tcolor", 0x00A0FF);
  cfg.rainbowText = prefs.getBool("rainbow", true);
  cfg.autoCycle = prefs.getBool("auto", false);
  cfg.cycleSecs = prefs.getUShort("cycle", 30);
  cfg.clock24 = prefs.getBool("h24", false);
  cfg.text = prefs.getString("text", "Hello!");
  cfg.tz = prefs.getString("tz", "EST5EDT,M3.2.0,M11.1.0");
  cfg.corner = prefs.getUChar("corner", 0) & 3;
  cfg.rotate = prefs.getUChar("rot", 0) & 3;
  cfg.vertical = prefs.getBool("vert", false);
  cfg.serpentine = prefs.getBool("serp", true);
  cfg.shuffle = prefs.getBool("shuffle", false);
  cfg.panels = prefs.getUChar("panels", 1) == 4 ? 4 : 1;
  // Default chain order: a "U" of top left, top right, bottom right, bottom left.
  uint8_t tp = prefs.getUChar("tpos", 0 | 1 << 2 | 3 << 4 | 2 << 6), tr = prefs.getUChar("trot", 0);
  for (int k = 0; k < 4; k++) cfg.tilePos[k] = tp >> (k * 2) & 3, cfg.tileRot[k] = tr >> (k * 2) & 3;
  cfg.psuAmps = constrain(prefs.getUChar("psu", PSU_AMPS_DEFAULT), 1, 60);
  if (prefs.isKey("pl")) plLen = prefs.getBytes("pl", playlist, MAX_PL);
  else defaultPlaylist();
  prunePlaylist();
  // Effects added since this board last saved are put on its playlist.
  uint8_t seen = prefs.getUChar("fxn", FX_WAVE);  // FX_WAVE was the first one counted this way
  if (seen < FX_COUNT) {
    for (int i = seen; i < FX_COUNT && plLen < MAX_PL; i++) {
      bool have = false;
      for (int j = 0; j < plLen; j++) have |= playlist[j] == i;
      if (!have && !fxGone(i)) playlist[plLen++] = i;
    }
    prefs.putBytes("pl", playlist, plLen);
    prefs.putUChar("fxn", FX_COUNT);
  }
  if (fxGone(cfg.effect)) cfg.effect = FX_RAINBOW;
  if (cfg.mode == MODE_IMAGE && !loadImage(cfg.slot)) cfg.mode = MODE_EFFECT;
}

void saveCfg() {
  prefs.putBool("on", cfg.on);
  prefs.putUChar("mode", cfg.mode);
  prefs.putUChar("fx", cfg.effect);
  prefs.putUChar("bri", cfg.brightness);
  prefs.putUChar("speed", cfg.speed);
  prefs.putUChar("slot", cfg.slot);
  prefs.putULong("color", cfg.color);
  prefs.putULong("tcolor", cfg.textColor);
  prefs.putBool("rainbow", cfg.rainbowText);
  prefs.putBool("auto", cfg.autoCycle);
  prefs.putUShort("cycle", cfg.cycleSecs);
  prefs.putBool("h24", cfg.clock24);
  prefs.putString("text", cfg.text);
  prefs.putString("tz", cfg.tz);
  prefs.putUChar("corner", cfg.corner);
  prefs.putUChar("rot", cfg.rotate);
  prefs.putBool("vert", cfg.vertical);
  prefs.putBool("serp", cfg.serpentine);
  prefs.putBool("shuffle", cfg.shuffle);
  prefs.putUChar("panels", cfg.panels);
  uint8_t tp = 0, tr = 0;
  for (int k = 0; k < 4; k++) tp |= cfg.tilePos[k] << (k * 2), tr |= cfg.tileRot[k] << (k * 2);
  prefs.putUChar("tpos", tp);
  prefs.putUChar("trot", tr);
  prefs.putUChar("psu", cfg.psuAmps);
  prefs.putBytes("pl", playlist, plLen);
}

// ---- Web API ----------------------------------------------------------------
String hex6(uint32_t c) {
  char b[7];
  snprintf(b, sizeof(b), "%06X", (unsigned)(c & 0xFFFFFF));
  return b;
}

String jsonStr(const String &s) {
  String o = "\"";
  for (char c : s) {
    if (c == '"' || c == '\\') o += '\\', o += c;
    else if ((uint8_t)c < 0x20) o += ' ';
    else o += c;
  }
  return o + "\"";
}

String netInfo() {
  if (apMode) return "Setup hotspot \"" AP_NAME "\" at 192.168.4.1. Enter your Wi-Fi below.";
  if (WiFi.status() == WL_CONNECTED)
    return "Connected to " + WiFi.SSID() + ": http://" + WiFi.localIP().toString() + " or http://" HOSTNAME ".local";
  return "Connecting to " + prefs.getString("ssid", "") + "...";
}

void sendState() {
  struct tm ti;
  char tbuf[16] = "";
  if (getLocalTime(&ti, 0)) strftime(tbuf, sizeof(tbuf), "%H:%M:%S", &ti);
  String j = "{";
  j += "\"on\":" + String(cfg.on);
  j += ",\"mode\":" + String(cfg.mode);
  j += ",\"effect\":" + String(cfg.effect);
  j += ",\"bri\":" + String(cfg.brightness);
  j += ",\"speed\":" + String(cfg.speed);
  j += ",\"slot\":" + String(cfg.slot);
  j += ",\"color\":\"#" + hex6(cfg.color) + "\"";
  j += ",\"tcolor\":\"#" + hex6(cfg.textColor) + "\"";
  j += ",\"rainbow\":" + String(cfg.rainbowText);
  j += ",\"auto\":" + String(cfg.autoCycle);
  j += ",\"cycle\":" + String(cfg.cycleSecs);
  j += ",\"h24\":" + String(cfg.clock24);
  j += ",\"text\":" + jsonStr(cfg.text);
  j += ",\"tz\":" + jsonStr(cfg.tz);
  j += ",\"corner\":" + String(cfg.corner);
  j += ",\"rot\":" + String(cfg.rotate);
  j += ",\"vertical\":" + String(cfg.vertical);
  j += ",\"serp\":" + String(cfg.serpentine);
  j += ",\"shuffle\":" + String(cfg.shuffle);
  j += ",\"panels\":" + String(cfg.panels);
  j += ",\"tpos\":[" + String(cfg.tilePos[0]) + "," + String(cfg.tilePos[1]) + "," + String(cfg.tilePos[2]) + "," + String(cfg.tilePos[3]) + "]";
  j += ",\"trot\":[" + String(cfg.tileRot[0]) + "," + String(cfg.tileRot[1]) + "," + String(cfg.tileRot[2]) + "," + String(cfg.tileRot[3]) + "]";
  j += ",\"psu\":" + String(cfg.psuAmps);
  j += ",\"lederr\":" + String(ledErrors) + ",\"heap\":" + String(ESP.getFreeHeap());
  j += ",\"up\":" + String(millis() / 1000) + ",\"reset\":" + String((int)esp_reset_reason());
  j += ",\"ts\":" + String(transStyle);
  j += ",\"fps\":" + String(fpsNow, 1) + ",\"drawms\":" + String(drawMs, 1) + ",\"canvas\":" + String(W);
  j += ",\"pl\":[";
  for (int i = 0; i < plLen; i++) j += (i ? "," : "") + String(playlist[i]);
  j += "]";
  int slots = 0;
  for (int i = 0; i < IMG_SLOTS; i++)
    if (prefs.isKey(slotKey(i).c_str())) slots |= 1 << i;
  j += ",\"slots\":" + String(slots);
  j += ",\"time\":" + jsonStr(tbuf);
  j += ",\"net\":" + jsonStr(netInfo());
  j += "}";
  server.send(200, "application/json", j);
}

int argInt(const char *name, int lo, int hi) { return constrain(server.arg(name).toInt(), lo, hi); }
bool argBool(const char *name) { return server.arg(name) == "1" || server.arg(name) == "true"; }
uint32_t argColor(const char *name) {
  String s = server.arg(name);
  s.replace("#", "");
  return strtoul(s.c_str(), nullptr, 16) & 0xFFFFFF;
}

void handleSet() {
  if (server.hasArg("on")) cfg.on = argBool("on");
  if (server.hasArg("mode")) cfg.mode = argInt("mode", 0, 3);
  if (server.hasArg("effect")) cfg.effect = argInt("effect", 0, FX_COUNT - 1);
  if (fxGone(cfg.effect)) cfg.effect = FX_RAINBOW;
  if (server.hasArg("bri")) cfg.brightness = argInt("bri", 1, 255);
  if (server.hasArg("speed")) cfg.speed = argInt("speed", 1, 100);
  if (server.hasArg("color")) cfg.color = argColor("color");
  if (server.hasArg("tcolor")) cfg.textColor = argColor("tcolor");
  if (server.hasArg("rainbow")) cfg.rainbowText = argBool("rainbow");
  if (server.hasArg("shuffle")) cfg.shuffle = argBool("shuffle");
  if (server.hasArg("cycle")) cfg.cycleSecs = argInt("cycle", 5, 3600);
  if (server.hasArg("h24")) cfg.clock24 = argBool("h24");
  if (server.hasArg("corner")) cfg.corner = argInt("corner", 0, 3);
  if (server.hasArg("rot")) cfg.rotate = argInt("rot", 0, 3);
  if (server.hasArg("vertical")) cfg.vertical = argBool("vertical");
  if (server.hasArg("serp")) cfg.serpentine = argBool("serp");
  if (server.hasArg("psu")) cfg.psuAmps = argInt("psu", 1, 60);
  if (server.hasArg("panels")) {
    cfg.panels = server.arg("panels").toInt() == 4 ? 4 : 1;
    applyPanels();
  }
  // Panel positions and turns come as four digits, e.g. "0,1,3,2". Changing
  // them, or asking for it, shows the panel test for 30 seconds.
  for (int a = 0; a < 2; a++) {
    const char *name = a ? "trot" : "tpos";
    if (!server.hasArg(name)) continue;
    String s = server.arg(name);
    uint8_t *dst = a ? cfg.tileRot : cfg.tilePos;
    for (int i = 0, k = 0; i < (int)s.length() && k < 4; i++)
      if (isdigit(s[i])) dst[k++] = (s[i] - '0') & 3;
    tileTestUntil = millis() + 30000;
  }
  if (server.hasArg("tiletest")) tileTestUntil = argBool("tiletest") ? millis() + 30000 : 0;
  if (server.hasArg("text")) {
    cfg.text = server.arg("text").substring(0, 200);
    textX = W;
  }
  if (server.hasArg("tz")) {
    cfg.tz = server.arg("tz").substring(0, 60);
    setenv("TZ", cfg.tz.c_str(), 1);
    tzset();
  }
  if (server.hasArg("epoch")) {
    // The phone's clock, used when there's no internet time (e.g. hotspot mode).
    struct tm ti;
    if (!getLocalTime(&ti, 0)) {
      timeval tv = {(time_t)server.arg("epoch").toInt(), 0};
      settimeofday(&tv, nullptr);
    }
  }
  if (server.hasArg("slot")) {
    int slot = argInt("slot", 0, IMG_SLOTS - 1);
    if (loadImage(slot)) cfg.slot = slot;
  }
  if (server.hasArg("pl")) {
    String s = server.arg("pl");
    plLen = 0, bagLen = 0;
    for (int i = 0; i < (int)s.length() && plLen < MAX_PL;) {
      int end = s.indexOf(',', i);
      if (end < 0) end = s.length();
      int v = s.substring(i, end).toInt();
      if (end > i && !fxGone(v) && (v < FX_COUNT || v == PL_CLOCK || v == PL_TEXT || (v >= PL_IMG && v < PL_IMG + IMG_SLOTS)))
        playlist[plLen++] = v;
      i = end + 1;
    }
  }
  if (server.hasArg("auto")) {
    cfg.autoCycle = argBool("auto");
    if (cfg.autoCycle) nextItem();
  } else if (server.hasArg("mode") || server.hasArg("effect") || server.hasArg("slot")) {
    cfg.autoCycle = false;  // picking something by hand pauses the playlist
  }
  saveAt = millis() + 2000;
  sendState();
}

bool parseImage(const String &d) {
  if (d.length() != IMG_BYTES * 2) return false;
  for (int i = 0; i < IMG_BYTES; i++) {
    char b[3] = {d[i * 2], d[i * 2 + 1], 0};
    imgBuf[i] = strtoul(b, nullptr, 16);
  }
  return true;
}

void handlePixels() {
  if (!parseImage(server.arg("d"))) return server.send(400, "text/plain", "bad image");
  cfg.autoCycle = false;
  cfg.mode = MODE_IMAGE;
  cfg.slot = LIVE_SLOT;
  sendState();
}

void handleSave() {
  int slot = argInt("slot", 0, IMG_SLOTS - 1);
  if (!parseImage(server.arg("d"))) return server.send(400, "text/plain", "bad image");
  prefs.putBytes(slotKey(slot).c_str(), imgBuf, IMG_BYTES);
  cfg.autoCycle = false;
  cfg.mode = MODE_IMAGE;
  cfg.slot = slot;
  saveAt = millis() + 2000;
  sendState();
}

// What the panel is showing right now, as hex colours row by row (for
// previews): 256 for one panel, 1024 for four.
void handleFrame() {
  String out;
  out.reserve(ON * ON * 6);
  for (int y = 0; y < ON; y++)
    for (int x = 0; x < ON; x++) out += hex6(shownFb[y][x]);
  server.send(200, "text/plain", out);
}

void handleImage() {
  uint8_t buf[IMG_BYTES];
  String key = slotKey(argInt("slot", 0, IMG_SLOTS - 1));
  if (!prefs.isKey(key.c_str())) return server.send(200, "text/plain", "");
  prefs.getBytes(key.c_str(), buf, IMG_BYTES);
  String out;
  out.reserve(IMG_BYTES * 2);
  char b[3];
  for (int i = 0; i < IMG_BYTES; i++) {
    snprintf(b, sizeof(b), "%02x", buf[i]);
    out += b;
  }
  server.send(200, "text/plain", out);
}

void handleScan() {
  int n = WiFi.scanNetworks();
  String j = "[";
  for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i).isEmpty() || j.indexOf(jsonStr(WiFi.SSID(i))) >= 0) continue;
    if (j.length() > 1) j += ",";
    j += jsonStr(WiFi.SSID(i));
  }
  WiFi.scanDelete();
  server.send(200, "application/json", j + "]");
}

void handleWifi() {
  prefs.putString("ssid", server.arg("ssid"));
  prefs.putString("pass", server.arg("pass"));
  server.send(200, "text/plain", "ok");
  delay(500);
  ESP.restart();
}

// ---- Firmware update from the web page ---------------------------------------
// The page uploads the app .bin (MatrixPanel.ino.bin, not the merged file).
// It is written to the spare app slot and only booted once it checks out, so
// a bad or interrupted upload leaves the running firmware in place.
static String updErr;
static bool updOk;

void handleUpdateDone() {
  server.sendHeader("Connection", "close");
  server.send(updOk ? 200 : 400, "text/plain", updOk ? "ok" : updErr.isEmpty() ? String("Update failed.") : updErr);
  if (updOk) {
    delay(800);
    ESP.restart();
  }
}

void handleUpdateUpload() {
  HTTPUpload &u = server.upload();
  esp_task_wdt_reset();  // the whole upload happens inside one request
  if (u.status == UPLOAD_FILE_START) {
    updErr = "", updOk = false;
    Serial.printf("[update] receiving %s\n", u.filename.c_str());
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (!updErr.isEmpty()) return;
    if (!Update.isRunning()) {  // first chunk: make sure it is an app for this chip
      const uint8_t *b = u.buf;
      uint32_t descMagic = u.currentSize >= 36 ? b[32] | b[33] << 8 | b[34] << 16 | (uint32_t)b[35] << 24 : 0;
      uint16_t chip = u.currentSize >= 14 ? b[12] | b[13] << 8 : 0xFFFF;
      if (b[0] != 0xE9 || descMagic != 0xABCD5432) {
        updErr = "That isn't an update file. Use the MatrixPanel update .bin (not the 'merged' one).";
        return;
      }
      if (chip != CONFIG_IDF_FIRMWARE_CHIP_ID) {
        updErr = "That file is for a different board. This panel needs the " CHIP_NAME " file.";
        return;
      }
      if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
        updErr = String("Can't start the update: ") + Update.errorString();
        return;
      }
      showNotice("Updating...", 1);
    }
    if (Update.write(u.buf, u.currentSize) != u.currentSize) updErr = String("Write failed: ") + Update.errorString();
  } else if (u.status == UPLOAD_FILE_END) {
    if (updErr.isEmpty() && Update.isRunning()) {
      if (Update.end(true)) updOk = true;
      else updErr = String("The file didn't check out: ") + Update.errorString();
    } else if (Update.isRunning()) Update.abort();
    if (updErr.isEmpty() && !updOk) updErr = "The file was empty.";
    Serial.printf("[update] %s\n", updOk ? "ok, restarting" : updErr.c_str());
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    if (Update.isRunning()) Update.abort();
    updErr = "The upload was interrupted.";
  }
}

void setupServer() {
  server.on("/api/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
  server.on("/", [] { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api/state", sendState);
  server.on("/api/set", HTTP_POST, handleSet);
  server.on("/api/pixels", HTTP_POST, handlePixels);
  server.on("/api/save", HTTP_POST, handleSave);
  server.on("/api/image", handleImage);
  server.on("/api/frame", handleFrame);
  server.on("/api/scan", handleScan);
  server.on("/api/wifi", HTTP_POST, handleWifi);
  // Anything else (phone captive-portal checks included) goes to the control page.
  server.onNotFound([] {
    server.sendHeader("Location", "http://" + (apMode ? WiFi.softAPIP() : WiFi.localIP()).toString() + "/");
    server.send(302, "text/plain", "");
  });
  server.begin();
}

// ---- Wi-Fi ------------------------------------------------------------------
void showNotice(const String &s, int repeats) {
  notice = s;
  noticeRepeats = repeats;
  noticeX = W;
}

void startWifi() {
  String ssid = prefs.getString("ssid", "");
  WiFi.setHostname(HOSTNAME);
  if (!ssid.isEmpty()) {
    WiFi.mode(WIFI_STA);
    WiFi.setTxPower(TX_POWER);
    WiFi.begin(ssid.c_str(), prefs.getString("pass", "").c_str());
    Serial.printf("Connecting to %s", ssid.c_str());
    // Spinner around the border while connecting (up to 15 s).
    for (int i = 0; i < 300 && WiFi.status() != WL_CONNECTED; i++) {
      fill(0);
      int p = i % 60, x, y;
      if (p < 15) x = p, y = 0;
      else if (p < 30) x = 15, y = p - 15;
      else if (p < 45) x = 45 - p, y = 15;
      else x = 0, y = 60 - p;
      setPx(x, y, 0x0060FF);
      pushFrame();
      delay(50);
    }
    if (WiFi.status() == WL_CONNECTED) {
      String ip = WiFi.localIP().toString();
      Serial.printf("\nConnected: http://%s  http://%s.local\n", ip.c_str(), HOSTNAME);
      MDNS.begin(HOSTNAME);
      MDNS.addService("http", "tcp", 80);
      configTzTime(cfg.tz.c_str(), "pool.ntp.org", "time.nist.gov");
      showNotice(ip, 2);
      return;
    }
    Serial.println("\nWi-Fi failed, starting setup hotspot");
  }
  apMode = true;
  WiFi.mode(WIFI_AP_STA);
  WiFi.setTxPower(TX_POWER);
  WiFi.softAP(AP_NAME, nullptr, 6);
  dns.start(53, "*", WiFi.softAPIP());
  Serial.printf("Setup hotspot \"%s\" at http://%s\n", AP_NAME, WiFi.softAPIP().toString().c_str());
  showNotice("WiFi: " AP_NAME, 1000);
}

// ---- Main -------------------------------------------------------------------
void setup() {
  rngState = esp_random() | 1;
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);  // never stall the animation when nothing is reading the USB port
  prefs.begin("matrix", false);
  loadCfg();
  setenv("TZ", cfg.tz.c_str(), 1);
  tzset();
  strip.begin();
  strip.clear();
  ledShow();   // blank all four panels' worth, whatever is plugged in
  applyPanels();
  gfx.setTextWrap(false);
  resetEffect();
  pushFrame();
#ifdef SELFTEST
  // Runs every effect for 500 frames at top speed and reports timing.
  uint8_t speed = cfg.speed;
  cfg.speed = 100;
  frameDt = 0.02f;
  for (int i = 0; i < FX_COUNT; i++) {
    cfg.effect = i;
    resetEffect();
    uint32_t t0 = micros();
    for (int f = 0; f < 500; f++) {
      tsec += frameDt * 2;
      drawEffect();
    }
    Serial.printf("[selftest] effect %d ok, %lu us/frame\n", i, (micros() - t0) / 500);
  }
  cfg.speed = speed;
  cfg.effect = prefs.getUChar("fx", FX_RAINBOW) % FX_COUNT;
#endif
  startWifi();
  setupServer();
  lastFrame = lastCycle = millis();
  if (cfg.autoCycle) nextItem();
  enableLoopWDT();  // if anything ever hangs, restart instead of freezing
  // The web server can wait up to 5 s for a slow phone on weak Wi-Fi, the
  // same as the watchdog's default, which restarted the panel now and then.
  // Allow 20 s: still a restart if something truly hangs.
  esp_task_wdt_config_t wdt = {.timeout_ms = 20000, .idle_core_mask = 0, .trigger_panic = true};
  esp_task_wdt_reconfigure(&wdt);
}

void loop() {
  server.handleClient();
  if (apMode) dns.processNextRequest();
  if (saveAt && millis() > saveAt) {
    saveCfg();
    saveAt = 0;
  }

  uint32_t now = millis();
  static uint32_t lastStatus;
  if (now - lastStatus > 5000) {
    lastStatus = now;
    if (apMode)
      Serial.printf("[status] hotspot \"%s\" at %s, %d phone(s) connected\n", AP_NAME,
                    WiFi.softAPIP().toString().c_str(), WiFi.softAPgetStationNum());
    else
      Serial.printf("[status] wifi %s, ip %s\n", WiFi.status() == WL_CONNECTED ? "connected" : "disconnected",
                    WiFi.localIP().toString().c_str());
  }
  if (now - lastFrame < 16) return;
  frameDt = (now - lastFrame) / 1000.0f;
  lastFrame = now;
  tsec += frameDt * cfg.speed / 50.0f;
  if (tsec > 10000) tsec -= 10000;  // keep float maths precise on long runs

  // Messages and stories play to the end before the playlist moves on.
  bool midway = (cfg.mode == MODE_TEXT && !textPassDone) || (cfg.mode == MODE_EFFECT && isStory(cfg.effect) && !storyDone);
  if (cfg.autoCycle && now - lastCycle > cfg.cycleSecs * 1000UL && !midway) nextItem();
  // Effects that can draw in full detail get a 32x32 canvas on four panels;
  // so does the clock; anything else draws at 16x16 and is scaled up.
  int want = notice.isEmpty() && ON > PW && (cfg.mode == MODE_CLOCK || (cfg.mode == MODE_EFFECT && fxHiRes(cfg.effect))) ? ON : PW;
  bool resized = want != W;
  if (resized) setCanvas(want);
  if (cfg.mode != lastMode || cfg.effect != lastEffect || (cfg.mode == MODE_IMAGE && cfg.slot != lastSlot)) {
    Serial.printf("[fx] mode %d effect %d\n", cfg.mode, cfg.effect);
    if (lastMode != 255) startTransition(now);
    resetEffect();
    lastMode = cfg.mode;
    lastEffect = cfg.effect;
    lastSlot = cfg.slot;
  } else if (resized) resetEffect();

  if (!notice.isEmpty()) {
    // In setup mode the hotspot name keeps scrolling until a phone connects.
    if (apMode && WiFi.softAPgetStationNum() > 0) notice = "";
    fill(0);
    if (drawScroll(notice, noticeX, 0xFFFFFF, false) && --noticeRepeats <= 0) notice = "";
    presentCanvas();
    pushFrame();
    return;
  }

  uint32_t t0 = micros();
  switch (cfg.mode) {
    case MODE_EFFECT: drawEffect(); break;
    case MODE_CLOCK:  fill(0); drawClock(); break;
    case MODE_TEXT:
      fill(0);
      if (drawScroll(cfg.text, textX, cfg.textColor, cfg.rainbowText)) textPassDone = true;
      break;
    case MODE_IMAGE:  drawImage(); break;
  }
  // Blend the old picture into the new one at the LEDs' size, without
  // disturbing the effect's own frame (many effects build on the last frame).
  // Grid games stay crisp; everything else drawn at 16x16 is smoothed.
  bool grid = cfg.mode == MODE_EFFECT && (cfg.effect == FX_SNAKE || cfg.effect == FX_BRICKS);
  presentCanvas(cfg.mode != MODE_IMAGE && !grid);
  float tp = transAt ? (now - transAt) / (float)TRANS_MS : 1;
  if (tp < 1) applyTransition(max(tp, 0.0f));
  else transAt = 0;
  drawMs = drawMs * 0.9f + (micros() - t0) / 1000.0f * 0.1f;
  pushFrame();
  // Frames per second, smoothed.
  static uint32_t fpsAt = 0, fpsCount = 0;
  fpsCount++;
  if (now - fpsAt >= 2000) {
    fpsNow = fpsCount * 1000.0f / (now - fpsAt);
    fpsAt = now, fpsCount = 0;
  }
}
