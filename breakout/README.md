# Adax ribbon breakout

Passive breakout board for safely reaching the six low-voltage conductors in
the Adax Neo Basic controller ribbon. It does not connect to the heater's mains
terminals and contains no active circuitry.

## Connector

J1 is drawn for Hirose `DF13A-6P-1.25H(51)`, a six-position, 1.25 mm pitch,
right-angle SMT header. The measured 6.5 mm outer-contact span and 12.65 mm
overall connector width closely match the nominal 6.25 mm and 12.15 mm.

The ribbon housing should be verified against a purchased connector before a
PCB order. Check pin 1 with continuity while the radiator is completely
disconnected; do not rely on cable colour alone.

## Connections

| Pin | Label | Measured/proposed function |
|---:|---|---|
| 1 | GND | Low-voltage reference |
| 2 | HEAT | Heater command input |
| 3 | NTC_A | Temperature sensor end A |
| 4 | BACKUP | RTC/backup node; leave unloaded |
| 5 | 2V8 | Isolated low-voltage supply under test |
| 6 | NTC_B | Temperature sensor end B |

Every conductor is available both on a large hook-friendly test pad `TP1…TP6`
and on the 2.54 mm header `J2`. The board is entirely passive. Connect external
load resistors only between TP5 and TP1, one value at a time.

## Safety

Prepare and change all connections with the radiator de-energized. During a
powered test, the radiator's mains compartment must remain closed and
inaccessible. This board does not make the 400 V parts safe to touch.

