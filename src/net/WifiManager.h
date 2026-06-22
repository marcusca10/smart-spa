// WifiManager.h — Station connection with access-point fallback + captive portal.
//
// Behaviour:
//   * Try to join the configured WiFi network (station mode).
//   * If that fails within a timeout, start a self-hosted AP and a captive
//     portal so the spa can always be configured/operated without a network.
//   * Keep retrying the station connection in the background while in AP mode.
#pragma once

#include <Arduino.h>
#include <DNSServer.h>

class WifiManager {
 public:
  enum class Mode { Disconnected, Station, AccessPoint };

  void begin();
  void loop();

  bool isStationConnected() const;
  Mode mode() const { return mode_; }
  String ipAddress() const;

 private:
  bool connectStation(uint32_t timeoutMs, bool keepAp = false);
  void startAccessPoint();

  Mode mode_ = Mode::Disconnected;
  DNSServer dnsServer_;
  bool dnsActive_ = false;
  uint32_t lastRetryMs_ = 0;
};

extern WifiManager g_wifi;
