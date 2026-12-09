/*
 * Adax Neo Basic room thermostat - ESP32-C6-Zero bench prototype.
 *
 * Matter over Wi-Fi plus a temporary HTTP diagnostics/tuning page.
 * The Adax radiator remains unmodified and set to its own safe fallback
 * temperature (typically 20 C). This controller suppresses heating by warming
 * the Adax intake-air NTC with a 100 ohm resistor switched by a 2N7000.
 *
 * Hardware:
 *   GPIO2 -> 220 ohm -> 2N7000 gate; 10k gate-to-GND
 *   5V -> 100 ohm / 1 W heater -> 2N7000 drain; source -> GND
 *   3V3 -> 10k 1% -> GPIO3 -> room 10k B3950 NTC -> GND
 *   3V3 -> 10k 1% -> GPIO4 -> local 10k B3950 NTC -> GND
 *   100 nF from each ADC input to GND
 *
 * IMPORTANT: LOW on HEATER_PIN is the fail-safe state.
 */

#include <Arduino.h>
#include <Matter.h>
#include <WebServer.h>
#include <WiFi.h>
#include <math.h>

namespace hw {
constexpr uint8_t HEATER_PIN = 2;
constexpr uint8_t ROOM_NTC_PIN = 3;
constexpr uint8_t SPOOF_NTC_PIN = 4;
constexpr uint8_t RESET_BUTTON_PIN = BOOT_PIN;
}

namespace cfg {
constexpr uint32_t SERIAL_BAUD = 115200;
constexpr float ADC_SUPPLY_MV = 3300.0f;  // Measure 3V3 and tune if needed.
constexpr float FIXED_RESISTOR_OHM = 10000.0f;
constexpr float NTC_R25_OHM = 10000.0f;
constexpr float NTC_BETA_K = 3950.0f;
constexpr float NTC_T0_K = 25.0f + 273.15f;
constexpr float DEFAULT_SETPOINT_C = 6.0f;
constexpr float FALLBACK_SETPOINT_C = 7.0f;
constexpr float DEFAULT_ROOM_HYSTERESIS_C = 0.25f;
constexpr float DEFAULT_SPOOF_TARGET_C = 30.0f;
constexpr float DEFAULT_SPOOF_HYSTERESIS_C = 0.5f;
constexpr float SPOOF_HARD_LIMIT_C = 35.0f;
constexpr uint32_t SENSOR_INTERVAL_MS = 1000;
constexpr uint32_t MATTER_REPORT_INTERVAL_MS = 10000;
constexpr bool ENABLE_DEBUG_WEB = true;
}

MatterThermostat thermostat;
MatterTemperatureSensor spoofTemperature;
MatterButton resetButton;
WebServer webServer(80);

struct SensorState {
  uint32_t millivolts = 0;
  float temperatureC = NAN;
  bool valid = false;
};

SensorState roomSensor;
SensorState spoofSensor;

float roomHysteresisC = cfg::DEFAULT_ROOM_HYSTERESIS_C;
float spoofTargetC = cfg::DEFAULT_SPOOF_TARGET_C;
float spoofHysteresisC = cfg::DEFAULT_SPOOF_HYSTERESIS_C;
bool blockRadiator = false;
bool heaterOn = false;
bool webStarted = false;
uint32_t lastSensorMs = 0;
uint32_t lastMatterReportMs = 0;

static float millivoltsToTemperatureC(float millivolts) {
  if (!(millivolts > 1.0f && millivolts < cfg::ADC_SUPPLY_MV - 1.0f)) {
    return NAN;
  }

  const float resistance = cfg::FIXED_RESISTOR_OHM * millivolts /
                           (cfg::ADC_SUPPLY_MV - millivolts);
  if (!(resistance > 100.0f && resistance < 1000000.0f)) {
    return NAN;
  }

  const float invT = (1.0f / cfg::NTC_T0_K) +
                     logf(resistance / cfg::NTC_R25_OHM) / cfg::NTC_BETA_K;
  return (1.0f / invT) - 273.15f;
}

static void readSensor(uint8_t pin, SensorState &sensor) {
  sensor.millivolts = analogReadMilliVolts(pin);  // Deliberately one sample.
  const float measured = millivoltsToTemperatureC(sensor.millivolts);
  sensor.valid = isfinite(measured) && measured >= -40.0f && measured <= 100.0f;
  sensor.temperatureC = sensor.valid ? measured : NAN;
}

static void sampleSensors() {
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - lastSensorMs) < cfg::SENSOR_INTERVAL_MS) {
    return;
  }
  lastSensorMs = now;
  readSensor(hw::ROOM_NTC_PIN, roomSensor);
  readSensor(hw::SPOOF_NTC_PIN, spoofSensor);
}

