# Module firmware

How `M5StackASR_generalized.bin` is built and what differs from the stock
M5Stack / ChipIntelli firmware.

## What was changed

| File | Change |
|---|---|
| `components/msg_com/voice_module_uart_protocol.c` | **The generalisation.** Recognition results are sent as `0` = wake word, `1`…`8` = slot, instead of the Chinese semantic ids. Unknown ids pass through. |
| `components/cmd_info/prompt_player.c` | If a prompt id is missing from the compiled command table, the voice with the same number is played instead of silently skipping. Without this the module started recording before any prompt had finished. |
| `projects/de_asr/src/cwsl_app_sample1.c` | Slot prompts play voice `1001`…`1008` directly; "say it again" and "too short" play voices `404` / `405` directly. |
| `projects/de_asr/src/system_msg_deal.c` | The wake answer plays voice `219` ("I'm here") in both the sleeping and the already-awake case. |
| `projects/de_asr/src/de_learn.c` | Command channel used by the host: learn wake word, learn slot, delete all, get status, exit learning — plus the events the host shows in its log. |
| `projects/de_asr/src/middle_device.c`, `src/device/device.h` | Route every recognised slot to the host. |
| `projects/de_asr/src/user_config.h` | Protocol on UART0, log on UART1, 115200 baud, VMUP v2, CWSL (learn-your-own-words) enabled, MP3 prompt playback, amplifier control, **internal RC oscillator** (the module has no crystal — enabling an external one makes it not boot). |

The identifier mapping lives in `vmup_generalize_semantic_id()`:

| Chinese semantic id | Slot |
|---|---|
| 60005 | wake word → `0` |
| 1005, 1006, 2002, 2003, 3002, 3003, 4002, 4003 | slots 1…8 → `1`…`8` |

## The voice bank

The module stores 217 sound entries. All of them were replaced:

- **215 entries are silence.**
- `15` = **"OK"**
- `219` = **"I'm here"**

That is what makes the module language neutral and quiet. `voice_builder/`
contains the script that regenerates this bank: it renders the two phrases with
the Windows text-to-speech engine and packs them into the container format the
CI1302 expects. It needs `lame.exe` (any LAME build) and writes
`voice_en_all.bin`.

## Rebuilding from source

You need the ChipIntelli CI1302 SDK (`ci130x_sdk`) that matches this project
layout, plus the Nuclei Studio RISC-V toolchain. Neither is included here.

1. Copy the contents of `changed_files/ci130x_sdk/` over a clean SDK tree.
2. Put the toolchain `bin` directories on `PATH`.
3. Build the code:
   ```
   cd ci130x_sdk/projects/de_asr/project_file
   make -j8
   ```
   Result: `firmware/user_code/user_code.bin`.
4. Build the voice bank with `voice_builder/build_voice.ps1` and place the
   result at the SDK's `firmware/voice/voice.bin`.
5. Pack the image with `ci-tool-kit.exe make-firmware` from the folder holding
   the tool's `config.ini`. The partition addresses used here:

   | Partition | Address | Size |
   |---|---|---|
   | user_code | 0x4000 | 0x2D000 |
   | asr model | 0x31000 | 0x18000 |
   | dnn model | 0x49000 | 0xE8000 |
   | voice | 0x131000 | 0x85000 |
   | user_file | 0x1B6000 | 0x46000 |
   | nv data | 0x1FC000 | 0x4000 |

   The firmware verifies a checksum over the partition table at flash offset
   `0x2000`, so hand-editing the image is not a practical route — rebuild it.

## Protocol the host speaks

Frame: `A5 FC <length:16 little-endian> <type> <command> <sequence> <data…> <checksum:16> FB`

| Direction | Type | Command | Meaning |
|---|---|---|---|
| module → host | 0xA3 | 0xB0 / 0xB1 / 0xB2 | power on / wake window opened / wake window closed |
| module → host | 0xA3 | 0xC0…0xC9 | learning events (ready, recording, success, failed, conflict, too short, template full, all deleted) |
| module → host | 0xA1 | 0x91 | recognition result: id (0 = wake, 1…8 = slot) + confidence |
| host → module | 0xA0 | 0xB0…0xB4 | learn wake word / learn slot / delete all / get status / exit learning |
| module → host | 0xA2 | 0xB3 | status answer: wake registered, slots used, slots free |
