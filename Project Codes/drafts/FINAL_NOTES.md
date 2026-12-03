# TWO-SLOT V4 FIX

## Symptoms
- Newly added continuous-rotation servo spins at idle.
- LCD reaches `Scan RFID... / Slot 1` or `Slot 2`, but RFID does not respond.

## Fix 1: do not continuously drive idle servos
The previous two-slot firmware enabled both OC1A and OC1B continuously and
used the same nominal STOP value for both physical servos.

Continuous-rotation servo neutral calibration is unit-specific, so Motor 2
can rotate even when Motor 1 stops at the same OCR value.

V4 behavior:
- idle / slot selection: OC1A and OC1B disconnected
- RFID scan: OC1A and OC1B disconnected
- payment processing: OC1A and OC1B disconnected
- verified payment: only the selected motor channel is connected
- successful sonar detection: STOP pulse briefly, then PWM disconnected
- 6-second timeout: both PWM channels disconnected immediately

## Fix 2: clean RC522 state before scan
After a slot is chosen, V4 calls `RC522_Init()` before showing `Scan RFID`.
This is between transactions, so it does not interfere with Crypto1.

## Why this can fix both observed symptoms
A continuously running servo can cause:
- supply voltage dips
- ground noise
- EMI/RF noise

The MFRC522 is sensitive to this. Removing idle servo PWM removes the
unnecessary motor activity while RFID is trying to detect the card.

## Connections remain unchanged
Slot 1 touch: PA0
Slot 2 touch: PA1

Slot 1 motor signal: PD5 / OC1A
Slot 2 motor signal: PD4 / OC1B

HC-SR04:
TRIG: PD0
ECHO: PD1

RC522:
SS: PB4
MOSI: PB5
MISO: PB6
SCK: PB7
RST: PD2

LCD:
SCL: PC0
SDA: PC1

## First hardware test
1. Flash V4.
2. Power the machine.
3. At `SELECT PRODUCT`, neither servo should rotate.
4. Select Slot 1.
5. At `Scan RFID... / Slot 1`, neither servo should rotate.
6. Present the RFID card.
7. Verify that balance reading continues.

If Motor 2 still rotates even when its signal is disconnected/LOW, remove
its signal wire temporarily:
- if it still rotates, the problem is servo/power hardware;
- if it stops, its neutral calibration needs adjustment.

For reliable operation, power the servos from an adequate supply and keep
their ground common with the ATmega32 ground.