static void setHeater(bool on) {
  heaterOn = on;
  digitalWrite(hw::HEATER_PIN, on ? HIGH : LOW);
}

static void updateControl() {
  // Fail warm: invalid sensors turn the spoof heater off and return control
  // to the unmodified Adax thermostat.
  if (!roomSensor.valid || !spoofSensor.valid) {
    blockRadiator = false;
    setHeater(false);
    return;
  }

  const auto mode = thermostat.getMode();
  if (mode == MatterThermostat::THERMOSTAT_MODE_OFF) {
    blockRadiator = true;
  } else if (mode == MatterThermostat::THERMOSTAT_MODE_HEAT) {
    const float setpoint = thermostat.getHeatingSetpoint();
    if (roomSensor.temperatureC <= setpoint - roomHysteresisC) {
      blockRadiator = false;
    } else if (roomSensor.temperatureC >= setpoint + roomHysteresisC) {
      blockRadiator = true;
    }
  } else {
    blockRadiator = false;
  }

  if (!blockRadiator) {
    setHeater(false);
    return;
  }

  if (spoofSensor.temperatureC >= cfg::SPOOF_HARD_LIMIT_C) {
    setHeater(false);
  } else if (spoofSensor.temperatureC <= spoofTargetC - spoofHysteresisC) {
    setHeater(true);
  } else if (spoofSensor.temperatureC >= spoofTargetC + spoofHysteresisC) {
    setHeater(false);
  }
}

static String temperatureText(const SensorState &sensor) {
  return sensor.valid ? String(sensor.temperatureC, 2) : String("invalid");
}

static void sendWebPage(const String &message = String()) {
  String page;
  page.reserve(2500);
  page += F("<!doctype html><html><head><meta charset='utf-8'>"
            "<meta name='viewport' content='width=device-width'>"
            "<meta http-equiv='refresh' content='5'>"
            "<title>Adax thermostat</title>"
            "<style>body{font-family:sans-serif;max-width:42rem;margin:2rem auto;"
            "padding:0 1rem}table{border-collapse:collapse}td{padding:.25rem 1rem .25rem 0}"
            "input{width:7rem}button{margin-top:1rem;padding:.5rem 1rem}</style>"
            "</head><body><h1>Adax thermostat</h1>");
  if (message.length()) {
    page += F("<p><b>"); page += message; page += F("</b></p>");
  }
  page += F("<table>");
  page += F("<tr><td>Room</td><td>"); page += temperatureText(roomSensor);
  page += F(" C (ADC "); page += roomSensor.millivolts; page += F(" mV)</td></tr>");
  page += F("<tr><td>Local sensor</td><td>"); page += temperatureText(spoofSensor);
  page += F(" C (ADC "); page += spoofSensor.millivolts; page += F(" mV)</td></tr>");
  page += F("<tr><td>Matter setpoint</td><td>");
  page += String(thermostat.getHeatingSetpoint(), 2); page += F(" C</td></tr>");
  page += F("<tr><td>Block radiator</td><td>"); page += blockRadiator ? "yes" : "no";
  page += F("</td></tr><tr><td>Small heater</td><td>"); page += heaterOn ? "on" : "off";
  page += F("</td></tr><tr><td>Hard limit</td><td>35.00 C</td></tr></table>");

  page += F("<h2>Temporary tuning</h2><form action='/settings' method='post'>"
            "<p><label>Setpoint C <input name='setpoint' type='number' step='0.1' value='");
  page += String(thermostat.getHeatingSetpoint(), 2);
  page += F("'></label></p><p><label>Room hysteresis C <input name='room_hyst' "
            "type='number' min='0.05' max='5' step='0.05' value='");
  page += String(roomHysteresisC, 2);
  page += F("'></label></p><p><label>Local target C <input name='spoof_target' "
            "type='number' min='20' max='34' step='0.1' value='");
  page += String(spoofTargetC, 2);
  page += F("'></label></p><p><label>Local hysteresis C <input name='spoof_hyst' "
            "type='number' min='0.1' max='5' step='0.1' value='");
  page += String(spoofHysteresisC, 2);
  page += F("'></label></p><button type='submit'>Apply</button></form>"
            "<p>Settings are intentionally lost at restart.</p></body></html>");
  webServer.send(200, "text/html; charset=utf-8", page);
}

static bool readBoundedArg(const char *name, float minimum, float maximum,
                           float &destination) {
  if (!webServer.hasArg(name)) return false;
  const float value = webServer.arg(name).toFloat();
  if (!isfinite(value) || value < minimum || value > maximum) return false;
  destination = value;
  return true;
}

