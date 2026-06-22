// MqttService.cpp — ArduinoHA-based MQTT + Home Assistant integration.
#include "net/MqttService.h"

#include <ArduinoJson.h>
#include <WiFi.h>
#include <math.h>

#include "config/Config.h"
#include "core/SpaError.h"
#include "util/Log.h"

#define TAG "mqtt"

MqttService g_mqtt;

namespace {

// ArduinoHA callbacks are plain C function pointers (they cannot capture), so
// they route directly to the global controller.

void onSetpointCmd(HANumeric temp, HAHVAC* sender) {
  (void)sender;
  if (temp.isSet()) g_controller.setSetpointC(temp.toFloat());
}

void onModeCmd(HAHVAC::Mode mode, HAHVAC* sender) {
  (void)sender;
  g_controller.setHeatingEnabled(mode == HAHVAC::HeatMode);
}

void onPump1Cmd(int8_t index, HASelect* sender) {
  (void)sender;
  if (index >= 0) g_controller.setPump1Speed((uint8_t)index);
}

void onPump2Cmd(bool state, HASwitch* sender) {
  (void)sender;
  g_controller.setPump2(state);
}

void onLightCmd(bool state, HASwitch* sender) {
  (void)sender;
  g_controller.setLight(state);
}

void onOzoneCmd(bool state, HASwitch* sender) {
  (void)sender;
  g_controller.setOzoneManual(state);
}

void onCircCmd(bool state, HASwitch* sender) {
  (void)sender;
  g_controller.setCirculationManual(state);
}

}  // namespace

void MqttService::begin(SpaController* controller) {
  enabled_ = g_config.mqttEnabled && !g_config.mqttHost.isEmpty();
  if (!enabled_) {
    LOGI(TAG, "MQTT disabled");
    return;
  }
  controller_ = controller;

  // Unique device id derived from the MAC address.
  byte mac[6];
  WiFi.macAddress(mac);
  device_.setUniqueId(mac, sizeof(mac));

  deviceName_ = g_config.hostname;
  device_.setName(deviceName_.c_str());
  device_.setManufacturer("DIY");
  device_.setModel(controller->capabilities().model);
  device_.setSoftwareVersion(SPA_FW_VERSION);
  device_.enableSharedAvailability();
  device_.enableLastWill();

  discoveryPrefix_ = g_config.haDiscoveryPrefix;
  mqtt_.setDiscoveryPrefix(discoveryPrefix_.c_str());

  buildEntities(controller->capabilities());

  // ---- Generic MQTT layer (plain state/command topics) ----
  baseTopic_ = g_config.mqttBaseTopic;
  genericEnabled_ = !baseTopic_.isEmpty();
  if (genericEnabled_) {
    stateTopic_ = baseTopic_ + "/state";
    availTopic_ = baseTopic_ + "/availability";
    cmdSubTopic_ = baseTopic_ + "/cmd/#";
    heartbeatMs_ = (uint32_t)g_config.mqttHeartbeatSec * 1000UL;
    // JSON state is larger than PubSubClient's 256-byte default packet buffer.
    mqtt_.setBufferSize(768);
    mqtt_.onConnected(&MqttService::onMqttConnected);
    mqtt_.onMessage(&MqttService::onMqttMessage);
  }

  host_ = g_config.mqttHost;
  user_ = g_config.mqttUser;
  pass_ = g_config.mqttPassword;
  mqtt_.begin(host_.c_str(), g_config.mqttPort,
              user_.isEmpty() ? nullptr : user_.c_str(),
              pass_.isEmpty() ? nullptr : pass_.c_str());

  LOGI(TAG, "ArduinoHA started, broker=%s:%u, generic=%s", host_.c_str(),
       g_config.mqttPort, genericEnabled_ ? baseTopic_.c_str() : "off");
}

