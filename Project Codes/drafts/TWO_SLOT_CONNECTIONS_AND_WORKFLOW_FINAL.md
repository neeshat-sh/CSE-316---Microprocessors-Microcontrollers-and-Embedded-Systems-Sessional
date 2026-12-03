# Two-Slot Vending Machine — Connections and Workflow

## Feasibility
One ATmega32 is sufficient for the current two-slot design.

Timer1 already has two hardware PWM outputs that can share the same 50 Hz servo period:
- **OC1A = PD5** → Slot 1 motor
- **OC1B = PD4** → Slot 2 motor

`ICR1 = 39999` remains the common 20 ms TOP, while `OCR1A` and `OCR1B` independently control each continuous-rotation servo.

Only one motor is started per transaction.

## Revised connections

### MFRC522 — unchanged
| MFRC522 | ATmega32 |
|---|---|
| SDA / SS | PB4 |
| MOSI | PB5 |
| MISO | PB6 |
| SCK | PB7 |
| RST | PD2 |
| VCC | 3.3 V |
| GND | Common GND |

### I2C LCD — unchanged
| LCD | ATmega32 |
|---|---|
| SCL | PC0 |
| SDA | PC1 |
| VCC | 5 V |
| GND | Common GND |

### Slot touch sensors
| Function | ATmega32 |
|---|---|
| Slot 1 TTP223 OUT | PA0 |
| Slot 2 TTP223 OUT | PA1 |

Both TTP223 modules:
- VCC → 5 V
- GND → common GND

The same product button is used twice:
1. it selects the slot at the READY screen;
2. after RFID balance/price are shown, touching that same slot button confirms BUY.

This requires only **one new touch sensor** compared with the working baseline.

### Motors
| Motor | ATmega32 |
|---|---|
| Slot 1 servo signal | PD5 / OC1A |
| Slot 2 servo signal | PD4 / OC1B |

Initial code calibration:
- Slot 1 STOP = 3070
- Slot 1 RUN = 2500
- Slot 2 STOP = 3070
- Slot 2 RUN = 2500

Slot 2 has separate constants so it can be calibrated independently later.

Use a suitable servo supply and keep servo grounds common with ATmega32 GND.

### HC-SR04 — unchanged and shared
| HC-SR04 | ATmega32 |
|---|---|
| TRIG | PD0 |
| ECHO | PD1 |
| VCC | 5 V |
| GND | Common GND |

This version assumes products from both slots pass through the same drop-detection area.

If the final mechanical design has two separate chutes that cannot be observed by one sensor, a second detector can be added later. No sonar wiring change is needed now.

### Indicators — unchanged
| Function | ATmega32 |
|---|---|
| Sonar/drop LED | PD6 |
| Dispense LED | PD7 |

## Prices
- Slot 1 = **50 Tk**
- Slot 2 = **25 Tk**

The code uses `selectedSlot` and `selectedPrice`; payment no longer assumes one fixed price.

## Workflow
1. LCD shows `SELECT PRODUCT / S1:50 S2:25`.
2. PA0 selects Slot 1; PA1 selects Slot 2.
3. LCD confirms selected slot and price.
4. User scans RFID.
5. Existing reliable RFID flow is preserved: select → authenticate → read block 4 once → cache full block.
6. LCD shows card balance and the selected slot price.
7. User touches the **same selected slot button** again to confirm BUY.
8. RFID deduction uses `selectedPrice` and is write/read-back verified.
9. LCD always shows the new deducted balance before dispensing.
10. Only the selected motor starts.
11. Shared HC-SR04 monitors the drop.
12. Selected motor stops on object detection (<18 cm) or 6-second timeout.
13. On timeout, same-card refund restores the exact original balance, so Slot 1 refunds 50 and Slot 2 refunds 25 automatically.
14. After card removal, the machine returns to product selection; no stale slot selection is reused.

## Existing reliability behavior preserved
- MFRC522 gain remains `0x48` / 33 dB.
- One MIFARE read before BUY; cached block is used for payment.
- No second pre-write MIFARE read.
- Detailed two-stage write errors remain.
- Read-back recovery after ambiguous ACK loss remains.
- Only the original payer UID can receive timeout refund.
- Refund restores exact original balance and is read-back verified.
- Three consecutive no-card checks remain for removal.
- Full RC522 reset remains between transactions, not during payment.
- Motor starts only after verified payment.
- Six-second cutoff remains Timer1-overflow based.

## New ATmega32 resources used
Only two new resources are consumed:
- **PA1** → Slot 2 touch sensor
- **PD4 / OC1B** → Slot 2 servo PWM

No existing tested connection needs to move.
