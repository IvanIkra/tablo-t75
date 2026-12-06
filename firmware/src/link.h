// WebSocket link to the service (§3.1, §3.3).
#pragma once
#include <stdint.h>

namespace svc {

void begin();  // starts the network task
void loop();   // main loop: handles what the network task received
void overlayClosed(const char *reason);  // "button" / "ttl"
// Firmware update: drop the connection and stop the network task until the restart.
void pause();
enum Sent { SENT, KEPT, LOST };
// KEPT: no link now; the press goes when the link is back, if within KEEP_PRESS_MS.
// A local one (button 8) is not kept: LOST.
Sent sendButton(int id, const char *press, uint32_t seq, bool local);
constexpr uint32_t KEEP_PRESS_MS = 30000;
// Wi-Fi has an address again: connect at once, not after the backoff grown meanwhile.
void wifiBack();

}  // namespace svc
