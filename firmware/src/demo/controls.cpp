// The demo's buttons: it takes the place of buttons.cpp. Tiles hold their state on the
// board, button 8 refreshes, switches frames and shows diagnostics, 1+8 goes back to
// the previous firmware.
#include <Arduino.h>

#include "buttons.h"
#include "demo.h"
#include "keys.h"
#include "link.h"
#include "net.h"
#include "rollback.h"
#include "screen.h"
#include "state.h"

// Built into the image (board_build.embed_files), made by tools/gen_demo_frames.py.
extern const uint8_t FRAME_DAY[] asm("_binary_src_demo_frames_day_bin_start");
extern const uint8_t FRAME_EVENING[] asm("_binary_src_demo_frames_evening_bin_start");
static const uint8_t *const FRAMES[] = {FRAME_DAY, FRAME_EVENING};

constexpr int K1 = 0, K2 = 1, K8 = 7;
constexpr uint8_t CHORD = 1 << K1 | 1 << K8;
constexpr uint32_t CHORD_MS = 3000;
// Two presses of button 8 this close together are a double press; a single one waits
// this long (plus the debounce of the second) before it refreshes.
constexpr uint32_t DOUBLE_MS = 400, DOUBLE_SLACK_MS = 50;
constexpr uint32_t CONFIRM_TTL_MS = 30000;
constexpr uint32_t AUTO_STEP_MS = 2000;

enum Held1 : uint8_t { PRESS, CLOSE_DIAG, STOP_AUTO, ANSWER };
static struct {
  int8_t key = -1;
  Held1 what;
  uint32_t downMs;
  bool armed, second;
} held;

static bool on[7];         // tiles 1–7 as the demo holds them
static uint8_t downMask;   // keys down now
static uint8_t ignored;    // keys whose release does nothing
static uint32_t chordAtMs; // 1 and 8 went down together, 0: not
static uint32_t singleAtMs;  // a press of 8 waiting for a second one, 0: none
static bool asking;          // the "go back?" screen
static bool canGoBack;
static uint32_t askUntilMs;
static bool autoRun;
static uint32_t autoNextMs;
static int autoTile;
static int frame;
static uint32_t seq;

static void toggle(int k) {
  on[k] = !on[k];
  if (k == K2) keys::led(on[k]);
}

static void stopAsking() {
  asking = false;
  screen::endNotice();
}

static void ask() {
  autoRun = false;
  singleAtMs = 0;
  held.key = -1;
  char version[24], title[48];
  const char *why;
  canGoBack = rollback::previous(version, sizeof version, &why);
  asking = true;
  askUntilMs = millis() + CONFIRM_TTL_MS;
  if (canGoBack) {
    snprintf(title, sizeof title, "Return to %s?", version);
    screen::showNotice(title, "Button 8: yes", "Any other button: cancel");
  } else {
    screen::showNotice("Cannot return", why, "Press any button to stay in the demo");
  }
}

static void goBack() {
  const char *why = rollback::select();
  if (why) {
    canGoBack = false;
    askUntilMs = millis() + CONFIRM_TTL_MS;
    screen::showNotice("Cannot return", why, "Press any button to stay in the demo");
    return;
  }
  screen::showNotice("Returning...", "The panel restarts now", "");
  delay(100);
  ESP.restart();
}

static void down(const keys::Edge &e) {
  Serial.printf("button: %d down\n", e.key + 1);
  uint8_t bit = 1 << e.key;
  downMask |= bit;
  ignored &= ~bit;
  if (net::updating()) return;
  if ((bit & CHORD) && (downMask & CHORD) == CHORD) {
    // Neither key does anything of its own now.
    chordAtMs = e.ms;
    ignored |= CHORD;
    singleAtMs = 0;
    if (held.key == K1 || held.key == K8) {
      held.key = -1;
      if (!asking) screen::present();
    }
    return;
  }
  if (held.key >= 0) return;  // one at a time
  held = {(int8_t)e.key, PRESS, e.ms, false, false};
  if (asking) {
    held.what = ANSWER;
  } else if (autoRun) {
    autoRun = false;
    held.what = STOP_AUTO;
  } else if (screen::diagActive()) {
    held.what = CLOSE_DIAG;
  } else {
    held.second = e.key == K8 && singleAtMs && e.ms - singleAtMs <= DOUBLE_MS;
    screen::present();  // the tile answers at once
  }
}

