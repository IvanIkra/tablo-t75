// The demo's own behaviour on top of the shared screen, keys, Wi-Fi and link (DEMO.md).
#pragma once

namespace demo {

void begin();  // puts the first built-in frame under the screen
void loop();   // once per main loop, after buttons::loop(): timeouts

}  // namespace demo
