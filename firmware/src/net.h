// Wi-Fi and updates over it: ArduinoOTA and the download from the service (§10).
#pragma once

namespace net {

void begin();     // starts joining the Wi-Fi network
void loop();      // keeps the link, takes an update when one comes
bool updating();  // an update has started: the panel shows it until the restart

}  // namespace net
