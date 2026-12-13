// Tablo T75 demo firmware (DEMO.md): built-in frames, the board's own clock and status
// line, buttons that work with or without the service. Updates and Wi-Fi are the normal
// firmware's (net.cpp); it goes back over the air or with buttons 1+8.
#include <Arduino.h>
#include <WiFi.h>
#include <sys/time.h>

#include "buttons.h"
#include "demo.h"
#include "link.h"
#include "net.h"
#include "rollback.h"
#include "screen.h"
#include "state.h"

SET_LOOP_TASK_STACK_SIZE(6 * 1024);

// The clock without NTP starts here: 2026-12-15 10:00 MSK, the day the frames show.
constexpr time_t START_TIME = 1797318000;
// With Wi-Fi the demo is confirmed at once; without it after this long of running well.
constexpr uint32_t CONFIRM_AFTER_MS = 60000;

static void tick() {
  static int lastMinute = -1;
  if (screen::diagExpired()) {
    screen::endDiag();
    return;
  }
  struct tm t;
  if (!localTimeNow(t)) return;
  int minute = t.tm_hour * 60 + t.tm_min;
  if (minute != lastMinute) {
    lastMinute = minute;
    screen::present();
  }
}

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.printf("\nTablo %s\n", FW_VERSION);
  st.offlineSinceMs = millis();
  // The clock keeps its time over a restart; set it only when it has none.
  if (time(nullptr) < START_TIME) {
    timeval tv{START_TIME, 0};
    settimeofday(&tv, nullptr);
  }
  setenv("TZ", cfg.tz, 1);
  tzset();

  cfg.dark = false;  // as the panel is set
  // Full refreshes only at the start and on button 8: every other change is partial.
  cfg.maxPartials = UINT16_MAX;
  cfg.bigChange = 10.0f;

  screen::begin();
  demo::begin();
  screen::present(true);
  buttons::begin();

  WiFi.persistent(false);  // the saved Wi-Fi settings stay as the normal firmware left them
  net::begin();
  configTzTime(cfg.tz, cfg.ntp);
  svc::begin();
  Serial.printf("heap after start: %lu, largest block %lu\n", (unsigned long)heapFree(),
                (unsigned long)heapLargest());
}

void loop() {
  static uint32_t lastTickMs = 0;
  static bool confirmed = false;

  if (!confirmed && (WiFi.status() == WL_CONNECTED || millis() >= CONFIRM_AFTER_MS)) {
    confirmed = true;
    rollback::confirm();
  }
  net::loop();
  buttons::loop();
  demo::loop();
  svc::loop();
  if (millis() - lastTickMs >= 1000) {
    lastTickMs = millis();
    tick();
  }
  screen::loop();
}
