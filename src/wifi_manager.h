#pragma once
#include <Arduino.h>

namespace wifi_manager {

enum Mode { Connecting, Station, AccessPoint };

/// Connects to the stored network; without one, or when it does not answer, opens the access point of the setup (with the captive portal).
void begin();
/// Call from loop().
void loop();

Mode mode();
bool online();                // connected to a network (not only the access point)
bool accessPointActive();     // the setup network is up
String accessPointName();
String ssid();
String ip();                  // the address of the device on the network it is on (or of the access point)
int rssi();
String hostname();            // the name for mDNS
String mac();
String bssid();               // the access point the device is connected to

/// For the UI: starts a scan, or says what it has. @return -1 if still running, else the number of networks found (the list is in the arrays)
int scan(String ssids[], int rssis[], bool secured[], int max);

}  // namespace wifi_manager
