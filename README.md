# Closed-Loop RF Impedance Matching System

Automatic antenna/load matcher for HF (set up for 14.2 MHz). A directional coupler and two AD8307 log detectors measure forward and reflected power. A TM4C123G (ARM Cortex-M4) calculates return loss and VSWR and tunes a relay-switched L-network step by step (hill climbing) until the reflected power is as low as it can get.

## Hardware

```
 TX ──► [ directional coupler ] ──► [ L-network ] ──► load
            │fwd        │ref           ▲
         AD8307      AD8307            │ relays
            │           │         74HC595 x2 + drivers
            └──► ADC ◄──┘              ▲
                 TM4C123G ─────────────┘ SPI
```

- Directional coupler with matched forward and reflected ports, followed by pads into the detectors
- 2x AD8307 log amplifiers (about 25 mV/dB, 0–2.5 V out)
- L-network: 7-bit binary-weighted inductor bank (0.05 µH LSB, 0–6.35 µH) and 7-bit capacitor bank (10 pF LSB, 0–1270 pF), plus a relay that moves the shunt capacitor to the load side or the source side
- 2x 74HC595 driving the relays through a ULN2803
- PCB designed in Altium

| Pin | Function |
|-----|----------|
| PE3 (AIN0) | Forward detector |
| PE2 (AIN1) | Reflected detector |
| PA2 / PA5 | SSI0 CLK / TX → 74HC595 SRCLK / SER |
| PA3 | SSI0 FSS → 74HC595 RCLK (latches at the end of each 16-bit frame) |
| PF4 (SW1) | Manual tune |
| PF3 / PF1 | Green (matched) / red (mismatched or tuning) LED |
| PA0 / PA1 | UART0 status output |

Relay word: bits 0–6 = L bank, bits 8–14 = C bank, bit 15 = capacitor side.

## Measurement

The AD8307 output is linear in dB:

```
P_detector (dBm) = Vout / slope + intercept
P_line (dBm)     = P_detector + coupling
RL (dB)          = P_fwd - P_ref
|Γ|              = 10^(-RL/20)
VSWR             = (1 + |Γ|) / (1 - |Γ|)
```

Each detector's slope and intercept are calibrated with two known input levels. Because return loss is a difference of two log readings, it doesn't depend on transmit power. The coupler's directivity limits the best return loss that can be read, measured with a 50 Ω dummy load, and readings are clamped at that value (`RL_MAX_DB`).

## Tuning

Two topologies cover both sides of 50 Ω:

- **C at load** (shunt C across the load, series L to the source) for loads with parallel resistance above 50 Ω
- **C at source** (series L to the load, shunt C at the input) for loads below 50 Ω

**Hill climb** (`tuner_climb`): from the current L/C codes, try one step up or down in L, in C, and in both together. Keep the first move that improves return loss by at least 0.2 dB and continue from there. When nothing improves, halve the step (16 → 8 → 4 → 2 → 1). Stop at step 0, at 20 dB return loss, or after a move limit.

The diagonal moves matter. For a purely resistive mismatch starting from bypass, adding only L or only C makes the match worse, and the climb would never leave the starting point.

**Full tune** (`tuner_tune`):

1. Climb from the last setting. If the load has only drifted, this is quick.
2. If that doesn't reach 20 dB, scan a coarse log-spaced grid (codes 0, 2, 4 … 64, 127) on both topologies.
3. Climb from the best grid point, and from the other topology's best if needed. Keep the best result.

Each setting waits 10 ms for the relays to settle before measuring.

**Supervision:** the main loop measures every 200 ms. It retunes when return loss falls below 10 dB (VSWR about 1.9) or SW1 is pressed. Tuning only runs between 100 mW and 5 W forward power, so the relays never hot-switch high power.

## Tests

The measurement maths and the tuner have no hardware dependencies. The test builds on a PC and runs the tuner against a simulated L-network and load (same topologies and bank steps as the hardware):

```
make -C firmware/test
```

It checks the dB/Γ/VSWR conversions and the relay word, and tunes a set of resistive and complex loads (10 Ω to 400 Ω, inductive and capacitive). Every load has to reach better than 15 dB return loss.

`tools/lnetwork_calc.py` gives the exact L/C values and nearest bank codes for a load, which is useful for comparing against what the tuner settled on:

```
python tools/lnetwork_calc.py 100 0
python tools/lnetwork_calc.py 30 -40 --freq 14.2e6
```

## Building (Keil µVision)

1. Create a TM4C123GH6PM project with Keil's `startup_TM4C123.s`.
2. Add `firmware/src/*.c`.
3. Include the TivaWare root, link `driverlib/rvmdk/driverlib.lib`.
4. Defines: `PART_TM4C123GH6PM`, `TARGET_IS_TM4C123_RB1`. Enable C99 mode and the FPU.

## Code layout

```
firmware/src/
  main.c       monitoring loop, retune decision, UART status
  rf_meas.c    dBm, return loss, |Γ|, VSWR
  tuner.c      hill climb + coarse scan
  hal.c        ADC, SPI to the relay drivers, LEDs, UART, SysTick
  rf_config.h  calibration and tuning constants
firmware/test/
  test_tuner.c simulated network and load
tools/
  lnetwork_calc.py
```