void MqttService::buildEntities(const SpaCapabilities& caps) {
  // ---- Climate (thermostat / heater) ----
  if (caps.hasHeater) {
    hvac_ = new HAHVAC("spa",
                       HAHVAC::TargetTemperatureFeature | HAHVAC::ModesFeature |
                           HAHVAC::ActionFeature,
                       HABaseDeviceType::PrecisionP1);
    hvac_->setName("Spa");
    hvac_->setTemperatureUnit(HAHVAC::CelsiusUnit);
    hvac_->setMinTemp(g_config.minSetpointC);
    hvac_->setMaxTemp(g_config.maxSetpointC);
    hvac_->setTempStep(0.5f);
    hvac_->setModes(HAHVAC::OffMode | HAHVAC::HeatMode);
    hvac_->onTargetTemperatureCommand(onSetpointCmd);
    hvac_->onModeCommand(onModeCmd);
  }

  // ---- Pump 1 (multi-speed) as a select ----
  if (caps.hasPump1) {
    pump1_ = new HASelect("spa_pump1");
    pump1_->setName("Pump 1");
    pump1_->setIcon("mdi:pump");
    pump1_->setOptions(caps.pump1Speeds >= 2 ? "Off;Low;High" : "Off;On");
    pump1_->onCommand(onPump1Cmd);
  }

  // ---- Pump 2 (switch) ----
  if (caps.hasPump2) {
    pump2_ = new HASwitch("spa_pump2");
    pump2_->setName("Pump 2");
    pump2_->setIcon("mdi:pump");
    pump2_->onCommand(onPump2Cmd);
  }

  // ---- Light (switch) ----
  if (caps.hasLight) {
    light_ = new HASwitch("spa_light");
    light_->setName("Light");
    light_->setIcon("mdi:lightbulb");
    light_->onCommand(onLightCmd);
  }

  // ---- Ozone (switch) ----
  if (caps.hasOzone) {
    ozone_ = new HASwitch("spa_ozone");
    ozone_->setName("Ozone");
    ozone_->setIcon("mdi:air-purifier");
    ozone_->onCommand(onOzoneCmd);
  }

  // ---- Circulation (switch) ----
  if (caps.hasCirculation) {
    circ_ = new HASwitch("spa_circulation");
    circ_->setName("Circulation");
    circ_->setIcon("mdi:pump");
    circ_->onCommand(onCircCmd);
  }

  // ---- Sensors ----
  waterTemp_ = new HASensorNumber("spa_water_temp", HABaseDeviceType::PrecisionP1);
  waterTemp_->setName("Water Temperature");
  waterTemp_->setDeviceClass("temperature");
  waterTemp_->setUnitOfMeasurement("°C");
  waterTemp_->setStateClass("measurement");

  heaterTemp_ = new HASensorNumber("spa_heater_temp", HABaseDeviceType::PrecisionP1);
  heaterTemp_->setName("Heater Temperature");
  heaterTemp_->setDeviceClass("temperature");
  heaterTemp_->setUnitOfMeasurement("°C");
  heaterTemp_->setStateClass("measurement");

  power_ = new HASensorNumber("spa_power", HABaseDeviceType::PrecisionP0);
  power_->setName("Power");
  power_->setDeviceClass("power");
  power_->setUnitOfMeasurement("W");
  power_->setStateClass("measurement");

  energy_ = new HASensorNumber("spa_energy", HABaseDeviceType::PrecisionP3);
  energy_->setName("Energy");
  energy_->setDeviceClass("energy");
  energy_->setUnitOfMeasurement("kWh");
  energy_->setStateClass("total_increasing");

  // ---- Binary sensors (faults) ----
  sensorFault_ = new HABinarySensor("spa_sensor_fault");
  sensorFault_->setName("Sensor Fault");
  sensorFault_->setDeviceClass("problem");

  flowFault_ = new HABinarySensor("spa_flow_fault");
  flowFault_->setName("Flow Fault");
  flowFault_->setDeviceClass("problem");

  overTemp_ = new HABinarySensor("spa_over_temp");
  overTemp_->setName("Over Temperature");
  overTemp_->setDeviceClass("problem");

  // ---- Active error (primary code title, or "OK") ----
  error_ = new HASensor("spa_error");
  error_->setName("Error");
  error_->setIcon("mdi:alert");
}

