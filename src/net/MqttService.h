// MqttService.h — MQTT connectivity + Home Assistant integration.
//
// Built on the ArduinoHA library (dawidchyrzynski/home-assistant-integration),
// which owns the MQTT connection (via PubSubClient), emits correct HA discovery
// messages, and routes commands to per-entity callbacks. We map the spa's
// SpaState <-> ArduinoHA entities; the library handles topics, discovery, LWT
// and reconnection.
//
// In addition to Home Assistant, a generic MQTT layer publishes a JSON state
// document to "<baseTopic>/state" and subscribes to "<baseTopic>/cmd/#" so the
// spa can be controlled by any MQTT client (Node-RED, scripts, other panels).
// Both layers share the single ArduinoHA broker connection.
#pragma once

#include <Arduino.h>
#include <ArduinoHA.h>
#include <WiFiClient.h>

#include "core/SpaController.h"

class MqttService {
 public:
  void begin(SpaController* controller);
  void loop();

  bool connected() const;

  // Push the full spa state to the HA entities (called on every change).
  void publishState(const SpaState& st);

 private:
  // Create entities that match the driver's advertised capabilities.
  void buildEntities(const SpaCapabilities& caps);

  // ---- Generic (non-HA) MQTT layer ----
  // Static so they can be used as plain C function-pointer callbacks while
  // still reaching the singleton's members via the global g_mqtt instance.
  static void onMqttConnected();
  static void onMqttMessage(const char* topic, const uint8_t* payload,
                            uint16_t length);
  // Routes a "<baseTopic>/cmd/<leaf>" message to the controller.
  void handleCommand(const String& leaf, const String& value);
  // Serialise SpaState to JSON and publish it (retained) on the state topic.
  void publishGenericState(const SpaState& st);

  // NOTE: declaration order matters — net_ and device_ must exist before mqtt_,
  // and mqtt_ (the ArduinoHA singleton) must exist before any entity is created.
  WiFiClient net_;
  HADevice device_;
  HAMqtt mqtt_{net_, device_};

  // Backing strings that must outlive begin(): ArduinoHA stores raw pointers.
  String deviceName_;
  String host_;
  String user_;
  String pass_;
  String discoveryPrefix_;

  // Generic MQTT topics (persist for the program lifetime).
  String baseTopic_;
  String stateTopic_;
  String availTopic_;
  String cmdSubTopic_;

  // Controller handle + heartbeat timer for periodic generic-state republish.
  SpaController* controller_ = nullptr;
  uint32_t lastHeartbeatMs_ = 0;
  uint32_t heartbeatMs_ = 0;  // 0 disables the heartbeat (from config, sec*1000)

  // Entities — heap-allocated based on capabilities (nullptr if unsupported).
  HAHVAC* hvac_ = nullptr;
  HASelect* pump1_ = nullptr;
  HASwitch* pump2_ = nullptr;
  HASwitch* light_ = nullptr;
  HASwitch* ozone_ = nullptr;
  HASwitch* circ_ = nullptr;
  HASensorNumber* waterTemp_ = nullptr;
  HASensorNumber* heaterTemp_ = nullptr;
  HASensorNumber* power_ = nullptr;
  HASensorNumber* energy_ = nullptr;
  HABinarySensor* sensorFault_ = nullptr;
  HABinarySensor* flowFault_ = nullptr;
  HABinarySensor* overTemp_ = nullptr;
  HASensor* error_ = nullptr;

  bool enabled_ = false;
  bool genericEnabled_ = false;
};

extern MqttService g_mqtt;