static void press(int k, bool isLong, uint32_t ms) {
  if (k == K8) {
    bool second = held.second;
    singleAtMs = 0;
    if (isLong) {
      screen::showDiag();
    } else if (second) {
      frame = (frame + 1) % 2;
      screen::setBaseFlash(FRAMES[frame]);
      screen::present();
    } else {
      singleAtMs = ms ? ms : 1;
      screen::present();
    }
    return;
  }
  if (k == K1 && isLong) {
    autoRun = true;
    autoTile = 0;
    autoNextMs = millis();
    screen::present();
    return;
  }
  toggle(k);
  // Only over a live link: a press sent later would switch a real light out of the blue.
  if (st.connected) svc::sendButton(k + 1, isLong ? "long" : "short", ++seq, false);
  screen::present();
}

static void up(const keys::Edge &e) {
  uint8_t bit = 1 << e.key;
  downMask &= ~bit;
  if (bit & CHORD) chordAtMs = 0;
  if (net::updating()) {
    held.key = -1;
    return;
  }
  if (ignored & bit) {
    ignored &= ~bit;
    return;
  }
  if (e.key != held.key) return;
  held.key = -1;
  bool isLong = e.ms - held.downMs >= cfg.longPressMs;
  Serial.printf("button: %d %s\n", e.key + 1, isLong ? "long" : "short");
  switch (held.what) {
    case ANSWER:
      if (!asking) break;  // the question timed out meanwhile
      if (e.key == K8 && canGoBack) goBack();
      else stopAsking();
      break;
    case CLOSE_DIAG:
      if (screen::diagActive()) screen::endDiag();
      break;
    case STOP_AUTO: screen::present(); break;
    case PRESS: press(e.key, isLong, e.ms); break;
  }
}

namespace buttons {

void begin() { keys::begin(); }

void loop() {
  keys::Edge e;
  while (keys::next(e)) {
    if (e.down) down(e);
    else up(e);
  }
}

void result(uint32_t) {}
void settled(uint8_t) {}

Mark mark(int tile) {
  bool inverted = tile < 7 && on[tile];
  if (held.key == tile && held.what == PRESS) {
    if (held.armed) return inverted ? INVERTED_FRAMED : FRAMED;
    return inverted ? NONE : INVERTED;
  }
  return inverted ? INVERTED : NONE;
}

}  // namespace buttons

namespace demo {

void begin() { screen::setBaseFlash(FRAMES[frame]); }

void loop() {
  if (net::updating()) {
    // The update notice has the screen until the restart.
    asking = autoRun = false;
    singleAtMs = chordAtMs = 0;
    return;
  }
  uint32_t now = millis();
  if (chordAtMs && (int32_t)(now - chordAtMs) >= (int32_t)CHORD_MS) {
    chordAtMs = 0;
    if (!asking) ask();
  }
  if (asking && (int32_t)(now - askUntilMs) >= 0) stopAsking();
  if (held.key >= 0 && !held.armed && held.what == PRESS && now - held.downMs >= cfg.longPressMs) {
    held.armed = true;
    screen::present();
  }
  if (singleAtMs && held.key != K8 && (int32_t)(now - singleAtMs) > (int32_t)(DOUBLE_MS + DOUBLE_SLACK_MS)) {
    singleAtMs = 0;
    screen::present(true);  // no second press: black, white, the frame
  }
  if (autoRun && (int32_t)(now - autoNextMs) >= 0) {
    autoNextMs = now + AUTO_STEP_MS;
    toggle(autoTile);
    autoTile = (autoTile + 1) % 7;
    screen::present();
  }
}

}  // namespace demo
