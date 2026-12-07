# Adax Matter thermostat firmware

First prototype firmware for the ESP32-C6-Zero controller.  It exposes a
standard Matter thermostat over Wi-Fi plus a second Matter temperature sensor
for the NTC next to the Adax sensor/heater.

The radiator is not electrically switched.  A 100 ohm resistor warms the
original Adax intake-air sensor.  Warming that sensor suppresses radiator heat;
turning the resistor off lets the unmodified Adax thermostat heat normally.

## Safety model

The Adax thermostat should remain set to its fallback temperature, initially
20 C.  The MOSFET gate has a 10k pulldown and GPIO2 is driven LOW before Matter
or Wi-Fi starts.

These conditions all turn the spoof heater **off**, returning control to Adax:

- ESP32 or USB supply failure
- either NTC reading invalid
- unsupported Matter operating mode
- local spoof sensor at or above 35 C

This prototype does not modify or connect to the radiator's 230/400 V section.

## Prototype wiring

| Function | Connection |
|---|---|
| Heater supply | 5V -> 100 ohm / 1 W -> 2N7000 drain |
| MOSFET | source -> GND |
| MOSFET control | GPIO2 -> 220 ohm -> gate |
| Gate fail-safe | gate -> 10k -> GND |
| Room NTC | 3V3 -> 10k 1% -> GPIO3 -> 10k B3950 NTC -> GND |
| Spoof NTC | 3V3 -> 10k 1% -> GPIO4 -> 10k B3950 NTC -> GND |
| ADC filtering | 100 nF from GPIO3 to GND and GPIO4 to GND |

The 100 ohm heater consumes about 50 mA / 0.25 W from 5 V.

## Arduino IDE

The sketch targets the current Arduino-ESP32 Matter API and ESP32-C6.

1. Install or update **esp32 by Espressif Systems** in Boards Manager.
2. Select the ESP32-C6-Zero-compatible board settings used for the Wi-Fi scan.
3. Set **USB CDC On Boot: Enabled**.
4. Set **Matter Network: Wi-Fi**, if that menu is shown.
5. Compile and upload
   `AdaxMatterThermostat/AdaxMatterThermostat.ino`.
6. Open Serial Monitor at 115200 baud.
7. Use the printed Matter QR/manual code to commission it in Home Assistant.

The C6 build uses BLE only during Matter commissioning; Home Assistant supplies
the 2.4 GHz Wi-Fi credentials.  No SSID or password is stored in this source.

Hold the BOOT button for at least five seconds to decommission/factory-reset the
Matter fabric.

## Current behaviour

- Two ADC channels are sampled at 2 kHz.
- Each one-second set of 2000 readings is averaged.
- The one-second temperature values use an IIR filter with alpha 0.10.
- Matter temperatures are published every ten seconds.
- Room regulation uses +/-0.25 C hysteresis.
- When heat must be blocked, the resistor is pulsed to regulate the local sensor
  around 30 C with +/-0.5 C hysteresis.
- Matter OFF means “suppress radiator”.
- Matter HEAT regulates to the Matter heating setpoint.
- The initial requested setpoint is 6 C.  If the endpoint/controller rejects
  6 C because of the common Matter 7 C heating minimum, firmware falls back to
  7 C and prints a warning.

## Before connecting the resistor to the Adax sensor

Test on the bench and confirm in Serial Monitor that:

1. both NTC readings are plausible,
2. warming either NTC makes its reported temperature rise,
3. GPIO2 is LOW during reset/startup,
4. the resistor warms only when `block yes` is printed,
5. the local temperature stabilises below the 35 C hard limit.

The constants at the top of the sketch are deliberately easy to tune after the
mechanical heater/sensor assembly has been measured.
