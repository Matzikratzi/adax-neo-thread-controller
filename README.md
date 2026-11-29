# Adax Neo Basic controller – Rev B

This KiCad project is the first mechanically measured replacement-board study
for the Adax Neo Basic user-interface PCB. It keeps the original isolated power
board, triac and thermal protection.

## Status

This revision is intentionally **not fabrication-ready**. The board outline,
display body position, display height and button-axis positions are based on
measurements from the original board. All five populated switch footprints use
Alps Alpine drawing 14 for SKHHLUA010/SKHHLVA010/SKHHLWA010, with SKHHLVA010
as the preferred 1.57 N candidate. Its fit against the original plastic must
still be checked with a real sample. The KEM-4021-BSR display pinout and the
remaining electrical design also require verification.

The files were initially generated with KiCad 9, but **KiCad 10.0 is the
project's target version**. Open and save them once with KiCad 10 before making
the next electrical revision; after that, do not save the project with an older
KiCad release. The current PCB is useful for:

- checking the 139.15 × 44.20 mm outline;
- printing a 1:1 mechanical template;
- checking display and button alignment in the plastic cover;
- reviewing the proposed placement of the ESP32-C6, power block and HEAT driver.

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
- Visible OLED window in the plastic: 14.0 mm along board X and 29.0 mm
  along board Y, centred at X = 44.55 mm, Y = 16.80 mm. In board-relative
  coordinates the visible area is X = 37.55…51.55 mm and Y = 2.30…31.30 mm.
  This is an optical aperture, not the OLED module outline; the glass and
  module PCB may extend behind the plastic.
- Display front: 8.6 mm above PCB underside, about 7.05 mm above PCB top.
- Button-axis X positions: 6, 32, 57, 82 and 108 mm.
- Button-axis height: approximately 5 mm above PCB underside.
- Button actuator: approximately 6 mm total stem length, of which approximately
  4 mm extends beyond the PCB edge.
- Measured over the protruding switch leads: approximately 5 mm along the
  button-side edge and 3 mm between the outer and inner rows.
- Alps Alpine drawing 14 for the 5.85 mm-stem SKHHLxA010 variants specifies
  4.5 mm between the two electrical terminals, 6.2 mm between the two shell
  anchors and 2.5 mm between those rows. This agrees closely with the measured
  original switch.
- Ribbon connector rear face: 30 mm from the button-side board edge.
- Ribbon female-contact opening: approximately 8 mm.
- Ribbon outer contact centres: approximately 6.5 mm measured, consistent
  with six positions at 1.25 mm pitch (nominal span 6.25 mm).
- Connector top to PCB underside: 5.15 mm; subtracting the measured 1.55 mm
  PCB gives 3.60 mm above the PCB, matching Hirose DF13A-6P-1.25H(51).
- No mounting holes and no board cut-outs.
- Keep the final 3.0 mm at the lower short end, beyond button 5, free of
  components on both PCB sides. This band runs across the full board width and
  is parallel to the 4.0 mm guide-rib band between buttons 1 and 2. Copper
  tracks and vias are allowed.
- Keep a 4.0 mm-wide transverse band centred 20.0 mm from the upper short edge
  free of components on both sides. It spans X = 18.0…22.0 mm in board-relative
  coordinates and clears plastic guide ribs.
- These are component-height keepouts on both PCB sides and are marked on both
  courtyard layers and Cmts.User. Copper tracks and vias may pass through them;
  routing is required through the upper band to reach the first button.
- Electrical switch check: the two outer leads are normally open and close on
  actuation; the two rear solder points are connected to the metal shell and
  serve as mechanical anchors.

## Proposed electrical architecture

- ESP32-C6-MINI-1 for Matter over Thread.
- A 2.8 V to 3.3 V boost stage, provisionally TPS61023, only after the Adax
  supply has passed a load/transient test.
- Optional external development-power input selected by solder jumper.
- NTC read by the ESP ADC using a new precision divider and RC filter.
- Active-high HEAT driver using a PNP high-side transistor controlled by an NPN,
  with a 1 kΩ series resistor and fail-off biasing.
- Five populated buttons in the original positions: OK, plus, minus, left and
  right. Each has a dedicated ESP32 GPIO; interpretation is left to firmware.
- OK is connected to a normal ESP GPIO, not directly to the ESP enable/reset
  pin. Firmware can therefore distinguish short and long presses and use a
  deliberate long press for restart, commissioning or another maintenance
  function.
