# Component requirements

What to check when buying or replacing parts for the hexapod v1 board (`46333b7`). Values and ratings come from the schematic, and other limits from the datasheets. Every part on the board is listed. Those whose schematic entry gives no rating or tolerance, and that have no special requirement, are under [Unrated parts](#unrated-parts). If you change a part in the schematic, update this too.

"Pack" is the 3-cell LiPo: 12.6 V when full.

## Resistors

All are axial, in a 6.3 × 2.5 mm body (DIN0207) with 10.16 mm between leads.

| Parts | Value | Requirement | Why |
|---|---|---|---|
| **R36–R41** | 100K, 240K, 220K, 120K, 330K, 100K | **1% or better** | Dividers for measuring the cell voltages. See [below](#cell-voltage-accuracy). The schematic doesn't state this. |
| R12, R13 | 3K01, 1K | 1% | Set the 5 V rail (4.93 V nominal). The LM2576 datasheet recommends metal film. |
| R14, R23–R27 | 10K | 1/4 W | Pull the servo signals for legs 0 and 4 low until the firmware starts, as RN7 and RN8 do for the rest. |
| R15, R16 | 0.33R | At least 1/4 W, and fit both | In parallel, in series with the 5 V rail. At L3's 1.5 A limit each takes 0.19 W. One on its own would take 0.74 W. |

### Cell voltage accuracy

The ADC measures each balance tap from ground, and the firmware subtracts neighbouring taps to get each cell. That adds the dividers' errors together, so cell 3 is the least accurate. These are its worst cases with the pack at 11.1 V, from the resistors alone:

| Tolerance | Error on cell 3 |
|---|---|
| 0.1% | 0.03 V |
| 1% | 0.27 V |
| 5% | More than 1 V |

The firmware warns at 3.4 V and the protection can cut the power at up to 3.15 V, so the margin is only 0.25 V. Even with 1% parts, compare the readings with a multimeter.

## Resistor networks

The two kinds aren't interchangeable, even at the same value.

| Parts | Value | Requirement | Why |
|---|---|---|---|
| RN1–RN6 | 220R | 6-pin SIP, **isolated**: 3 separate resistors | In series with each servo signal. A bussed one would join a leg's three signals. |
| RN7, RN8 | 10K | 10-pin SIP, **bussed**: 9 resistors sharing pin 1 | Pull the servo signals low until the firmware starts. Pin 1 must go to ground. |

## Capacitors

| Parts | Value | Requirement | Why |
|---|---|---|---|
| C4 | 100 µF | 25 V, electrolytic, 8 mm diameter, 3.5 mm pitch | LM2576 input. The datasheet needs at least 100 µF. |
| C5 | 1000 µF | 16 V, electrolytic, 10 mm diameter, 5 mm pitch. **ESR of at least 0.03 Ω** | LM2576 output. A lower ESR can make the regulator unstable, so don't use a polymer type without checking. |
| C6 | 100 µF | 16 V, 6.3 mm diameter, 2.5 mm pitch | 5 V rail filter. |
| C12 | 1000 µF | 16 V, 10 mm diameter, 5 mm pitch | Servo rail. |
| C16–C18 | 470 µF | 16 V, **low ESR**, 10 mm diameter, 5 mm pitch | Servo rail, for the current surges as servos start. |
| C1 | 4.7 µF | 25 V or more, 5 mm diameter, 2 mm pitch | Connects to the pack. The schematic says 27 V, which isn't a standard rating. |
| C7–C9 | 1 µF | 20 V or more, 7.5 mm pitch, body up to 9 × 3.2 mm | Filter the cell voltage monitors. |

## Inductors

| Parts | Value | Requirement | Why |
|---|---|---|---|
| L3 | 100 µH | Würth 744743101: 1.5 A rated, 1.6 A saturation | Buck converter. It limits the 5 V rail to less than the LM2576's 3 A. |
| L4 | 22 µH | Würth 7447471220: 3.7 A rated, 3 A saturation | 5 V rail filter. |

The footprints are specific to these parts.

## Diodes and LEDs

| Parts | Value | Requirement | Why |
|---|---|---|---|
| D1 | 1N5822 | Schottky, 3 A, 40 V | LM2576 catch diode. The datasheet needs at least 1.25 × the input voltage and 1.2 × the load current. |
| D4 | 1N5817 | Schottky | Stops USB power feeding back into the 5 V rail. Its low voltage drop matters. |
| D2 | Red LED, 3 mm | Forward voltage well under 3.3 V, so red and not blue or white | ERROR LED, driven from a 3.3 V pin through 470R. |
| LED2 | Red LED, 3 mm | Keep it red, and choose one that's bright at low current | FAULT LED. It only gets about 0.2 mA. It's part of the fault latch, so its forward voltage affects how the latch works. |

## Transistors

| Parts | Value | Requirement | Why |
|---|---|---|---|
| Q4, Q8 | IRF4905 | P-channel MOSFET, TO-220: 55 V, 0.02 Ω | Carry all the battery current. |
| Q1, Q3, Q5–Q7 | 2N3904 | NPN, TO-92, pins in **E-B-C** order | Some equivalents have a different pin order. |
| Q2, Q9 | 2N3906 | PNP, TO-92, pins in **E-B-C** order | As above. |

## ICs and modules

| Parts | Value | Requirement | Why |
|---|---|---|---|
| U1, U4, U5 | 74HCT595 | **HCT, not HC**, DIP-16 | They run at 5 V but take 3.3 V signals from the Pico, which is too low for HC inputs to read reliably. |
| U2 | LM2576T-ADJ | Adjustable version, TO-220-5 | R12 and R13 set the voltage. |
| U3 | 24LC02B | **Not 24LC00**, DIP-8 | The firmware needs 110 bytes and 8-byte pages. The 24LC00 only holds 16 bytes, and the schematic's datasheet link goes to it by mistake. |
| U6–U8 | MCP101-315D | **All of the part number matters**, TO-92 | MCP**101**: active-high output (the MCP100 is active-low). **315**: trips at 3.0 to 3.15 V. **D**: the board's pin order (H has two pins swapped). |
| A1 | Pico 2 W | Not the original Pico | The firmware is built for the Pico 2 W. |

## Switches, fuse and connectors

| Parts | Value | Requirement | Why |
|---|---|---|---|
| SW1, SW2 | Omron B3F-50xx | The footprint is for this series | Reset, and clear fault. |
| SW3 | C&K 7401L40Y9CGE | 4PDT, on-on | Power switch. The footprint is specific to it. |
| F1 | 10 A | ATO blade, 32 V | Main battery fuse. |
| J11 | JST XH, 4-pin | 2.5 mm pitch, B4B-XH-A | Balance lead. |
| J12 | Deans Ultra Plug, female | The footprint is specific to it | Battery. |
| J3, J13 | Phoenix MKDS 3/2-5.08 | 5.08 mm pitch | Step-down module input and output. |
| J1, J10, J14–J29 | 3-pin header | 2.54 mm pitch | Servos. |
| J2 | 4-pin header | 2.54 mm pitch. **3.3 V signals only** | UART. A 5 V serial adapter could damage the Pico. |

## Unrated parts

The schematic gives these a value but no rating or tolerance. The loads below are worked out from the circuit with a full pack, so choose parts rated above them.

### Resistors

Each takes far less than 1/4 W, so ordinary 1/4 W, 5% parts will do.

| Parts | Value | What it does |
|---|---|---|
| R1 | 10K | Holds the shift register outputs off until the firmware starts |
| R2, R5, R6 | 47K | Connect Q5, Q6 and Q7 to the FAULT line |
| R3, R4 | 2K | I2C pull-ups for the EEPROM |
| R7, R8, R9 | 100K | Connect the voltage monitors (U6–U8) to Q5, Q6 and Q7 |
| R10 | 100K | Holds the FAULT line at the pack voltage when there's no fault |
| R11 | 100K | Pulls Q4's gate down, to turn it on |
| R17 | 100K | Pulls the fault latch's sense line to ground |
| R18 | 10K | Limits the POWER LED's current |
| R19 | 470K | Discharges C1 |
| R20 | 1M | Connects C1 to Q1, for the fault latch's power-on reset |
| R21 | 47K | Connects the latch's sense line to Q3 |
| R22 | 100K | Connects Q3 to the FAULT line |
| R28 | 100K | Holds Q8 off when the power switch is off |
| R29 | 10K | Connects Q8's gate to the power switch |
| R30 | 470R | Limits the ERROR LED's current |
| R31, R32, R33 | 1K | Filter the voltage monitors' supplies, with C7–C9 |
| R34 | 47K | Connects D3 to Q9's base |
| R35 | 100K | Pulls the top balance tap to ground when the balance lead is unplugged |

### Other parts

| Parts | Value | Size | Has to handle | What it does |
|---|---|---|---|---|
| C2, C3, C10 | 100 nF | 7.5 mm pitch, body up to 9 × 3.2 mm | 5 V | Decouple the 5 V rail |
| C11 | 100 nF | As above | 3.3 V | Decouples the EEPROM |
| C13, C14, C15 | 100 nF | As above | 3 V | Smooth the ADC inputs |
| D3 | 1N4148 | DO-35 | Under 1 mA | Detects an unplugged balance lead, with Q9 |
| D6 | 1N4148 | DO-35 | 12.6 V | Discharges C1 at power-off, for the latch's reset |
| DZ1 | 3.3 V Zener | DO-41 | About 0.2 mA | Part of the fault latch |
| DZ2 | 10 V Zener | DO-41 | Under 0.1 mA | Keeps Q4's gate within its ±20 V limit |
| LED1 | Green, 3 mm | | About 1 mA | POWER LED |

## Off-board parts

| Part | Requirement | Why |
|---|---|---|
| LiPo | 3 cells, with a JST XH balance lead | The protection circuit monitors each cell. |
| Step-down module (HW-920) | Set its output to 6 V before connecting servos | The servo rail is marked +6 V. **Its current rating isn't verified:** sellers disagree, so load-test it. Don't rely on its current limit, because the board joins its IN− and OUT−. |
| Servos (MG995 × 18) | Measure the pulse range of an unloaded one | Sources disagree on whether they turn 120° or 180°. |
