# M5StackASR-Learning

Offline voice recognition for M5Stack hosts, with **words you choose yourself**.

> ## Built with help of AI
>
> This project was created with assistance from an AI coding assistant, on real
> hardware, over many iterations. The firmware, the build scripts and the
> documentation in this repository are AI-generated and were verified against a
> real M5Stack Core Basic plus an M5Stack Module ASR. Read that as: the happy
> path works, the corners are not exhaustively tested.

## What this does

An [M5Stack Module ASR](https://docs.m5stack.com/en/module/Module_ASR)
(CI1302, M5Stack part number **M147**, board variant **CI-03T**) sits in the
socket of an M5Stack host. It recognises speech completely offline — no cloud,
no account, no Chinese vendor app.

You get:

- **One wake word** and **eight command slots**, learned by speaking.
- **Any wording you like.** The recognition is acoustic, so "turn on the lamp",
  "Licht an" and "Peppi" are all equally valid for the same slot.
- A **web page** served by the host for learning and status, over a WiFi access
  point created by the host.
- Two spoken answers only: **"I'm here"** (wake) and **"OK"** (command).

## Why "generalized"

The module ships with a Chinese base word list, and recognition results used to
carry language-specific identifiers from that list. That ties the whole product
to one language.

This firmware changes the result identifiers to neutral numbers:

| Reported id | Meaning |
|---|---|
| `0` | wake word |
| `1` … `8` | user slot 1 … slot 8 |

The module never contains a product word again. What a slot is *called* and what
a slot *does* lives entirely in the host firmware, in one small table.
Translating your product is then a host-side change only.

## Repository layout

```
M5StackASR-Learning/
├── README.md                     this file
├── firmware/
│   ├── README.md                 how to flash the module, step by step
│   ├── M5StackASR_generalized.bin    ready module image
│   └── flashing_tool/            minimal M5Stack flashing tool + config
├── learning_firmware/            PlatformIO project for the M5Stack host
│   └── README.md                 boards, wiring, first start
└── module_firmware/
    ├── README.md                 what was changed in the module firmware
    ├── changed_files/            the modified SDK files, in place
    └── voice_builder/            script that regenerates the voice bank
```

## Quick start

1. **Flash the module** — see [`firmware/README.md`](firmware/README.md).
2. **Flash the host** — build and flash `learning_firmware/`, see
   [`learning_firmware/README.md`](learning_firmware/README.md).
3. **Connect** to the WiFi access point shown on the host display, open the IP
   address shown there, and press *Learn wake word*, then *Learn slot 1*.

## Limitations — please read before you start

These are properties of this modification, not bugs you can work around:

- **One-way change.** The original M5Stack firmware cannot be restored. The
  module's flash cannot be read back, so there is no dump to go back to. Once
  you flash this image, the module only runs this project's firmware.
- **The vendor tooling stops working.** ChipIntelli's SmartPi web configuration
  of the module no longer applies to it.
- **Hard limit: 1 wake word + 8 slots.** The slot count is fixed in the module
  firmware. It cannot be raised without reworking the module firmware.
- **Learning is silent on purpose.** The module gives no spoken instructions;
  the web page tells you when to speak. This was a deliberate choice to keep
  the module language free.
- **Only two sounds**, "I'm here" and "OK", and they are English. They are
  stored as audio in the module.
- **Every flash erases your learned words.** After flashing you must re-learn
  the wake word and all slots.
- **Unplug the module's USB-C while running.** The module's USB connector shares
  the same UART the host uses; leaving a cable in there breaks communication.
- **Short pause after the wake answer.** The module switches its recognition
  model after saying "I'm here" and discards speech during that switch. Wait
  about a second after the answer before giving a command.
- **Hardware tested on M5Stack Core Basic only.** Environments for Core Fire,
  Core2 and CoreS3 are configured from the published pinouts and are **not**
  verified on real hardware.

## Hardware notes for the module

From the module schematic: the CI1302 hangs on **UART0** (PB5 = TX, PB6 = RX),
the speaker amplifier (BE8002D) has its shutdown on **PA6, active low**, and the
module has **no crystal** — it runs on its internal RC oscillator. External
crystal support must stay disabled or the module will not boot.

## Licence and third-party code

The module image contains binary blobs (boot loader, ASR and DNN models) from
ChipIntelli / M5Stack, and `firmware/flashing_tool/` contains their flashing
tool. Those parts are theirs, not mine. Check their terms before redistributing
this repository.
