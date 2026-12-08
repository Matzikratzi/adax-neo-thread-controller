/*
 * Adax Neo Basic room thermostat
 *
 * Matter over Wi-Fi thermostat for ESP32-C6-Zero.
 * The Adax radiator remains unmodified and set to its own safe fallback
 * temperature (typically 20 C).  This controller suppresses heating by warming
 * the Adax intake-air NTC with a 100 ohm resistor switched by a 2N7000.
 *
 * Hardware (prototype):
 *   GPIO2 -> 220 ohm -> 2N7000 gate; 10k gate-to-GND
 *   5V -> 100 ohm / 1 W heater -> 2N7000 drain; source -> GND
 *   3V3 -> 10k 1% -> GPIO3 -> room 10k B3950 NTC -> GND
 *   3V3 -> 10k 1% -> GPIO4 -> spoof 10k B3950 NTC -> GND
 *   100 nF from each ADC input to GND
 *
 * IMPORTANT: LOW on HEATER_PIN is the fail-safe state.  A dead controller,
 * broken sensor or missing USB supply leaves the Adax thermostat in control.
 */

#include <Arduino.h>
#include <Matter.h>
#include <math.h>

namespace hw {
constexpr uint8_t HEATER_PIN = 2;
constexpr uint8_t ROOM_NTC_PIN = 3;
constexpr uint8_t SPOOF_NTC_PIN = 4;
constexpr uint8_t RESET_BUTTON_PIN = BOOT_PIN;
}

namespace cfg {
constexpr uint32_t SERIAL_BAUD = 115200;

// ADC and thermistors
constexpr float ADC_SUPPLY_MV = 3300.0f;  // Measure 3V3 and tune if needed.
constexpr uint16_t SAMPLES_PER_SECOND = 2000;
constexpr uint32_t SAMPLE_INTERVAL_US = 1000000UL / SAMPLES_PER_SECOND;
constexpr float FIXED_RESISTOR_OHM = 10000.0f;
constexpr float NTC_R25_OHM = 10000.0f;
constexpr float NTC_BETA_K = 3950.0f;
constexpr float NTC_T0_K = 25.0f + 273.15f;
constexpr float FILTER_ALPHA = 0.10f;

// Room regulation
constexpr float DEFAULT_SETPOINT_C = 6.0f;
constexpr float FALLBACK_SETPOINT_C = 7.0f;
constexpr float ROOM_HYSTERESIS_C = 0.25f;

// The local NTC regulates the little spoof heater around this temperature.
// Tune after measuring the real mechanical arrangement.
constexpr float SPOOF_TARGET_C = 30.0f;
constexpr float SPOOF_HYSTERESIS_C = 0.5f;
constexpr float SPOOF_HARD_LIMIT_C = 35.0f;

constexpr uint32_t MATTER_REPORT_INTERVAL_MS = 10000;
}

MatterThermostat thermostat;
MatterTemperatureSensor spoofTemperature;
MatterButton resetButton;

struct SensorState {
  uint64_t sum = 0;
  uint16_t count = 0;
  float temperatureC = NAN;
  bool valid = false;
};

SensorState roomSensor;
SensorState spoofSensor;

bool blockRadiator = false;
bool heaterOn = false;
uint32_t lastSampleUs = 0;
uint32_t lastMatterReportMs = 0;

static float millivoltsToTemperatureC(float millivolts) {
  // Divider: 3V3 -- fixed 10k -- ADC -- NTC -- GND.
  // analogReadMilliVolts() applies the ESP32-C6 ADC calibration.  A raw
  // 0..4095 value must NOT be treated as 0..3.3 V at 11 dB attenuation.
  if (!(millivolts > 1.0f &&
        millivolts < cfg::ADC_SUPPLY_MV - 1.0f)) {
    return NAN;
  }

  const float resistance =
    cfg::FIXED_RESISTOR_OHM * millivolts /
    (cfg::ADC_SUPPLY_MV - millivolts);
  if (!(resistance > 100.0f && resistance < 1000000.0f)) {
    return NAN;
  }

  const float invT =
    (1.0f / cfg::NTC_T0_K) +
    (logf(resistance / cfg::NTC_R25_OHM) / cfg::NTC_BETA_K);
  return (1.0f / invT) - 273.15f;
}

static void finishSecond(SensorState &sensor) {
  const float meanMillivolts =
    static_cast<float>(sensor.sum) / sensor.count;
  const float measured = millivoltsToTemperatureC(meanMillivolts);

  sensor.sum = 0;
  sensor.count = 0;

  if (!isfinite(measured) || measured < -40.0f || measured > 100.0f) {
    sensor.valid = false;
    return;
  }

  if (!sensor.valid) {
    sensor.temperatureC = measured;
  } else {
    sensor.temperatureC +=
      cfg::FILTER_ALPHA * (measured - sensor.temperatureC);
  }
  sensor.valid = true;
}

static void sampleSensors() {
  const uint32_t now = micros();
  if (static_cast<uint32_t>(now - lastSampleUs) < cfg::SAMPLE_INTERVAL_US) {
    return;
  }
  lastSampleUs += cfg::SAMPLE_INTERVAL_US;

  roomSensor.sum += analogReadMilliVolts(hw::ROOM_NTC_PIN);
  spoofSensor.sum += analogReadMilliVolts(hw::SPOOF_NTC_PIN);
  roomSensor.count++;
  spoofSensor.count++;

  if (roomSensor.count >= cfg::SAMPLES_PER_SECOND) {
    finishSecond(roomSensor);
    finishSecond(spoofSensor);
  }
}

