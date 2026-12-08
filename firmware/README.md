# Adax Matter thermostat firmware

Bench-prototype firmware for ESP32-C6-Zero. It exposes a standard Matter
thermostat over Wi-Fi, a second Matter temperature sensor, and a temporary HTTP
page for diagnostics and tuning.

The radiator is not electrically switched. A 100 ohm resistor warms the
original Adax intake-air sensor. Warming it suppresses radiator heat; turning
the resistor off lets the unmodified Adax thermostat heat normally.

## Safety model

Leave the Adax thermostat at its fallback temperature, initially 20 C. The
MOSFET gate has a 10k pulldown and GPIO2 is driven LOW before Matter or Wi-Fi
starts. Invalid sensors, unsupported mode, ESP/USB failure, or local temperature
at 35 C turns the spoof heater off and returns control to Adax.

This prototype does not connect to the radiator's 230/400 V section.

## Prototype wiring

| Function | Connection |
|---|---|
| Heater supply | 5V -> 100 ohm / 1 W -> 2N7000 drain |
| MOSFET | source -> GND |
| MOSFET control | GPIO2 -> 220 ohm -> gate |
| Gate fail-safe | gate -> 10k -> GND |
| Room NTC | 3V3 -> 10k 1% -> GPIO3 -> 10k B3950 NTC -> GND |
| Local NTC | 3V3 -> 10k 1% -> GPIO4 -> 10k B3950 NTC -> GND |
| Optional ADC filtering | 100 nF from GPIO3 to GND and GPIO4 to GND |

The 100 ohm heater consumes about 50 mA / 0.25 W from 5 V.

## Build and upload

1. Install/update **esp32 by Espressif Systems** in Arduino Boards Manager.
2. Select the ESP32-C6-Zero-compatible board settings used for Wi-Fi Scan.
3. Set **USB CDC On Boot: Enabled**.
4. Set **Matter Network: Wi-Fi**, if that menu is shown.
5. Open and upload `AdaxMatterThermostat/AdaxMatterThermostat.ino`.
6. Open Serial Monitor at 115200 baud.
7. Commission the printed Matter QR/manual code in Home Assistant.

Home Assistant supplies the 2.4 GHz Wi-Fi credentials during Matter
commissioning. No SSID or password is stored in the sketch. Hold BOOT for at
least five seconds to decommission the Matter fabric.

## Current simple measurement and control

- Each NTC is read exactly once per second with `analogReadMilliVolts()`.
- There is no averaging or digital filter yet.
- Matter temperatures and a serial status line are updated every ten seconds.
- Room regulation starts with +/-0.25 C hysteresis.
- The small resistor heater starts with a 30 C target and +/-0.5 C hysteresis.
- The fixed local hard limit is 35 C.
- Matter OFF means suppress radiator; HEAT regulates to the Matter setpoint.

## Temporary web page

After Wi-Fi commissioning, Serial Monitor prints an address such as
`http://192.168.1.123/`. Open it from a device on the same LAN. It displays both
temperatures, both ADC millivolt readings, Matter setpoint, block state and
heater state. It can temporarily change:

- Matter heating setpoint;
- room hysteresis;
- local heater target;
- local heater hysteresis.

Values are range-checked and deliberately not saved; restart restores defaults.
The page refreshes every five seconds. Set `ENABLE_DEBUG_WEB` to `false` after
development if the HTTP server is no longer wanted.

## Safe bench test

1. Initially leave the 100 ohm heater disconnected. Wire both NTC dividers and
   power only the ESP32-C6-Zero from USB.
2. Upload, commission Matter, and note the web address in Serial Monitor.
3. Confirm both ADC values are plausible and both temperatures rise when their
   respective NTC is warmed between the fingers.
4. Verify GPIO2/heater output is LOW during reset and startup.
5. Connect the MOSFET circuit and 100 ohm heater, but keep it physically away
   from the Adax sensor. Select a setpoint below room temperature so the page
   shows `Block radiator: yes`. Confirm the resistor warms and the local NTC
   reading responds.
6. Put the local NTC by the resistor and confirm heater cycling around the local
   target and that it always switches off before 35 C.
7. Only then mount the resistor and local NTC by the Adax intake sensor. Keep the
   original Adax setting at 20 C and verify suppression while watching both the
   web page and actual radiator power.

Do not leave the prototype unattended until its temperatures, fail-safe state,
mechanical mounting and behaviour after reset/network loss have been verified.