void MqttService::loop() {
  if (!enabled_) return;
  mqtt_.loop();

  // Heartbeat: periodically republish generic state so subscribers can detect
  // staleness (the retained "uptime" field stops advancing if the spa drops).
  // Disabled when heartbeatMs_ == 0 (config mqttHeartbeatSec = 0).
  if (genericEnabled_ && heartbeatMs_ > 0 && controller_ && mqtt_.isConnected()) {
    uint32_t now = millis();
    if (now - lastHeartbeatMs_ >= heartbeatMs_) {
      lastHeartbeatMs_ = now;
      publishGenericState(controller_->state());
    }
  }
}

bool MqttService::connected() const {
  return enabled_ && mqtt_.isConnected();
}

void MqttService::publishState(const SpaState& st) {
  if (!enabled_ || !mqtt_.isConnected()) return;

  if (hvac_) {
    if (!isnan(st.waterTempC)) hvac_->setCurrentTemperature(st.waterTempC);
    hvac_->setTargetTemperature(st.setpointC);
    hvac_->setMode(st.heatingEnabled ? HAHVAC::HeatMode : HAHVAC::OffMode);
    hvac_->setAction(st.heating
                         ? HAHVAC::HeatingAction
                         : (st.heatingEnabled ? HAHVAC::IdleAction
                                              : HAHVAC::OffAction));
  }
  if (pump1_) pump1_->setState((int8_t)st.pump1Speed);
  if (pump2_) pump2_->setState(st.pump2Speed > 0);
  if (light_) light_->setState(st.light);
  if (ozone_) ozone_->setState(st.ozone);
  if (circ_) circ_->setState(st.circulation);

  if (waterTemp_ && !isnan(st.waterTempC)) waterTemp_->setValue(st.waterTempC);
  if (heaterTemp_ && !isnan(st.heaterTempC)) heaterTemp_->setValue(st.heaterTempC);
  if (power_) power_->setValue((uint32_t)st.powerNowW);
  if (energy_) energy_->setValue((float)(st.energyWh / 1000.0));

  if (sensorFault_) sensorFault_->setState(st.sensorFault);
  if (flowFault_) flowFault_->setState(st.flowFault);
  if (overTemp_) overTemp_->setState(st.overTemp);

  if (error_) {
    error_->setValue(st.errorCount > 0 ? spaErrorTitle(st.errorCodes[0]) : "OK");
  }

  publishGenericState(st);
}

// ---------------------------------------------------------------------------
// Generic MQTT layer
// ---------------------------------------------------------------------------

void MqttService::onMqttConnected() {
  // Runs on every (re)connect; subscriptions must be re-established each time.
  if (!g_mqtt.genericEnabled_) return;
  g_mqtt.mqtt_.subscribe(g_mqtt.cmdSubTopic_.c_str());
  g_mqtt.mqtt_.publish(g_mqtt.availTopic_.c_str(), "online", true);
}

void MqttService::onMqttMessage(const char* topic, const uint8_t* payload,
                                uint16_t length) {
  if (!g_mqtt.genericEnabled_) return;
  String t(topic);
  const String prefix = g_mqtt.baseTopic_ + "/cmd/";
  if (!t.startsWith(prefix)) return;  // ignore HA + other internal topics

  const String leaf = t.substring(prefix.length());
  String value;
  value.reserve(length);
  for (uint16_t i = 0; i < length; i++) value += (char)payload[i];
  value.trim();

  g_mqtt.handleCommand(leaf, value);
}

