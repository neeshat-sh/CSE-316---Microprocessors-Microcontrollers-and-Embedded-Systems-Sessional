# Vending bKash Bridge Android app

This is a native Android Java project for the vending-machine prototype.

It talks to the ESP32 firmware `ESP32_BKASH_PHONE_BRIDGE.ino` over
Bluetooth Classic SPP.

## Current protocol

ESP32 -> phone:

- `PAYMENT_REQUEST:50`
- `PAYMENT_REQUEST:25`
- `PAYMENT_CANCELLED`
- `PAYMENT_ACCEPTED:<amount>`
- `PONG`
- `STATUS:...`

Phone -> ESP32:

- `PAYMENT_OK:<amount>:<trxid>`
- `PAYMENT_FAIL`
- `PING`
- `STATUS`

## Safety behavior

Automatic notification approval does nothing unless:

1. the ESP32 has announced a pending payment,
2. auto-approval is enabled in the app,
3. an exact source-package filter is saved,
4. the notification came from that exact package,
5. the parser finds an amount,
6. that amount exactly equals the pending vending price,
7. the parser finds a transaction ID,
8. that transaction ID has not already been accepted.

The notification parser is intentionally generic for the first build.
After one real bKash payment is observed, tighten the parser to the exact
notification format.

## Build

Open this folder in Android Studio.

The project uses:
- Java
- compileSdk 34
- minSdk 26
- targetSdk 34
- Android Gradle Plugin 8.6.1

No third-party app libraries are required.
