# ASR Learning Firmware (M5Stack + Module ASR CI1302)

Learning / configuration firmware for M5Stack hosts that drive an
**M5Stack Module ASR** (CI1302, part no. M147, board variant CI-03T) over
UART. The module does the speech recognition; this firmware lets you:

- learn **one wake word** and **eight command slots** from a web page,
- see live status on the LCD (AP name, WiFi password, IP, mode, last
  recognised id),
- run your own code when a word is recognised (`src/actions.cpp`).

The module firmware is **language neutral**: recognition results carry ids
`0 = wakeword`, `1..8 = slot1..slot8`. Labelling is done entirely on the
host, so translating the product to another language only means changing
the labels in this firmware. Everything here is English.

## Supported boards

| Environment | Board id | Hardware tested |
|---|---|---|
| `m5stack-corebasic` | `m5stack-core-esp32` | **yes** |
| `m5stack-fire` | `m5stack-fire` | no (same ESP32 pinout as Core Basic) |
| `m5stack-core2` | `m5stack-core2` | no (same ESP32 pinout as Core Basic) |
| `m5stack-cores3` | `m5stack-cores3` | no (ESP32-S3, Grove PORT.A = G2/G1) |

All board-specific values (UART pins) live in **one** file:
[`src/board_config.h`](src/board_config.h).

## Wiring

The Module ASR talks 3.3 V UART: **module TX → host RX**, **module RX →
host TX**, plus GND and power.

| Board | Port | Host RX | Host TX | Notes |
|---|---|---|---|---|
| Core Basic | Grove PORT.A | G16 | G17 | **DIP switches must route G16/G17 to the socket** (see silkscreen next to the DIP block); otherwise the module looks dead |
| Fire | Grove PORT.A | G16 | G17 | — |
| Core2 | Grove PORT.A | G16 | G17 | — |
| CoreS3 | Grove PORT.A | G2 | G1 | if no bytes arrive, swap RX/TX |

Never put the module UART on G18/G23 — those are the display SPI bus on the
classic-ESP32 boards.

## Build and flash (PlatformIO)

```
pio run -e m5stack-corebasic              # build
pio run -e m5stack-corebasic -t upload    # flash
pio run -e m5stack-corebasic -t monitor   # serial monitor, 115200
```

Replace the environment name for the other boards. If `pio` is not on your
PATH, use `~\.platformio\penv\Scripts\pio.exe` (Windows).

## First start

1. Flash the firmware and power the host.
2. The LCD immediately shows the access point name, the WiFi password and
   the IP — no serial console needed. Defaults (edit the marked constant
   block at the top of `src/main.cpp` to change them):
   - SSID: `ASR-Learn`
   - Password: `learntospeak`
   - IP: `http://192.168.4.1`
3. Join that network with a phone or laptop (2.4 GHz only on the ESP32
   boards) and open `http://192.168.4.1`. A phone should pop the captive
   portal up automatically.

This firmware is **access point only**: it never connects to your home
network, never scans and stores no credentials.

## Learning flow

1. Open the web UI. The status panel shows: module present, wake word
   registered, slots used x/8, free slots.
2. Press **Learn wake word** — the LCD shows *Prompt playing...*, then
   **SPEAK NOW** in yellow: say your wake word clearly. The module stays
   **silent** while learning — that is what keeps it language neutral — so
   the LCD and the event log are your only cues. The log shows each step
   (success / too short / conflict / retry).
3. Press **Learn** on slot1 … slot8 to assign one command word per slot.
4. **Delete all learned entries** wipes wake word and slots;
   **Exit learning mode** returns the module to recognition.
5. When a word is recognised, the LCD shows `wakeword` or `slotN`, the
   event log records it with a score, and the matching function in
   `src/actions.cpp` runs from the main loop — put your own code there.
   The functions are called from `loop()` only, so brief blocking is fine.

## Troubleshooting

- **Status panel says "no signal" / "Module: no signal"**
  - Core Basic: check the DIP switches route G16/G17 to PORT.A.
  - Check TX/RX are crossed (module TX → host RX) and GND is connected.
  - CoreS3: try swapping G1/G2.
  - The module needs a few seconds after power-on before it answers.
- **Web page does not open** — make sure you joined `ASR-Learn` and browse
  to `http://192.168.4.1` (http, not https). ESP32 boards support 2.4 GHz
  networks only.
- **Learning always fails with "too short"** — speak a bit longer and
  louder, ~30 cm from the module microphone.
- **First command after the wake word is ignored** — after saying "I'm here"
  the module switches from its wake model to its command model and discards
  anything heard during that switch. Wait about a second after the answer,
  then give the command.
- **"Word in use"** — the module rejects words that clash with its
  built-in commands; pick a different word.
- **Nothing on the LCD** — reflash; the status screen is drawn in `setup()`
  and needs no serial connection.
