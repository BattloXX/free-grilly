# Grilly+ DIY unit — hardware (concept)

> [!IMPORTANT]
> **This is a concept. Nobody has built one yet.** On paper it works: the design comes from datasheets,
> schematics and calculations, not from a tested unit. There is no firmware for it yet either; an
> experimental version for the first builders is planned in
> [issue 174](https://github.com/bardesss/grilly-plus/issues/174).
>
> You're encouraged to try it. Follow the [build and test order](#build-and-test-order), check each step
> with a multimeter, and share your results in
> [issue 175](https://github.com/bardesss/grilly-plus/issues/175), also when something doesn't work.
> It uses a lithium-ion cell, so read [Battery and charging](#battery-and-charging) first. You build it at
> your own risk.

Goal: a standalone 8-probe thermometer that behaves like a Grilleye — screen, buzzer, one button,
battery with fuel gauge, "off" = deep sleep — built from off-the-shelf modules on perfboard.

## Decisions so far

| Topic | Choice | Why |
|---|---|---|
| Probe readout | 2× ADS1115 (I²C 0x48 / 0x49), 4 channels each | Cheap common modules, 16-bit, no mux, 2 wires. Fit only one for a 4-probe build; firmware will detect which ones answer. |
| Divider supply | LM4040A 2.5 V shunt reference | Readings don't drift as the battery drains. |
| Divider resistor | 10 kΩ 0.1 % per channel (same value as the Grilleye) | Good resolution up to ~300 °C; meat temperatures land mid-range. Designs with a 10-bit ADC (HeaterMeter) move to 22k/47k because some probes lose resolution around room temperature with 10 k; with a 16-bit ADC that isn't a problem (~80 counts/°C at 25 °C). |
| Probes | Grilleye probes (100 kΩ NTC, β 4250) by default; any NTC via the custom probe type | Grilly+ already supports custom probe types. |
| Display | Display Visions EA DOGM128W-6 (ST7565R, 128×64, SPI) with the amber EA LED55X46-A backlight | Same controller family as the Grilleye; transflective, so readable without backlight. Pins on a 2.54 mm grid fit perfboard, and U8g2 has a driver for it. |
| Board | DFRobot FireBeetle 2 ESP32-E (DFR0654) | Built-in LiPo charger + USB-C; users measure ~13–25 µA deep sleep once the low-power pad is cut (DFRobot doesn't state a figure — measure it). A generic DevKit draws mA in deep sleep. |
| Power | 18650 + MAX17048 fuel gauge; off = deep sleep (like the Grilleye); switched peripheral rail; master slide switch for storage | Existing power button / auto-off / low-battery-cutoff behaviour carries over. |

## Block diagram

```
 18650 ──[master switch]──┬── FireBeetle BAT (PH2.0)  ── onboard charger ◄── USB-C
                          └── MAX17048 CELL+ (sense, always powered)

 FireBeetle 3V3 (always on, also in deep sleep)
   ├── 100k pull-up ── GPIO35 ── [power button] ── GND
   └── AO3401 P-MOSFET (gate: GPIO26, 100k pull-up to 3V3 → off by default)
          └── RAIL (switched 3V3)
                ├── LM4040 bias (270 Ω) → VREF 2.5 V → 8 probe dividers
                ├── ADS1115 #1 / #2 VDD
                ├── MAX17048 module VIN (I²C pull-ups)
                ├── LCD VDD + backlight (NPN, GPIO4)
                └── Buzzer (NPN, GPIO25)

 I²C (GPIO21 SDA / GPIO22 SCL): ADS1115 0x48, ADS1115 0x49, MAX17048 0x36
```

All I²C pull-ups sit on the switched rail, so nothing back-feeds an unpowered chip in deep sleep.

## Pin map (FireBeetle 2 ESP32-E)

| Function | GPIO | Board label | Notes |
|---|---|---|---|
| I²C SDA | 21 | SDA | ADS1115 ×2, MAX17048 |
| I²C SCL | 22 | SCL | |
| LCD SCK | 18 | SCK | |
| LCD SI / MOSI | 23 | MOSI | |
| LCD CS | 19 | MISO | Used as a plain output |
| LCD A0 / DC | 13 | D7 | |
| LCD RST | 14 | D6 | |
| LCD backlight (PWM) | 4 | D12 | Via NPN; same GPIO as the Grilleye |
| Buzzer (PWM tone) | 25 | D2 | Via NPN |
| Peripheral rail enable | 26 | D3 | **Active low** (P-MOSFET gate) |
| Power button / wake | 35 | A3 | ext0 wake, same GPIO as the Grilleye; input-only, needs the external pull-up |
| USB detection | 39 | A1 | Half of VCC, see [USB detection](#usb-detection); input-only |
| Battery voltage | 34 | A2 | Wired on the board to a 1 MΩ / 1 MΩ divider: half the battery voltage |
| Spare | 0, 2, 12, 15, 36 | | 0/2/12/15 are strapping pins, 2 also drives the onboard LED: avoid for new outputs. 36 is input-only |

Do not use GPIO 5 (onboard WS2812 data line). GPIO 27 (onboard user button) and 32/33 aren't on the
headers. The [V1.0 schematic][fb-sch] does show GPIO 16 (D11) and 17 (D10) on a header, but DFRobot's pin table
leaves them out, so check your board before using them.

## Circuits

### Probe channel (×8)

```
 VREF 2.5V ──[10k 0.1%]──┬──[1k]──┬──── ADS1115 AINx
                         │         │
                     jack tip    [100nF]
                       (probe)     │
                     jack sleeve   │
                         │         │
 GND ────────────────────┴─────────┴──── GND
```

- Probe is ground-referenced (sleeve = GND), so the probe's metal side is at ground.
- The 1 kΩ series resistor limits current into the ADC input when the exposed jack or probe picks
  up ESD or touches something it shouldn't; the 100 nF sits on the ADC side of it. Extra error from
  the ADC's input current through 1 kΩ is ~0.02 %.
- Empty jack: the ADC's own input impedance pulls the input slightly below VREF, to about 2.494 V.
  The Grilleye's test ("at or above 2.50 V is disconnected") would miss that and show about −36 to
  −40 °C. The DIY firmware needs a lower threshold: 2.485 V separates an empty jack from a probe at
  −20 °C (about 2.475 V).
- Expected voltages with a Grilleye probe: 0 °C ≈ 2.43 V, 25 °C ≈ 2.27 V, 55 °C ≈ 1.83 V,
  250 °C ≈ 53 mV (≈ 6–7 ADC counts per °C at PGA ±4.096 V, so still fine).
- Use PGA ±4.096 V (125 µV/LSB); ±2.048 V would clip everything below ~42 °C.
- 2.5 mm **stereo (TRS)** panel jacks, tip + sleeve wired, ring unconnected: they accept both TS and TRS
  plugs. Check the probe first, see [Measurements still to do](#measurements-still-to-do).
- Probes must be **isolated**: the NTC may not connect to the probe's metal body. HeaterMeter warns
  that non-isolated probes can read 50 °C or more off.
- ADC loading: the ADS1115 input impedance (typically 6 MΩ common-mode and 15 MΩ differential at
  ±4.096 V, about 4.3 MΩ together) makes the reading too high. Calculated: +1.6 °C at 0 °C, +0.5 °C at
  25 °C, +0.2 °C at 55 °C and under 0.1 °C from 95 °C up. The error changes with temperature, so a
  single calibration offset can't remove it; correct it in firmware instead. An empty jack gives the
  impedance: Zin = 11 kΩ × V / (VREF − V).

### Reference

```
 RAIL 3V3 ──[270 Ω]──┬── VREF (2.5 V) ── to all 8 dividers
                     │
               LM4040AIZ-2.5/NOPB (cathode on VREF)   + 10µF + 100nF to GND
                     │
                    GND
```

- Worst-case load (all 8 probes at 250 °C) ≈ 2 mA; 270 Ω keeps the LM4040 in regulation down to a
  3.2 V rail. Idle, the LM4040 sinks ~3 mA — that's why it sits on the switched rail.
- A grade (0.1 %) ≈ 0.25 °C error at room temperature; C grade (0.5 %) ≈ 1.2 °C (fixable with the
  per-probe calibration offset, but A grade is worth the extra euro).
- The ADS1115's own gain error (0.01 % typical, up to 0.15 %) adds to that: worst case about 0.5 °C at
  room temperature with an A-grade reference, also covered by the calibration offset.

### Peripheral rail switch

- AO3401A P-MOSFET (SOT-23 on a DIP adapter): source = 3V3, drain = RAIL, gate = GPIO26 with 100 kΩ to 3V3.
- GPIO26 low = rail on. At boot and in deep sleep (pin held high) the rail is off.
- Logic-level at 3.3 V gate drive; no extra transistor needed.

### LCD backlight and buzzer

- Both via an NPN (BC337 / S8050) low-side switch, 1 kΩ base resistor from the GPIO and a 100 kΩ
  pull-down from base to GND, so a floating GPIO (boot, deep sleep) can't half-switch it on.
- Both are powered from the switched RAIL, so nothing can draw current in deep sleep.
- Backlight: the EA LED55X46-A has three separate LED paths (1.9 V typical, 40 mA maximum) and no series
  resistors. Give each path its own 150 Ω: about 9 mA per path, 26 mA in total. The white and blue
  versions need 3.3 V across the LED itself, so they can't run from this rail with a resistor.
- Buzzer: a **passive** buzzer / magnetic transducer (the firmware plays tones, not on/off), 3 V type,
  with a 1N4148 flyback diode across it.

### LCD module

From the [EA DOGM128-6 datasheet][dogm]:

- Two pin rows, 2.54 mm pitch, 43.18 mm (17 holes) apart. Outline 55 × 46 mm with backlight, viewing
  area 51 × 31 mm, −20 to +70 °C.
- Clip the display and the backlight together, then solder the six backlight pins on the top side too.
- Single 3.3 V supply needs **nine 1 µF capacitors**: V0–V4 (pins 21–25) and VOUT (32) each to GND,
  CAP1P–CAP1N (29–30), CAP3P–CAP1N (31–30) and CAP2P–CAP2N (28–27). VOUT is about 12 V, so use 25 V
  types.
- U8g2 driver: `U8G2_ST7565_EA_DOGM128_F_4W_SW_SPI`. Software SPI like the current firmware, because
  the hardware SPI default MISO is GPIO 19, which is CS here.
- Contrast: the datasheet value is 22 (0x16). U8g2 divides its argument by 4, so that is
  `setContrast(88)`. The Grilleye's `setContrast(22)` will probably be far too light on this module.
- The Grilleye's 180° rotation (`U8G2_R2`) depends on how its display is mounted; with the pin 21–40
  row at the top, start with `U8G2_R0`.

### Power button

- Momentary switch between GPIO35 and GND, 100 kΩ pull-up to 3V3 (always-on), optional 100 nF across
  the switch for debounce.

### Battery and charging

- One protected 18650 in a holder → master slide switch → FireBeetle PH2.0 battery connector.
  Protected cells are ~70 mm long, so pick a holder that fits them.
- MAX17048 CELL sense on the switched-side battery line, so it tracks the cell whenever the unit
  isn't in storage. On the Adafruit module the chip itself runs from the battery; VIN only sets the
  I²C logic level (and powers the pull-ups). With the master switch open it won't answer on I²C.
- Charging through the FireBeetle's USB-C, with the **master switch on**: it sits between the cell and
  the charger. The [schematic][fb-sch] shows a TP4056X with a 2 kΩ PROG resistor. By the TP4056 formula
  (1200 / RPROG) that is about 600 mA; resellers list 500 mA maximum. A 3000 mAh cell takes roughly
  6–8 h.
- The unit can run while charging. On USB, a diode feeds the 3.3 V regulator and a P-MOSFET
  disconnects the battery from the load, so the charger only charges the cell (read from the
  schematic, not tested).
- The charger's temperature input is tied to GND, so charging does not stop for a hot or cold cell.
  Don't charge below 0 °C or next to a hot grill.
- Rough runtime: 12–20 h with WiFi and backlight on. Deep sleep: ~30 µA total → years, *if* the
  FireBeetle reaches the user-measured figures below.

### USB detection

The fuel gauge can't tell reliably whether the unit is charging, so the firmware will compare VCC with
the battery voltage. DFRobot measured about 4.7 V on VCC with USB and about 4 V on battery.

- 1 MΩ from the VCC pin to GPIO 39 and 1 MΩ from GPIO 39 to GND: the same divider the board already has
  from the battery to GPIO 34. Never connect VCC to a GPIO without the divider.
- 100 nF from GPIO 39 to GND and 100 nF from GPIO 34 to GND. They steady the reading.
- Extra draw: about 2 µA.

### FireBeetle prep

- **Cut the low-power pad** (the thin trace marked on the board). DFRobot only says this saves
  ~500 µA; users measure ~13–25 µA in deep sleep afterwards. **Measure it** on your board before
  relying on the standby figures above. After the cut the onboard RGB LED only works on USB power.

## Wiring and soldering

Module pin names vary between sellers; match by function, not by position. Check every
transistor/reference pinout against its own datasheet before soldering — **BC337 is C-B-E but S8050
is E-B-C** (flat side facing you, legs down), and the LM4040 TO-92 has a pin that isn't connected.

### Nets (what connects to what)

| Net | Connects |
|---|---|
| **BAT+** | 18650 holder + → master switch → FireBeetle PH2.0 BAT+ and MAX17048 battery + |
| **BAT−** | 18650 holder − → FireBeetle PH2.0 BAT− and MAX17048 battery − |
| **3V3** | FireBeetle 3V3 → AO3401 source (pin 2), 100 kΩ gate pull-up, 100 kΩ button pull-up |
| **RAIL** | AO3401 drain (pin 3) → 270 Ω (reference), ADS1115 #1 + #2 VDD, MAX17048 VIN, LCD VDD + VDD2 (pins 35, 34), 3 × 150 Ω (backlight), buzzer + |
| **GND** | FireBeetle GND → everything's GND, jack sleeves, LM4040 anode, emitters of both NPNs |
| **VREF** | 270 Ω other end, LM4040 cathode, 10 µF + 100 nF to GND, top of all 8 × 10 kΩ |
| **SDA / SCL** | GPIO21 / GPIO22 → both ADS1115s and the MAX17048 (daisy-chain) |
| **ADDR** | ADS1115 #1 ADDR → GND (0x48), ADS1115 #2 ADDR → its VDD (0x49) |
| **Probe n** (1–8) | 10 kΩ bottom → jack n tip, and → 1 kΩ → ADS input (#1 A0–A3 = probes 1–4, #2 A0–A3 = probes 5–8) with 100 nF to GND on the ADS side |
| **Rail enable** | GPIO26 → AO3401 gate (pin 1), 100 kΩ to 3V3 |
| **Button** | GPIO35 → button → GND, 100 kΩ to 3V3, optional 100 nF across the button |
| **USB detection** | FireBeetle VCC → 1 MΩ → GPIO39 → 1 MΩ → GND; 100 nF from GPIO39 to GND and from GPIO34 to GND |
| **LCD** | GPIO18 → SCL (pin 37), GPIO23 → SI (36), GPIO19 → CS1B (40), GPIO13 → A0 (38), GPIO14 → RST (39); VSS (26, 33) → GND; nine 1 µF capacitors as listed under [LCD module](#lcd-module) |
| **Backlight** | GPIO4 → 1 kΩ → NPN base (100 kΩ base → GND); collector → backlight cathodes C1–C3 (LCD pins 18–20). RAIL → 150 Ω → anode, once for each of A1–A3 (pins 1–3) |
| **Buzzer** | GPIO25 → 1 kΩ → NPN base (100 kΩ base → GND); collector → buzzer −; 1N4148 across the buzzer, band (cathode) to RAIL |

Leave unconnected: ADS1115 ALRT, MAX17048 INT, jack rings.

### Perfboard layout

Keep the analog part away from the switching parts and give it its own ground return:

```
 ┌───────────────────────────────────────────────────────────────┐
 │  ANALOG                         │  DIGITAL / POWER             │
 │                                 │                              │
 │  LM4040 + 270Ω + 10µF           │   FireBeetle 2 ESP32-E       │
 │  8× 10k 0.1% │ 8× 1k │ 8× 100nF │   (on female headers)        │
 │  ADS1115 #1   ADS1115 #2        │                              │
 │  (on female headers)            │   AO3401 rail switch         │
 │                                 │   2× NPN (backlight, buzzer) │
 │  ── probe GND star point ──┐    │   MAX17048 module            │
 │                            └────┼── FireBeetle GND             │
 └──────────────┬──────────────────┴───────────┬──────────────────┘
                │ to the 8 jacks                 │ to LCD, button, buzzer, battery
```

- Ground: run the jack sleeves, the 100 nF caps, the LM4040 and the ADS1115 GNDs to one
  **probe star point**, and connect that point to FireBeetle GND with one wire. The buzzer and
  backlight currents (up to ~115 mA) return to FireBeetle GND on their own wire.
- Put the 1 kΩ + 100 nF right next to the ADS1115 inputs.
- Mount the FireBeetle and the modules on female headers, so they can be swapped.
- Wire: 26–28 AWG; suggested colours: red 3V3, orange RAIL, black GND, yellow VREF, blue SDA,
  green SCL. Twist each jack's tip/sleeve pair.

### Build and test order

Test each step before soldering the next one. A multimeter is enough until step 6.

1. **FireBeetle**: cut the low-power pad, plug in USB, check 3V3.
2. **Rail switch**: AO3401 + gate pull-up. RAIL must read 0 V; briefly bridge the gate to GND →
   RAIL ≈ 3.3 V.
3. **Reference**: 270 Ω + LM4040 + caps. With the rail on, VREF must read 2.50 V. If it reads
   ~3.3 V, the LM4040 is reversed or not connected.
4. **Dividers**: solder the 10 kΩ / 1 kΩ / 100 nF and the jacks. An empty jack reads 2.50 V (the ADC
   isn't fitted yet); a
   100 kΩ resistor in a plug reads ≈ 2.27 V.
5. **ADS1115s and MAX17048**: modules on, ADDR set.
6. **I²C check**: any I²C scanner sketch must find 0x48, 0x49 and 0x36 (0x36 only with the battery
   connected).
7. **LCD, button, backlight, buzzer.**
8. **Battery last**: check holder polarity with the multimeter before inserting the cell, and keep
   the master switch off while wiring. A reversed Li-ion cell can destroy the board or catch fire.

## Enclosure and panel layout

A starting point from the part sizes, not tried yet: a box of about **150 × 100 × 40 mm**. The 120 × 80 mm
from earlier versions of this document is too tight for the battery holder, the jack bodies and the
perfboard side by side.

```
 ┌──────────────────────────────────────────────┐
 │  [ 18650 holder, ~77 × 21 mm, behind panel ] │
 │   ┌───────────────────┐                      │
 │   │  LCD window       │        ( button )    ├─ USB-C
 │   │  51 × 31 mm       │         buzzer       ├─ master switch
 │   └───────────────────┘                      │
 │                                              │
 └──o────o────o────o────o────o────o────o────────┘
    1    2    3    4    5    6    7    8   2.5 mm jacks, 14 mm apart
```

- Jacks on the bottom edge, so water runs off and the cables hang down. 14 mm spacing takes 98 mm.
- Battery on the opposite side from the jacks, which carry the heat of the probe cables.
- FireBeetle (25.4 × 60 mm) with its USB-C connector against the side wall.
- Clear window over the LCD, sealed around the edge. The box is splash-resistant at best, not
  waterproof: jacks, USB-C and switch are open.
- Keep metal away from the ESP32 antenna; use a plastic box.
- Lay out the real parts in the box before drilling.

## Bill of materials (rough prices, EUR)

| Qty | Part | ≈ € | Notes |
|---|---|---|---|
| 1 | DFRobot FireBeetle 2 ESP32-E (DFR0654, or DFR0654-F with headers) | 9 | Not the older FireBeetle ESP32 (DFR0478). Active at DFRobot, but reseller stock is thin; consider a spare |
| 2 | ADS1115 module | 2× 3 | **Make sure it's really an ADS1115** (16-bit), not a relabelled ADS1015 (12-bit) |
| 1 | MAX17048 fuel gauge module (e.g. Adafruit 5580 or equivalent) | 6 | Needs separate VIN (I²C) and cell connections |
| 1 | Display Visions EA DOGM128W-6 LCD | 16 | The W version is the transflective one |
| 1 | Display Visions EA LED55X46-A backlight, amber | 6.5 | Clips onto the LCD |
| 9 | 1 µF ceramic, 25 V | | LCD charge pump |
| 3 | 150 Ω resistor | | Backlight, one per LED path |
| 1 | LM4040AIZ-2.5/NOPB (TI, TO-92, 0.1 %) | 1.5 | The old National part without /NOPB is obsolete |
| 8 | 10 kΩ 0.1 % 25 ppm resistor | 8× 0.5 | Divider resistors |
| 8 | 1 kΩ resistor | | ADC input series resistors |
| 1 | 270 Ω resistor | | Reference bias |
| 2 | 1 MΩ resistor | | USB detection |
| 4 | 100 kΩ resistor | | Rail gate pull-up, button pull-up, 2× NPN base pull-down |
| 2 | 1 kΩ resistor | | NPN base resistors |
| 2 | BC337 or S8050 NPN | | Backlight, buzzer |
| 1 | AO3401A P-MOSFET + SOT-23 → DIP adapter | 1 | Peripheral rail |
| 1 | 1N4148 | | Buzzer flyback |
| ~14 | 100 nF ceramic | | 8× channel filter, 2× USB detection, reference, decoupling |
| 1 | 10 µF | | Reference |
| 1 | Passive buzzer / magnetic transducer, 3 V (e.g. Same Sky, formerly CUI, CMT-0904-85T: 90 mA, 2.73 kHz) | 2 | Must be passive (tone-driven) |
| 8 | 2.5 mm stereo panel-mount jack | 8× 1 | Fit only 4 for a 4-probe build |
| 1 | Panel-mount momentary button (preferably IP65+) | 3 | |
| 1 | Slide switch | 1 | Master switch for storage |
| 1 | 18650 cell, protected, ~3000 mAh + holder | 8 | |
| 1 | Enclosure (ABS, ~150×100×40 mm) + LCD window | 10 | |
| — | Perfboard, wire, JST PH2.0 lead, headers | 5 | |

Total around **€105–115** for 8 channels, less for 4. Prices are rough, excluding VAT for the LCD and
backlight (last checked 2026-11 for the FireBeetle and 2026-12 for the LCD and backlight).

## Practical notes

- Keep the unit away from the lid/firebox: LCD and Li-ion cells don't like > 60 °C.
- Keep the probe wiring on the perfboard short and away from the LCD backlight and buzzer lines.
- Solder the ADS1115 ADDR pin: first module to GND (0x48), second to VDD (0x49). Check the module's
  default (some have ADDR pulled to GND on-board).
- Before putting it in a box: check VREF (2.50 V), rail on/off, and each channel's voltage with a
  known resistor (100 kΩ ≈ 2.27 V).

## Measurements still to do

These need real parts. Note the results here.

| What | How | Good result |
|---|---|---|
| Probe plug contacts | Grilleye probe at room temperature, multimeter on Ω between each pair of plug contacts | About 100 kΩ at 25 °C (about 128 kΩ at 20 °C) between tip and sleeve. On a TRS plug, note what the ring connects to; if the NTC is on the ring, change the jack wiring |
| Probe isolation | Highest Ω range, each plug contact to the metal probe body | No reading (open circuit) on every contact |
| Deep sleep current | Low-power pad cut, battery supply, multimeter in series on µA | Below ~50 µA for the whole unit |
| Charging current | Ammeter in series with a partly empty cell, on USB | 500–600 mA |
| Running while charging | Unplug and replug USB with the unit on | No restart, and the cell still charges while the unit runs |
| USB detection | Voltage on VCC and on the battery, on USB and on battery, with a full and a nearly empty cell | At least 0.15 V apart on USB, under 0.08 V apart on battery |
| Empty jack | ADS1115 reading at ±4.096 V, nothing plugged in | About 2.494 V with VREF at 2.500 V |
| ADC loading | 100 kΩ 0.1 % resistor in a plug, ADS1115 against VREF | About 2.267 V instead of the ideal 2.273 V |
| Display contrast | Start at `setContrast(88)` | Dark pixels without a grey background |

## Open questions

- Firmware: separate design (build variant, hardware layer, ADS1115/MAX17048 drivers, pin map,
  display driver and contrast, empty-jack threshold, ADC loading correction).

## Other DIY thermometers (reference)

- [HeaterMeter](https://github.com/CapnBry/HeaterMeter/wiki/HeaterMeter-Probes): 10 k divider
  resistors, mono 2.5 mm jacks; source of the probe isolation warning.
- [BBQMaster](https://github.com/hansaya/BBQMaster): ADS1115 for NTC probes; the author added a battery
  switch afterwards because there was no way to turn it off.
- [bbq-board](https://sr.ht/~martijnbraam/bbq-board/): ESP32-S3 + ADS1115, 100 k probes on 2.5 mm jacks,
  4th channel measures the battery.
- [ESP-BBQ](https://github.com/KMelsen/ESP-BBQ): 100 k divider resistors with 100 nF, balanced around
  room temperature rather than grill temperatures.
- [WLANThermo Nano V3](https://github.com/WLANThermo-nano/WLANThermo_Hardware/tree/master/nano%20v3):
  the most mature open design, with schematic and BOM (non-commercial licence; reference only).

[fb-sch]: https://dfimg.dfrobot.com/wiki/23249/DFR0654_firebeetle-2-esp32-e_schematics_v1.0.pdf
[dogm]: https://www.lcd-module.com/fileadmin/eng/pdf/grafik/dogm128e.pdf