static void handleSettings() {
  float setpoint = thermostat.getHeatingSetpoint();
  bool ok = readBoundedArg("setpoint", 5.0f, 35.0f, setpoint);
  ok &= readBoundedArg("room_hyst", 0.05f, 5.0f, roomHysteresisC);
  ok &= readBoundedArg("spoof_target", 20.0f, 34.0f, spoofTargetC);
  ok &= readBoundedArg("spoof_hyst", 0.1f, 5.0f, spoofHysteresisC);
  if (ok) ok = thermostat.setHeatingSetpoint(setpoint);
  if (!ok) {
    webServer.send(400, "text/plain", "Invalid or rejected setting");
    return;
  }
  // Redirect so the five-second page refresh does not repeat the POST.
  webServer.sendHeader("Location", "/", true);
  webServer.send(303, "text/plain", "Settings applied");
}

static void startWebServerIfReady() {
  if (!cfg::ENABLE_DEBUG_WEB || webStarted || WiFi.status() != WL_CONNECTED) return;
  webServer.on("/", HTTP_GET, []() { sendWebPage(); });
  webServer.on("/settings", HTTP_POST, handleSettings);
  webServer.onNotFound([]() { webServer.send(404, "text/plain", "Not found"); });
  webServer.begin();
  webStarted = true;
  Serial.print("Debug web page: http://");
  Serial.print(WiFi.localIP());
  Serial.println("/");
}

static void publishMatterTemperatures() {
  if (roomSensor.valid && spoofSensor.valid) {
    thermostat.setLocalTemperature(roomSensor.temperatureC);
    spoofTemperature.setTemperature(spoofSensor.temperatureC);
  }
  Serial.printf("Room %s C (%lu mV), local %s C (%lu mV), setpoint %.2f C, "
                "block %s, heater %s\n",
                temperatureText(roomSensor).c_str(), roomSensor.millivolts,
                temperatureText(spoofSensor).c_str(), spoofSensor.millivolts,
                thermostat.getHeatingSetpoint(), blockRadiator ? "yes" : "no",
                heaterOn ? "on" : "off");
}

void setup() {
  pinMode(hw::HEATER_PIN, OUTPUT);
  setHeater(false);
  Serial.begin(cfg::SERIAL_BAUD);
  delay(200);
  Serial.println("\nAdax Matter thermostat starting");

  analogReadResolution(12);
  analogSetPinAttenuation(hw::ROOM_NTC_PIN, ADC_11db);
  analogSetPinAttenuation(hw::SPOOF_NTC_PIN, ADC_11db);
  resetButton.begin(hw::RESET_BUTTON_PIN);

  if (!Matter.selectNetwork(MATTER_NETWORK_WIFI))
    Serial.println("Could not select Matter over Wi-Fi");
  if (!thermostat.begin(MatterThermostat::THERMOSTAT_SEQ_OP_HEATING,
                        MatterThermostat::THERMOSTAT_AUTO_MODE_DISABLED))
    Serial.println("Could not create Matter thermostat endpoint");
  if (!spoofTemperature.begin(0.0))
    Serial.println("Could not create local-temperature endpoint");

  // Arduino-ESP32 3.3.x exposes Matter.begin() as void. The optional
  // matterSetExampleIdentity() helper exists only in newer core versions.
  Matter.begin();
  matterWaitUntilReady();

  thermostat.setMode(MatterThermostat::THERMOSTAT_MODE_HEAT);
  if (!thermostat.setHeatingSetpoint(cfg::DEFAULT_SETPOINT_C)) {
    Serial.println("6 C rejected; using 7 C until limits are adjusted");
    thermostat.setHeatingSetpoint(cfg::FALLBACK_SETPOINT_C);
  }
  lastSensorMs = millis() - cfg::SENSOR_INTERVAL_MS;  // First reading now.
  startWebServerIfReady();
}

void loop() {
  matterRestartIfNoFabric();
  startWebServerIfReady();
  if (webStarted) webServer.handleClient();

  sampleSensors();
  updateControl();

  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - lastMatterReportMs) >=
      cfg::MATTER_REPORT_INTERVAL_MS) {
    lastMatterReportMs = now;
    publishMatterTemperatures();
  }

  matterButtonEvent_t event;
  while ((event = resetButton.poll()) != MATTER_BUTTON_NONE) {
    if (event == MATTER_BUTTON_LONG_HOLD) {
      setHeater(false);
      Serial.println("Factory-resetting Matter commissioning");
      Matter.decommission();
    }
  }
  delay(1);
}
