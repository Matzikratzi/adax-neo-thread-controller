# Adax Neo Basic controller – Rev C prototype

This KiCad project is a mechanically measured replacement-board prototype
for the Adax Neo Basic user-interface PCB. It keeps the original isolated power
board, triac and thermal protection.

## Status

The Rev C **schematic is suitable for a current-limited bench prototype**, but
the PCB is not yet released for fabrication. The board outline,
display body position, display height and button-axis positions are based on
measurements from the original board. The exact electrical footprint/pinout of
the KEM-4021-BSR display, the exact right-angle switch footprint and the mating
ribbon connector still require verification.

The files were initially generated with KiCad 9, but **KiCad 10.0 is the
project's target version**. Open and save them once with KiCad 10 before making
the next electrical revision; after that, do not save the project with an older
KiCad release. The current PCB is useful for:

- checking the 139.15 × 44.20 mm outline;
- printing a 1:1 mechanical template;
- checking display and button alignment in the plastic cover;
- reviewing the proposed placement of the ESP32-C6, power block and HEAT driver;
- bench-testing the complete low-voltage interface from USB before enabling
  power from the Adax ribbon.

Do not order assembled boards from this revision.

## Measured interface

| Ribbon conductor, red stripe = 1 | Function | Measurement |
|---:|---|---|
| 1 | GND | Reference used for live measurements |
| 2 | HEAT | 0 V off; 2.772 V on with original controller |
| 3 | NTC A | 10.2 kΩ to conductor 6 at room temperature |
| 4 | RTC backup | 2.538–2.550 V with original controller |
| 5 | Adax supply | 2.80–2.81 V |
| 6 | NTC B | Together with conductor 3 forms the NTC |

With the original controller disconnected, a 10 kΩ resistor from conductor 5
to conductor 2 turned on the heater at about 410 W. The voltage across the
10 kΩ resistor was 1.4–1.5 V, corresponding to about 140–150 µA. A final driver
should therefore source conductor 2 from conductor 5 and default to open/off.

## Mechanical coordinates

Coordinates are measured from the short end called `top` along X and from the
button-side long edge along Y.

- PCB: 139.15 × 44.20 mm, measured thickness 1.55 mm; specify 1.6 mm.
- Display body: X = 36.50…52.60 mm, Y = 6.70…26.90 mm.
- Display centre: X = 44.55 mm, Y = 16.80 mm.
- Display front: 8.6 mm above PCB underside, about 7.05 mm above PCB top.
- Button-axis X positions: 6, 32, 57, 82 and 108 mm.
- Button-axis height: approximately 5 mm above PCB underside.
- Button actuator: approximately 4 mm beyond the PCB edge.
- Ribbon connector rear face: 30 mm from the button-side board edge.
- Ribbon female-contact opening: approximately 8 mm.
- Ribbon outer contact centres: approximately 6.5 mm measured, consistent
  with six positions at 1.27 mm pitch (nominal span 6.35 mm).
- No mounting holes and no board cut-outs.
- Keep the final 3.0 mm at the lower short edge free of components on both
  sides; the plastic housing clamps the PCB there.
- Keep a 4.0 mm-wide transverse band centred 20.0 mm from the upper short edge
  free of components on both sides. It spans X = 18.0…22.0 mm in board-relative
  coordinates and clears plastic guide ribs.
- These zones are marked on both courtyard layers and `Cmts.User`. Treat them
  as routing keepouts too until physical fit testing confirms that copper under
  solder mask is harmless.

## Proposed electrical architecture

- ESP32-C6-MINI-1 for Matter over Thread.
- TPS61023 2.8 V to 3.3 V boost stage with 100 uF input bulk, 44 uF ceramic
  output capacitance and 470 uF low-ESR output bulk. The large capacitor helps
  with short radio bursts; it does not make an undersized average supply safe.
- USB 5 V development power through AP2112K-3.3. Separate normally-open
  `JP_USB_3V3` and `JP_ADAX_3V3` source-selection jumpers are provided. Never
  close both at the same time.
- NTC read by the ESP ADC using a new precision divider and RC filter.
- Active-high HEAT driver using a BC857 PNP high-side transistor controlled by
  a BC847 NPN, with the measured 10 kΩ source resistance and hardware fail-off
  biasing. GPIO23 low or high-impedance leaves HEAT off.
- Five buttons in the original positions: OK, plus, minus, left and right.
- OK is connected to a normal ESP GPIO, not directly to the ESP enable/reset
  pin. Firmware can therefore distinguish short and long presses and use a
  deliberate long press for restart, commissioning or another maintenance
  function.
- Four-pin I2C OLED interface on GPIO6/GPIO7. The visible aperture is 29 × 14 mm;
  the module itself may be larger and is connected through J2 so its exact
  mechanics do not change the controller electronics.

Espressif specifies a 3.0–3.6 V supply and recommends a source capable of at
least 500 mA for the ESP32-C6 module. The measured 2.8 V must not be connected
directly to the ESP module.

## Remaining measurements before fabrication

1. Load-test Adax conductor 5 while logging voltage, preferably with stepped
   loads and with a pulse load representative of the ESP32-C6.
2. Verify the selected OLED module's overall outline, mounting and height.
3. Confirm the selected Alps-compatible right-angle switch against a printed
   1:1 footprint before ordering.
4. Identify the exact family and lead geometry of the preliminary 6-position,
   1.27 mm ribbon connector, or choose a soldered-cable termination.
5. Check antenna clearance against the plastic cover and radiator metal.
6. Complete PCB placement/routing, ground pours, test points and production
   files, then run ERC/DRC in KiCad 10.

## Safe bring-up order

1. Leave both source jumpers open. Power the board from USB and close only
   `JP_USB_3V3`.
2. Confirm 3.3 V, OLED, buttons, NTC ADC and Thread radio operation.
3. With the Adax power board disconnected from mains, continuity-check ribbon
   orientation and verify that GPIO23 low and reset both leave HEAT open.
4. Test HEAT through a current-limited 2.8 V bench supply before connecting the
   radiator interface.
5. Load-test Adax pin 5 separately. Populate/close `JP_ADAX_3V3` only if 2.8 V
   remains within the agreed limit during startup and radio bursts; open
   `JP_USB_3V3` first.
