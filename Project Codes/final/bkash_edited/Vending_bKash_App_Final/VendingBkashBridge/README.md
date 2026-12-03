# Vending Payment App — Final

## Roles

- **ATmega32** — central vending-machine controller
- **Bluetooth Module** — wireless bridge between phone and ATmega32
- **Android phone** — validates the incoming bKash receive notification

The Bluetooth Module is implemented using ESP32 hardware, but the app refers to it only by its system role so the ATmega32 remains clearly identified as the central controller.

## Payment behavior

- underpayment -> no dispense -> full received amount offered as RFID credit
- exact payment -> dispense normally
- overpayment -> dispense -> change offered as RFID credit
- dispense failure after sufficient payment -> full received amount offered as RFID credit

## Notification verification

- package: `com.google.android.apps.messaging`
- title/sender: `bKash`
- amount: parsed only from `You have received Tk <amount>`
- transaction ID: parsed from `TrxID <id>`
- duplicate transaction IDs are rejected

## Bluetooth device

Pair with `Vending-bKash`, then press **Connect Bluetooth Module**.

## Phone -> Bluetooth Module protocol

`PAYMENT_RECEIVED:<actualAmount>:<trxid>`

Example: `PAYMENT_RECEIVED:70:DII8ABC123`

## Visual design

The final interface keeps the same workflow, with a compact retro sunset palette: deep plum, sunset orange, magenta, peach and cream, plus small vending-machine-inspired text ornaments. Diagnostics remain behind **Show / hide diagnostics**.
