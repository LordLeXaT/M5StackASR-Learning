# Flashing the module

One-time operation. **It cannot be undone** — see the limitations in the
[top-level README](../README.md).

## What you need

- Windows PC
- The module in the socket of an M5Stack host (or otherwise powered)
- A USB-C cable to the **module's own USB-C connector**
- The tool in [`flashing_tool/`](flashing_tool/)

## Steps

1. Open `flashing_tool/` and start **`PACK_UPDATE_TOOL.exe`**.
   The interface is Chinese, but there is an **English** button that switches
   the labels over.
2. Put the module into download mode: move its mode switch to **DOWNLOAD**.
3. Connect the module's USB-C to the PC. A serial port appears
   (the module uses a CH340 chip — if no port shows up, install the CH340
   driver from M5Stack first).
4. In the tool, select that serial port.
5. Press **RST** on the module. The tool starts writing. Wait until it reports
   success.
6. Move the mode switch back to **NORMAL** and **unplug the module's USB-C**.

Step 6 matters: the module's USB connector shares the same UART that the host
uses. If a cable stays connected, the host cannot talk to the module.

## About `config.ini`

It points the tool at the image:

```ini
[UPDATE]
firmware-path=./M5StackASR_generalized.bin
```

The path is relative to the tool folder, so the folder can live anywhere.
If the tool complains that it cannot find the firmware file, change that line
to the full absolute path of the `.bin` file.

## After flashing

The learned words are gone. Re-learn the wake word and the slots through the
web page — see [`../learning_firmware/README.md`](../learning_firmware/README.md).

## If the tool does not start

`PACK_UPDATE_TOOL.exe` normally runs on its own. If your Windows refuses to
start it, get the tool from the official M5Stack CI-03T serial burning software
package and copy `config.ini` and the `.bin` file next to it.
