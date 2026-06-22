// WifiManager.cpp
#include "net/WifiManager.h"

#include <WiFi.h>
#include <esp_wifi.h>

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

  // Force the WiFi driver to initialise, then widen the allowed channel set to
  // 1-13. The default country policy only scans/joins channels 1-11, so APs on
  // channel 12/13 (common outside North America) are invisible -> NO_AP_FOUND
  // and empty scans even for valid 2.4 GHz networks.
  WiFi.mode(WIFI_STA);
  wifi_country_t country = {};
  country.cc[0] = '0';
  country.cc[1] = '1';  // "01" = worldwide regulatory domain
  country.cc[2] = 0;
  country.schan = 1;
  country.nchan = 13;
  country.policy = WIFI_COUNTRY_POLICY_MANUAL;
  esp_wifi_set_country(&country);

  if (g_config.wifiSsid.length() > 0 && connectStation(kStationTimeoutMs)) {
    mode_ = Mode::Station;
    LOGI(TAG, "connected, IP=%s", WiFi.localIP().toString().c_str());
  } else {
    startAccessPoint();
  }
}

bool WifiManager::connectStation(uint32_t timeoutMs, bool keepAp) {
  LOGI(TAG, "connecting to '%s'", g_config.wifiSsid.c_str());
  // Keep the AP up during background retries (WIFI_AP_STA); a plain WIFI_STA
  // switch would tear down the fallback AP and the captive portal with it.
  WiFi.mode(keepAp ? WIFI_AP_STA : WIFI_STA);
  // Disable the driver's own auto-reconnect: otherwise a wrong/absent SSID
  // triggers a non-stop NO_AP_FOUND storm that keeps the radio busy and
  // destabilises the fallback AP (and blocks scanning).
  WiFi.setAutoReconnect(false);
  WiFi.begin(g_config.wifiSsid.c_str(), g_config.wifiPassword.c_str());

  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - start > timeoutMs) {
      LOGW(TAG, "station connect timed out");
      // Stop the half-open connection so the driver doesn't keep retrying the
      // bad SSID in the background; keep the STA interface up for scanning.
      WiFi.disconnect(/*wifioff=*/false, /*eraseap=*/true);
      return false;
    }
    delay(250);
  }
  return true;
}

void WifiManager::startAccessPoint() {
  LOGW(TAG, "starting AP '%s'", g_config.apSsid.c_str());
  // AP_STA (not plain AP) so the station interface stays powered: the setup UI
  // needs it to scan for nearby networks. It won't auto-join anything since we
  // never call WiFi.begin() here.
  WiFi.mode(WIFI_AP_STA);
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
  // Skip retries while someone is connected to the setup AP: a retry blocks
  // for several seconds and would stall the captive portal mid-reconfigure.
  if (mode_ != Mode::Station && g_config.wifiSsid.length() > 0 &&
      WiFi.softAPgetStationNum() == 0) {
    uint32_t now = millis();
    if (now - lastRetryMs_ > kRetryIntervalMs) {
      lastRetryMs_ = now;
      LOGI(TAG, "retrying station connection");
      if (connectStation(8000, /*keepAp=*/true)) {
        if (dnsActive_) {
          dnsServer_.stop();
          dnsActive_ = false;
        }
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_STA);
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