static void setHeater(bool on) {
  heaterOn = on;
  digitalWrite(hw::HEATER_PIN, on ? HIGH : LOW);
}

static void updateControl() {
  // Fail warm: without two plausible sensor values the spoof heater is off,
  // allowing the Adax thermostat to heat using its own 20 C setting.
  if (!roomSensor.valid || !spoofSensor.valid) {
    blockRadiator = false;
    setHeater(false);
    return;
  }

  const auto mode = thermostat.getMode();

  if (mode == MatterThermostat::THERMOSTAT_MODE_OFF) {
    // Matter OFF means suppress the radiator.
    blockRadiator = true;
  } else if (mode == MatterThermostat::THERMOSTAT_MODE_HEAT) {
    const float setpoint = thermostat.getHeatingSetpoint();

    if (roomSensor.temperatureC <= setpoint - cfg::ROOM_HYSTERESIS_C) {
      blockRadiator = false;
    } else if (roomSensor.temperatureC >= setpoint + cfg::ROOM_HYSTERESIS_C) {
      blockRadiator = true;
    }
  } else {
    // Unsupported Matter mode: safest behaviour for the building is Adax local
    // control, not indefinite suppression.
    blockRadiator = false;
  }

  if (!blockRadiator) {
    setHeater(false);
    return;
  }

  // Hard thermal protection has priority.
  if (spoofSensor.temperatureC >= cfg::SPOOF_HARD_LIMIT_C) {
    setHeater(false);
    return;
  }

  // Slow bang-bang regulation of the small resistor heater.
  if (spoofSensor.temperatureC <=
      cfg::SPOOF_TARGET_C - cfg::SPOOF_HYSTERESIS_C) {
    setHeater(true);
  } else if (spoofSensor.temperatureC >=
             cfg::SPOOF_TARGET_C + cfg::SPOOF_HYSTERESIS_C) {
    setHeater(false);
  }
}

static void publishMatterTemperatures() {
  if (!roomSensor.valid || !spoofSensor.valid) {
    return;
  }

  thermostat.setLocalTemperature(roomSensor.temperatureC);
  spoofTemperature.setTemperature(spoofSensor.temperatureC);

  Serial.printf(
    "Room %.2f C, spoof %.2f C, setpoint %.2f C, block %s, heater %s\n",
    roomSensor.temperatureC,
    spoofSensor.temperatureC,
    thermostat.getHeatingSetpoint(),
    blockRadiator ? "yes" : "no",
    heaterOn ? "on" : "off"
  );
}

void setup() {
  pinMode(hw::HEATER_PIN, OUTPUT);
  setHeater(false);  // Must happen before network or Matter startup.

  Serial.begin(cfg::SERIAL_BAUD);
  delay(200);
  Serial.println("\nAdax Matter thermostat starting");

  analogReadResolution(12);
  analogSetPinAttenuation(hw::ROOM_NTC_PIN, ADC_11db);
  analogSetPinAttenuation(hw::SPOOF_NTC_PIN, ADC_11db);

  resetButton.begin(hw::RESET_BUTTON_PIN);

  // On ESP32-C6 the Arduino Matter image supports Wi-Fi and BLE
  // commissioning. Network selection must precede endpoint creation.
  if (!Matter.selectNetwork(MATTER_NETWORK_WIFI)) {
    Serial.println("Could not select Matter over Wi-Fi");
  }

  if (!thermostat.begin(
        MatterThermostat::THERMOSTAT_SEQ_OP_HEATING,
        MatterThermostat::THERMOSTAT_AUTO_MODE_DISABLED)) {
    Serial.println("Could not create Matter thermostat endpoint");
  }

  if (!spoofTemperature.begin(0.0)) {
    Serial.println("Could not create spoof-temperature endpoint");
  }

  matterSetExampleIdentity("Adax Thermostat");

  if (!Matter.begin()) {
    Serial.println("Matter stack failed to start");
    while (true) {
      delay(1000);
    }
  }

  matterWaitUntilReady();

  thermostat.setMode(MatterThermostat::THERMOSTAT_MODE_HEAT);
  if (!thermostat.setHeatingSetpoint(cfg::DEFAULT_SETPOINT_C)) {
    // Some Matter controllers/endpoints enforce the common 7 C minimum.
    Serial.println("6 C rejected; using 7 C until limits are adjusted");
    thermostat.setHeatingSetpoint(cfg::FALLBACK_SETPOINT_C);
  }

  lastSampleUs = micros();
}

void loop() {
  matterRestartIfNoFabric();
  sampleSensors();

  // Control is local and is evaluated continuously; Matter is only the user
  // interface and does not sit in the safety/control loop.
  updateControl();

  const uint32_t nowMs = millis();
  if (static_cast<uint32_t>(nowMs - lastMatterReportMs) >=
      cfg::MATTER_REPORT_INTERVAL_MS) {
    lastMatterReportMs = nowMs;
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
