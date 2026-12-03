# Final Vending Machine Connections

## Main controllers

- ATmega32 = main vending controller
- ESP32 = phone/Bluetooth bridge for bKash confirmation
- Android phone = listens for real bKash SMS notification and sends verified payment confirmation to ESP32

---

# ATmega32 pin map

## Product selection touch sensors

| Function | ATmega32 pin |
|---|---|
| Slot 1 touch OUT | PA0 |
| Slot 2 touch OUT | PA1 |

Both TTP223 modules:

- VCC -> 5 V
- GND -> common GND

The selected slot touch sensor is also reused later as the RFID BUY-confirmation touch.

---

## Payment-method touch sensors

| Function | ATmega32 pin |
|---|---|
| RFID selector OUT | PA2 |
| bKash selector OUT | PA3 |

Both TTP223 modules:

- VCC -> 5 V
- GND -> common GND

---

## HC-SR04 ultrasonic sensor

| HC-SR04 | ATmega32 |
|---|---|
| TRIG | PA4 |
| ECHO | PA5 |
| VCC | 5 V |
| GND | common GND |

The HC-SR04 is shared by both product slots.

Current product-detection threshold:

- 18 cm

Current dispense timeout:

- 6 seconds

---

## Slot motors / continuous-rotation servos

| Function | ATmega32 pin |
|---|---|
| Slot 1 motor signal | PD5 / OC1A |
| Slot 2 motor signal | PD4 / OC1B |

Motor/servo power:

- Use a suitable external servo supply.
- Do not rely on the ATmega32 regulator for motor current.
- Servo supply GND must be common with ATmega32 GND.

Important firmware behavior:

- both PWM outputs are disconnected while idle
- both PWM outputs are disconnected during payment selection
- both PWM outputs are disconnected while waiting for RFID/bKash
- only the selected motor receives PWM after verified payment
- both motor outputs are disconnected after successful detection or timeout

Current calibration values:

- Slot 1 STOP = 3070
- Slot 1 RUN = 2500
- Slot 2 STOP = 3070
- Slot 2 RUN = 2500

---

## ESP32 UART link

### ATmega32 -> ESP32

| ATmega32 | ESP32 |
|---|---|
| PD1 / TXD | D16 / GPIO16 / RX2 |

This direction MUST use a 5 V to 3.3 V divider because the ATmega32 TX output is 5 V logic.

Recommended divider:

```text
ATmega32 PD1 / TXD
        |
       1 kΩ
        |
        +------> ESP32 D16 / GPIO16 / RX2
        |
       2 kΩ
        |
       GND
```

### ESP32 -> ATmega32

| ESP32 | ATmega32 |
|---|---|
| D17 / GPIO17 / TX2 | PD0 / RXD |

This direction can be connected directly.

### Ground

```text
ESP32 GND <------> ATmega32 GND
```

UART settings:

- 9600 baud
- 8 data bits
- no parity
- 1 stop bit

---

# ESP32 power

During development/final demo:

- power ESP32 through its USB connector
- leave ESP32 VIN unconnected
- connect ESP32 GND to ATmega32/common GND

Do not connect ATmega32 5 V TX directly to ESP32 RX.

---

# RC522 RFID module

| RC522 | ATmega32 |
|---|---|
| SDA / SS | PB4 |
| MOSI | PB5 |
| MISO | PB6 |
| SCK | PB7 |
| RST | PD2 |
| VCC | 3.3 V |
| GND | common GND |

Important:

- RC522 must be powered from 3.3 V
- Key A = FF FF FF FF FF FF
- balance is stored in MIFARE Classic block 4

Block 4 format:

```text
byte 0 = 0x42
byte 1 = 0x4C
byte 2 = balance high byte
byte 3 = balance low byte
```

---

# I2C LCD

| LCD | ATmega32 |
|---|---|
| SDA | PC1 |
| SCL | PC0 |
| VCC | 5 V |
| GND | common GND |

LCD address used in firmware:

- 0x27

---

# Indicator LEDs

| Function | ATmega32 pin |
|---|---|
| Sonar/drop indicator LED | PD6 |
| Dispense indicator LED | PD7 |

Use suitable current-limiting resistors with the LEDs.

---

# ATmega32 power notes

- ATmega32 VCC -> regulated 5 V
- ATmega32 GND -> common GND
- AVCC must also be powered because Port A is used for touch sensors and sonar
- all grounds must be common:
  - ATmega32
  - ESP32
  - RC522
  - LCD
  - touch sensors
  - HC-SR04
  - servo/motor supply

---

# Final Port A allocation

| Pin | Final function |
|---|---|
| PA0 | Slot 1 touch |
| PA1 | Slot 2 touch |
| PA2 | RFID payment selector |
| PA3 | bKash payment selector |
| PA4 | HC-SR04 TRIG |
| PA5 | HC-SR04 ECHO |
| PA6 | Free |
| PA7 | Free |

---

# Final Port D allocation

| Pin | Final function |
|---|---|
| PD0 / RXD | UART RX from ESP32 D17 |
| PD1 / TXD | UART TX to ESP32 D16 through divider |
| PD2 | RC522 RST |
| PD3 | Free |
| PD4 / OC1B | Slot 2 motor |
| PD5 / OC1A | Slot 1 motor |
| PD6 | Sonar/drop LED |
| PD7 | Dispense LED |

---

# Final bKash communication flow

```text
User selects product
        ↓
User selects bKash
        ↓
ATmega32 sends:
BKASH_START:<price>
        ↓
ESP32 sends phone:
PAYMENT_REQUEST:<price>
        ↓
User makes real bKash payment
        ↓
Phone receives bKash SMS
        ↓
Android app verifies:
- Google Messages source
- title = bKash
- "You have received Tk <amount>"
- amount matches pending price
- valid TrxID exists
- TrxID has not already been used
        ↓
Android app sends ESP32:
PAYMENT_OK:<amount>:<trxid>
        ↓
ESP32 sends ATmega32:
BKASH_OK:<amount>
        ↓
ATmega32 dispenses selected product
```

Current bKash payment window:

- 2 minutes

If no valid confirmation arrives within 2 minutes:

- ATmega sends `BKASH_CANCEL`
- transaction returns to product selection

---

# Final RFID payment flow

```text
Select product
        ↓
Select RFID
        ↓
Scan RFID card
        ↓
Read and cache balance block
        ↓
Show balance and selected price
        ↓
Touch same slot button to confirm purchase
        ↓
Deduct selected price
        ↓
Write + read-back verify
        ↓
Dispense selected motor
```

If RFID-paid dispensing fails:

- refund must go back to the same payer RFID card
- exact original balance is restored

---

# Final bKash dispense-failure refund flow

If bKash payment was verified but no product is detected within 6 seconds:

```text
DISPENSE FAILED
        ↓
Offer RFID credit refund
        ↓
Wait up to 15 seconds
        ↓
User taps a valid vending RFID card
        ↓
selected product price is added as RFID credit
```

Unlike the RFID-payment refund:

- bKash refund may go to any valid vending RFID card
- there is no original RFID payer UID for a bKash transaction

---

# Final prices

| Slot | Price |
|---|---:|
| Slot 1 | 50 Tk |
| Slot 2 | 25 Tk |

---

# Final firmware files

- `ATmega_Final.cpp`
- `ESP32_Final.ino`

These are the locked-in firmware files corresponding to this connection map.
