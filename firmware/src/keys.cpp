#include "keys.h"

#include <Arduino.h>
#include <esp_timer.h>

namespace keys {

// GPIO of buttons 1–8 from the left, each switch to GND, internal pull-ups (§10).
// No external resistors: 0 is BOOT with R8 on the board (held at reset, the board
// waits for a flash), 19 is the bus MISO (the chips on it are kept deselected,
// see screen.cpp), 4 lights the board LED while pressed. GPIO12 is not used: on
// this board it is shorted to the display DC (14), a press there garbled the panel.
static const uint8_t PINS[8] = {0, 4, 19, 33, 32, 25, 22, 21};
constexpr int LED_KEY = 1;  // GPIO4
constexpr uint32_t POLL_MS = 5, DEBOUNCE_MS = 20;

// Polling runs on a system timer while the main loop is stuck in a panel refresh;
// edges keep their own time, so the press length is right however late it is handled.
// A timer, not a task of its own: a task's stack would come out of the heap that
// must keep one 48 KB block free for a frame.
static QueueHandle_t edges;
static volatile bool ledOn = false;

// With the LED on, the pin is let go for a moment to see the switch. Open drain:
// the pin never drives high into a pressed button.
static bool isDown(int i) {
  if (i != LED_KEY || !ledOn) return digitalRead(PINS[i]) == LOW;
  digitalWrite(PINS[i], HIGH);
  delayMicroseconds(20);
  bool down = digitalRead(PINS[i]) == LOW;
  digitalWrite(PINS[i], LOW);
  return down;
}

static void poll(void *) {
  static bool raw[8], state[8];
  static uint32_t since[8];
  uint32_t now = millis();
  for (int i = 0; i < 8; i++) {
    bool down = isDown(i);
    if (down != raw[i]) {
      raw[i] = down;
      since[i] = now;
    } else if (down != state[i] && now - since[i] >= DEBOUNCE_MS) {
      state[i] = down;
      Edge e{(uint8_t)i, down, since[i]};
      xQueueSend(edges, &e, 0);
    }
  }
}

void begin() {
  for (uint8_t pin : PINS) pinMode(pin, INPUT_PULLUP);
  edges = xQueueCreate(16, sizeof(Edge));
  esp_timer_create_args_t args = {};
  args.callback = poll;
  args.name = "buttons";
  esp_timer_handle_t timer;
  esp_timer_create(&args, &timer);
  esp_timer_start_periodic(timer, POLL_MS * 1000);
}

bool next(Edge &e) { return xQueueReceive(edges, &e, 0) == pdTRUE; }

// Only the demo calls this; without it the pin stays an input.
void led(bool on) {
  uint8_t pin = PINS[LED_KEY];
  if (on) {
    pinMode(pin, OUTPUT_OPEN_DRAIN | PULLUP);
    digitalWrite(pin, LOW);
    ledOn = true;
  } else {
    ledOn = false;
    pinMode(pin, INPUT_PULLUP);
  }
}

}  // namespace keys