- Existing two-digit display retained as the mechanically simplest option.
- Alternative display study: allow mutually exclusive population of the
  original KEM-4021 seven-segment display or a small I2C OLED behind the
  measured 29 × 14 mm visible window. The OLED module itself may be larger.
  Its active-area offset, connector position and height must be checked, and
  it needs a spacer/holder to replace the original display's thickness.

### ESP32-C6 GPIO allocation

| GPIO | Function |
|---:|---|
| 0 | NTC ADC input; analog front-end still pending |
| 6 | OLED SDA |
| 7 | OLED SCL |
| 12 | USB D- |
| 13 | USB D+ |
| 14 | Status LED, optional |
| 16 | UART TX test point |
| 17 | UART RX test point |
| 18 | OK button |
| 19 | Plus button |
| 20 | Minus button |
| 21 | Left button |
| 22 | Right button |
| 23 | HEAT command; driver stage still pending |

Each button is active-low and has a 10 kΩ external pull-up to 3.3 V and a
100 nF capacitor to ground. The provisional OLED connector exposes GND, 3.3 V,
SCL and SDA. Optional 4.7 kΩ I²C pull-ups are marked DNP because many OLED
modules already carry pull-ups.

Espressif specifies a 3.0–3.6 V supply and recommends a source capable of at
least 500 mA for the ESP32-C6 module. The measured 2.8 V must not be connected
directly to the ESP module.

## Remaining measurements before fabrication

1. Load-test Adax conductor 5 while logging voltage, preferably with stepped
   loads and with a pulse load representative of the ESP32-C6.
2. Verify the KEM-4021-BSR pin count, pitch, row spacing, common-anode/cathode
   configuration and complete segment pinout.
3. Buy one SKHHLVA010 (or the geometrically identical SKHHLUA010) and perform
   a physical fit check in the original plastic before releasing fabrication.
4. Replace the obsolete through-hole placeholder with the manufacturer-recommended
   SMT land pattern for Hirose DF13A-6P-1.25H(51), then verify its orientation and pin 1.
5. Check antenna clearance against the plastic cover and radiator metal.
6. Add the complete schematic, actual ESP footprint, boost layout, routed PCB,
   ground pours, test points and production files.

## Original board reference

![Original Adax Neo Basic UI board, component side](docs/photos/original-ui-board-component-side.jpg)

![Original Adax Neo Basic UI board, solder side](docs/photos/original-ui-board-solder-side.jpg)

The component-side overview confirms:

- five identical side-actuated right-angle pushbuttons;
- a two-digit KEM-4021-family seven-segment display;
- one 64-pin main controller with unresolved marking/function;
- one small 8-pin NXP device beside a watch crystal, probably the RTC section;
- the identified six-position Hirose DF13A right-angle SMT ribbon connector;
- resistor arrays, indicator LEDs, decoupling parts and factory test/programming pads;
- no separate ambient-temperature sensor on this PCB; the NTC arrives through
  the ribbon interface.

The solder-side overview confirms:

- no components are mounted on the back side;
- each side-actuated pushbutton has two normally-open electrical terminals
  and two soldered mechanical shell tabs;
- the display is through-hole with two rows of eight pins;
- the ribbon connector and the active electronics are surface-mounted on the front;
- the populated switch positions now use two numbered electrical pads plus two
  unnumbered mechanical shell pads based on Alps Alpine drawing 14. The shell
  pads remain electrically unconnected unless an explicit EMC/ESD decision is made.

Component identities inferred only from appearance remain provisional until their
markings or connectivity are verified.


## Switch candidate

The project-local footprint `Adax_Custom:SW_Alps_SKHHLxA010_Side` follows
Alps Alpine SKHH drawing 14:

- preferred part for SW1–SW5: **SKHHLVA010**, 1.57 N;
- interchangeable geometry: SKHHLUA010 (0.98 N) and SKHHLWA010 (2.55 N);
- stem length: 5.85 mm;
- electrical terminal pitch: 4.5 mm;
- shell-anchor pitch: 6.2 mm;
- row spacing: 2.5 mm;
- recommended PCB thickness: 1.6 mm.

All five footprints place the stem tip 4.0 mm beyond the board edge. The switch
body therefore starts 1.85 mm inside the board, matching the measured
approximately 6 mm total stem and 4 mm overhang. This remains a candidate until
a physical switch has been test-fitted.


### Button GPIO names

| Reference | Front-panel label | PCB net |
|---|---|---|
| SW1 | OK | `BTN_OK` |
| SW2 | + | `BTN_PLUS` |
| SW3 | − | `BTN_MINUS` |
| SW4 | < | `BTN_LEFT` |
| SW5 | > | `BTN_RIGHT` |

These names describe only the physical controls. Short press, long press,
repeat and menu behaviour will be defined in firmware.
