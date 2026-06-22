// WifiManager.cpp
#include "net/WifiManager.h"

#include <WiFi.h>

#include "config/Config.h"
#include "util/Log.h"

#define TAG "wifi"

namespace {
constexpr uint32_t kStationTimeoutMs = 15000;
constexpr uint32_t kRetryIntervalMs = 60000;  // retry station while in AP mode
constexpr byte kDnsPort = 53;
}  // namespace

WifiManager g_wifi;

void WifiManager::begin() {
  WiFi.persistent(false);
  WiFi.setHostname(g_config.hostname.c_str());

  if (g_config.wifiSsid.length() > 0 && connectStation(kStationTimeoutMs)) {
    mode_ = Mode::Station;
    LOGI(TAG, "connected, IP=%s", WiFi.localIP().toString().c_str());
  } else {
    startAccessPoint();
  }
}

bool WifiManager::connectStation(uint32_t timeoutMs) {
  LOGI(TAG, "connecting to '%s'", g_config.wifiSsid.c_str());
  WiFi.mode(WIFI_STA);
  WiFi.begin(g_config.wifiSsid.c_str(), g_config.wifiPassword.c_str());

  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - start > timeoutMs) {
      LOGW(TAG, "station connect timed out");
      return false;
    }
    delay(250);
  }
  return true;
}

void WifiManager::startAccessPoint() {
  LOGW(TAG, "starting AP '%s'", g_config.apSsid.c_str());
  WiFi.mode(WIFI_AP);
  WiFi.softAP(g_config.apSsid.c_str(), g_config.apPassword.c_str());
  delay(100);
  IPAddress apIp = WiFi.softAPIP();
  LOGI(TAG, "AP IP=%s", apIp.toString().c_str());

  // Captive portal: resolve every hostname to the AP IP.
  dnsServer_.setErrorReplyCode(DNSReplyCode::NoError);
  dnsServer_.start(kDnsPort, "*", apIp);
  dnsActive_ = true;
  mode_ = Mode::AccessPoint;
}

void WifiManager::loop() {
  if (dnsActive_) {
    dnsServer_.processNextRequest();
  }

  if (mode_ == Mode::Station && WiFi.status() != WL_CONNECTED) {
    LOGW(TAG, "station link lost");
    mode_ = Mode::Disconnected;
  }

  // While not connected as station, periodically retry joining the network.
  if (mode_ != Mode::Station && g_config.wifiSsid.length() > 0) {
    uint32_t now = millis();
    if (now - lastRetryMs_ > kRetryIntervalMs) {
      lastRetryMs_ = now;
      LOGI(TAG, "retrying station connection");
      if (connectStation(8000)) {
        if (dnsActive_) {
          dnsServer_.stop();
          dnsActive_ = false;
        }
        WiFi.softAPdisconnect(true);
        mode_ = Mode::Station;
        LOGI(TAG, "reconnected, IP=%s", WiFi.localIP().toString().c_str());
      }
    }
  }
}

bool WifiManager::isStationConnected() const {
  return mode_ == Mode::Station && WiFi.status() == WL_CONNECTED;
}

String WifiManager::ipAddress() const {
  if (mode_ == Mode::Station) return WiFi.localIP().toString();
  if (mode_ == Mode::AccessPoint) return WiFi.softAPIP().toString();
  return "0.0.0.0";
}
