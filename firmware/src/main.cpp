// Tablo T75 firmware (docs/software §10): shows frames from the service,
// draws the clock, date and status bar itself, keeps going without the service.
#include <Arduino.h>

#include "buttons.h"
#include "link.h"
#include "net.h"
#include "screen.h"
#include "state.h"

// The loop needs about 3 KB; the rest of the default 8 KB is heap for the 48 KB frame block.
SET_LOOP_TASK_STACK_SIZE(6 * 1024);

// Once a second: the clock minute, the offline bar, overlay ttl, the nightly full refresh.
static void tick() {
  static int lastMinute = -2;
  static int lastFullYday = -1;
  static bool lastOffline = false;

  if (screen::overlayExpired()) {
    svc::overlayClosed("ttl");
    screen::endOverlay();
    return;
  }
  if (screen::diagExpired()) {
    screen::endDiag();
    return;
  }
  struct tm t;
  bool known = localTimeNow(t);
  int minute = known ? t.tm_hour * 60 + t.tm_min : -1;
  bool offline = serviceOffline();
  if (minute != lastMinute) {
    lastMinute = minute;
    char hhmm[6] = "";
    if (known) snprintf(hhmm, sizeof hhmm, "%02d:%02d", t.tm_hour, t.tm_min);
    if (known && !strcmp(hhmm, cfg.fullAt) && t.tm_yday != lastFullYday) {
      lastFullYday = t.tm_yday;
      screen::present(true);
    } else {
      screen::present();
    }
  } else if (offline != lastOffline) {
    screen::present();
  }
  lastOffline = offline;
}

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.printf("\nTablo %s\n", FW_VERSION);
  st.offlineSinceMs = millis();

  screen::begin();
  screen::present(true);
  buttons::begin();

  net::begin();
  configTzTime(cfg.tz, cfg.ntp);
  svc::begin();
  Serial.printf("heap after start: %lu, largest block %lu\n", (unsigned long)heapFree(),
                (unsigned long)heapLargest());
}

void loop() {
  static uint32_t lastTickMs = 0;

  net::loop();
  buttons::loop();
  svc::loop();
  if (millis() - lastTickMs >= 1000) {
    lastTickMs = millis();
    tick();
  }
  screen::loop();
}
