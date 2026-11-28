/*
 * board_config.h — the ONE place where board-specific values live.
 *
 * The Module ASR (CI1302) talks to the host MCU over a plain 3.3 V UART
 * (module TX -> host RX, module RX -> host TX, plus GND and 5 V/3.3 V power).
 *
 * Where to find the pins for each board
 * --------------------------------------
 * Core Basic / Core Fire / Core2 (classic ESP32):
 *   Use Grove PORT.A, which is wired to GPIO16 (RX) and GPIO17 (TX).
 *   IMPORTANT (Core Basic only): the side DIP switches must be set so that
 *   G16/G17 are routed to the PORT.A socket (switches 1 and 2 toward the
 *   socket side, see the silkscreen next to the DIP block). If the switches
 *   point the other way, G16/G17 go to the header pins instead and the
 *   module will appear dead ("no signal" in the status panel).
 *   Pinout reference: https://docs.m5stack.com/en/core/core_basic
 *   (Fire: https://docs.m5stack.com/en/core/m5stack_fire,
 *    Core2: https://docs.m5stack.com/en/core/m5stack_core2)
 *
 * CoreS3 (ESP32-S3):
 *   Grove PORT.A is GPIO2/GPIO1. Here GPIO2 is used as RX (module TX) and
 *   GPIO1 as TX (module RX). Pinout reference:
 *   https://docs.m5stack.com/en/core/M5Stack%20CORES3
 *   If no bytes ever arrive, try swapping RX/TX.
 *
 * NOTE (all classic-ESP32 boards): GPIO18/GPIO23 are the display SPI bus —
 * never put the module UART on those pins.
 */
#pragma once

// UART port object used to talk to the module (all boards).
#define ASR_SERIAL Serial1

// Module UART baud rate (fixed in the module firmware).
#define ASR_UART_BAUD 115200

#if defined(CONFIG_IDF_TARGET_ESP32S3)
  // M5Stack CoreS3 — Grove PORT.A
  #define ASR_UART_RX 2   // module TX -> host RX
  #define ASR_UART_TX 1   // host TX   -> module RX
#else
  // M5Stack Core Basic / Fire / Core2 — Grove PORT.A
  #define ASR_UART_RX 16  // module TX -> host RX
  #define ASR_UART_TX 17  // host TX   -> module RX
#endif
