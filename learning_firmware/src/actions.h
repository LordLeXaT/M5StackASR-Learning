/*
 * actions.h — user action hooks for recognised words.
 *
 * The module reports language-neutral ids:
 *   0     -> wake word          -> wakeword()
 *   1..8  -> user slot 1..8     -> slot1() ... slot8()
 *
 * These functions are called from the main loop() only — never from an
 * interrupt or a web handler — so blocking briefly inside them is safe.
 */
#pragma once

void wakeword(void);

void slot1(void);
void slot2(void);
void slot3(void);
void slot4(void);
void slot5(void);
void slot6(void);
void slot7(void);
void slot8(void);
