#include "buttons.h"

#include <Arduino.h>

#include "keys.h"
#include "link.h"
#include "screen.h"
#include "state.h"

constexpr uint32_t RESULT_WAIT_MS = 12000;  // no button_result: drop the mark anyway (§4.2)
constexpr uint32_t OFFLINE_FLASH_MS = 1500;  // a press that went nowhere: flip the tile and back

struct Held {
  int8_t tile = -1;
  uint32_t downMs;
  bool armed;    // long press threshold passed: tile framed before release (§4.1)
  bool swallow;  // pressed over an overlay or diagnostics: only closes it (§5)
};
static Held held;

// A press waiting for the service. Each press before the answer flips the tile once
// more, and each new base frame that changes the tile takes one flip back (§4.2).
struct Pending {
  bool on = false;
  uint8_t flips = 0;
  uint32_t seq, untilMs;
};
static Pending pending[8];
static uint32_t seq = 0;
static bool dirty = false;

static void release(uint8_t tile, uint32_t ms) {
  const char *press = ms - held.downMs >= cfg.longPressMs ? "long" : "short";
  bool swallow = held.swallow;
  held.tile = -1;
  int id = tile + 1;
  Serial.printf("button: %d %s, %lu ms\n", id, press, (unsigned long)(ms - held.downMs));

  if (swallow) {
    // Any button closes a full-screen screen and does nothing else (§5).
    if (screen::overlayActive()) {
      svc::overlayClosed("button");
      screen::endOverlay();
    } else {
      screen::endDiag();
    }
    return;
  }
  if (id == 8) {
    // Wired into the firmware; the service still hears it, and a short press asks it for a fresh frame.
    svc::sendButton(id, press, ++seq, true);
    if (press[0] == 's') screen::present(true);
    else screen::showDiag();
    return;
  }
  dirty = true;
  Pending &p = pending[tile];
  p.flips = p.on ? p.flips + 1 : 1;
  p.on = true;
  p.seq = ++seq;
  // A kept press stays drawn until it goes and its answer comes, or it is dropped.
  switch (svc::sendButton(id, press, p.seq, false)) {
    case svc::SENT: p.untilMs = millis() + RESULT_WAIT_MS; break;
    case svc::KEPT: p.untilMs = millis() + svc::KEEP_PRESS_MS + RESULT_WAIT_MS; break;
    case svc::LOST: p.untilMs = millis() + OFFLINE_FLASH_MS; break;
  }
}

namespace buttons {

void begin() { keys::begin(); }

void loop() {
  keys::Edge e;
  while (keys::next(e)) {
    if (e.down) {
      Serial.printf("button: %d down\n", e.key + 1);
      if (held.tile >= 0) continue;  // one at a time
      held = {(int8_t)e.key, e.ms, false, screen::overlayActive() || screen::diagActive()};
      // Draw the press now: when the loop was busy, the release is already queued and
      // would send first, so the tile would flip only together with the service's answer.
      if (!held.swallow) screen::present();
    } else if (e.key == held.tile) {
      release(e.key, e.ms);
    }
  }
  uint32_t now = millis();
  if (held.tile >= 0 && !held.armed && now - held.downMs >= cfg.longPressMs) {
    held.armed = true;
    dirty = !held.swallow;
  }
  for (Pending &p : pending) {
    if (p.on && (int32_t)(now - p.untilMs) >= 0) {
      p.on = false;
      dirty = true;
    }
  }
  if (dirty) {
    dirty = false;
    screen::present();
  }
}

void result(uint32_t s) {
  for (Pending &p : pending) {
    if (p.on && p.seq == s) {
      p.on = false;
      dirty = true;
    }
  }
}

void settled(uint8_t tileMask) {
  for (int i = 0; i < 8; i++) {
    Pending &p = pending[i];
    if (p.on && (tileMask & 1 << i)) {
      if (--p.flips == 0) p.on = false;
      dirty = true;
    }
  }
}

Mark mark(int tile) {
  bool flipped = pending[tile].on && pending[tile].flips % 2;
  if (held.tile == tile && !held.swallow) {
    if (held.armed) return FRAMED;
    return flipped ? NONE : INVERTED;
  }
  return flipped ? INVERTED : NONE;
}

}  // namespace buttons
