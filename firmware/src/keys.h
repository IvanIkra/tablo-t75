// The 8 keys under the screen: debounced edges with their own time (§10).
#pragma once
#include <stdint.h>

namespace keys {

struct Edge {
  uint8_t key;  // 0..7, button 1..8
  bool down;
  uint32_t ms;
};

void begin();  // starts polling
bool next(Edge &e);

// The board LED shares its pin with button 2 (lit while the pin is low): keep it on.
void led(bool on);

}  // namespace keys
