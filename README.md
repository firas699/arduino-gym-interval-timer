# Arduino Gym Interval Timer (FT800/FT801)

An interval timer for gym workouts on a Bridgetek touch display with an FT800/FT801 chip (EVE1).
It shows an animated countdown with rings: **blue** = time left in the current set or rest,
**green** = remaining sets, **red** = remaining cycles.

This project is based on the `gyminterval_EVE1` example by Bridgetek (see [License](#license))
and contains many bug fixes (see [Changes from the original](#changes-from-the-original)).

![Setup screen](docs/setup.png)

## Requirements

| What | Details |
| --- | --- |
| Display | Bridgetek module with **FT800/FT801**, resolution **480×272 (WQVGA)**. For 320×240 use `eve.setup(QVGA)` in `eve_example.ino`. |
| Board | Arduino with SPI (the library was developed with Arduino Zero and Leonardo). |
| Wiring | SPI (SCK, MOSI, MISO), **CS → D10**, **PD → D9**, 5 V and GND. The pins are defined in the library (`EVE_MCU.cpp`). |
| Library | **Bridgetek_EVE1** (version 1.1.2). Install it via *Sketch → Include Library → Manage Libraries…* or from [github.com/Bridgetek/EVE1-Arduino-Dev](https://github.com/Bridgetek/EVE1-Arduino-Dev). |
| IDE | Arduino IDE. The folder **must be named `arduino-gym-interval-timer`** (same as the main sketch file). |

## Usage

1. Open `arduino-gym-interval-timer.ino`, select your board and upload.
2. At start-up, tap the three touch calibration dots. The calibration is not stored, so this happens at every start.
3. **Setup screen:** tap a field (it turns green) and change its value with the scroll ring around **GO**.

   | Field | Meaning | Range |
   | --- | --- | --- |
   | CYCLES | Number of cycles | 1–99 |
   | SETS PER CYCLE | Sets per cycle | 1–99 |
   | SET TIMER | Length of one set | 0:05–59:59 |
   | RECOVERY TIME (left) | Rest between cycles | 0:05–59:59 |
   | RECOVERY TIME (middle) | Rest between sets | 0:05–59:59 |

   The total **workout length** is shown at the bottom. Tap **GO** to start.
4. **Timer screen:** **PAUSE** (stops / **GO!** resumes), **SKIP** (ends the current set or rest immediately),
   **FINISH** (ends the workout after 10 s; tap again to end it immediately).
   Sounds: clicks during the last 3 seconds, bells at the end of a set or rest.

![Start screen](docs/start.png) ![Timer screen](docs/timer.png)

*Screenshots are taken from the original Bridgetek example.*

## Files

| File | Content |
| --- | --- |
| `arduino-gym-interval-timer.ino` | `setup()`/`loop()`, platform functions (time, calibration storage) |
| `eve_example.ino/.h` | Display start-up, setup screen and timer screen |
| `workout.ino/.h` | Workout sequence logic (no display access) |
| `arcs.ino/.h` | Drawing the rings and the scroll ring |
| `fonts.ino/.h` | ROM fonts (size, character widths) |
| `sound.ino/.h` | Sounds |
| `touch.ino/.h` | Touch calibration and buttons |
| `trig_furman.ino/.h` | Sine/cosine for angles in "Furman" units (65536 = full turn) |
| `docs/` | Screenshots |
| `LICENSE` | License text |

## Changes from the original

**Bug fixes**
- **Buttons on the timer screen did not work:** the touch areas of FINISH/SKIP/PAUSE were only about 5×1 pixels (missing conversion to 1/16 pixel).
- **No sound:** `enableSound()` was never called, so the volume stayed at 0 after start-up.
- **"WORKOUT LENGTH" was drawn outside the screen** (480×272) and calculated incorrectly. It now matches the real duration exactly (e.g. 22:15 instead of 24:00 with the default values).
- **Display list overflow:** with many cycles and sets (about 50 ring segments in total, e.g. 25 + 25) the screen was corrupted. From 20 segments per ring on, a continuous progress ring is drawn instead.
- **Short arcs** (last 2 seconds of a 90 s set, first second of a long rest) were drawn as an almost closed ring.
- After each rest there was an extra "0" second; after "Workout Complete" a full rest (e.g. 60 s) was still running – now 10 s.
- The scroll ring "jumped" when the finger was put down again; messages appeared faded or not at all when replacing another one; **FINISH in pause mode never ended the workout**.
- `millis()` overflow after about 49 days, 16-bit overflows (Arduino Leonardo/Uno, e.g. for workout lengths above 18 h), characters above 127.
- After a display error the program no longer freezes but restarts the display.

**Clean-up:** removed unused variables and declarations, corrected comments and file names,
updated the README to match the files (`-Wall -Wextra`: 12 warnings → 0).

## Limitations

- Not tested on real hardware. It was checked with a simulation (fake EVE) on a PC and compiled with
  `avr-g++` (Leonardo) and `g++`. Please check the appearance and sound once on the real device.
- The touch calibration is not stored (`platform_calib_*` in `arduino-gym-interval-timer.ino`).

## License

The original code is by Bridgetek Pte. Ltd. and is licensed under the terms in the file headers and in
[`LICENSE`](LICENSE) (MIT). The changes in this repository are "Adapted Software" in the sense of those
terms; Bridgetek has no liability for them.