namespace {

bool parseBool(const String& v) {
  String s = v;
  s.toLowerCase();
  return s == "1" || s == "on" || s == "true" || s == "yes" || s == "open";
}

}  // namespace

void MqttService::handleCommand(const String& leaf, const String& value) {
  LOGI(TAG, "cmd %s=%s", leaf.c_str(), value.c_str());

  if (leaf == "setpoint") {
    g_controller.setSetpointC(value.toFloat());
  } else if (leaf == "pump1") {
    String v = value;
    v.toLowerCase();
    uint8_t speed;
    if (v == "off" || v == "0") {
      speed = 0;
    } else if (v == "low" || v == "1" || v == "on") {
      speed = 1;
    } else if (v == "high" || v == "2") {
      speed = 2;
    } else {
      speed = (uint8_t)value.toInt();
    }
    g_controller.setPump1Speed(speed);
  } else if (leaf == "pump2") {
    g_controller.setPump2(parseBool(value));
  } else if (leaf == "light") {
    g_controller.setLight(parseBool(value));
  } else if (leaf == "heat") {
    g_controller.setHeatingEnabled(parseBool(value));
  } else if (leaf == "ozone") {
    g_controller.setOzoneManual(parseBool(value));
  } else if (leaf == "circulation") {
    g_controller.setCirculationManual(parseBool(value));
  } else if (leaf == "unit") {
    String v = value;
    v.toUpperCase();
    g_controller.setUseFahrenheit(v.startsWith("F"));
  } else if (leaf == "light_rgb") {
    // Expected "R,G,B" (0-255 each).
    int c1 = value.indexOf(',');
    int c2 = value.indexOf(',', c1 + 1);
    if (c1 > 0 && c2 > c1) {
      uint8_t r = (uint8_t)value.substring(0, c1).toInt();
      uint8_t g = (uint8_t)value.substring(c1 + 1, c2).toInt();
      uint8_t b = (uint8_t)value.substring(c2 + 1).toInt();
      g_controller.setLightColor(r, g, b);
    }
  } else {
    LOGW(TAG, "unknown cmd leaf: %s", leaf.c_str());
  }
}

void MqttService::publishGenericState(const SpaState& st) {
  if (!genericEnabled_) return;

  JsonDocument doc;
  if (!isnan(st.waterTempC)) doc["waterTempC"] = st.waterTempC;
  if (!isnan(st.heaterTempC)) doc["heaterTempC"] = st.heaterTempC;
  doc["setpointC"] = st.setpointC;
  doc["useFahrenheit"] = st.useFahrenheit;
  doc["pump1Speed"] = st.pump1Speed;
  doc["pump2"] = st.pump2Speed > 0;
  doc["circulation"] = st.circulation;
  doc["ozone"] = st.ozone;
  doc["light"] = st.light;
  doc["lightR"] = st.lightR;
  doc["lightG"] = st.lightG;
  doc["lightB"] = st.lightB;
  doc["heating"] = st.heating;
  doc["heatingEnabled"] = st.heatingEnabled;
  doc["sensorFault"] = st.sensorFault;
  doc["flowFault"] = st.flowFault;
  doc["overTemp"] = st.overTemp;
  doc["errorCode"] = st.errorCount > 0 ? st.errorCodes[0] : 0;
  doc["errorTitle"] = st.errorCount > 0 ? spaErrorTitle(st.errorCodes[0]) : "";
  JsonArray errs = doc["errors"].to<JsonArray>();
  for (uint8_t i = 0; i < st.errorCount; i++) errs.add(st.errorCodes[i]);
  doc["powerNowW"] = st.powerNowW;
  doc["energyWh"] = st.energyWh;
  doc["uptime"] = millis() / 1000;

  char buf[640];
  size_t n = serializeJson(doc, buf, sizeof(buf));
  if (n > 0 && n < sizeof(buf)) {
    mqtt_.publish(stateTopic_.c_str(), buf, true);
    lastHeartbeatMs_ = millis();
  }
}
