# V4 real bKash automatic payment detector

## Confirmed real notification format

The receiving phone showed:

Package:
`com.google.android.apps.messaging`

Title:
`bKash`

Text:

`You have received Tk 50.00 from ... Fee Tk 0.00. Balance Tk 292.46. TrxID DII2LV2ZQ2 at 18/09/2026 03:27`

V4 is now written specifically around that observed format.

## Auto-approval conditions

A payment is accepted only when ALL of these are true:

1. Vending machine currently has a pending bKash request.
2. Notification package is exactly:
   `com.google.android.apps.messaging`
3. Notification title is exactly:
   `bKash`
4. Text contains:
   `You have received Tk <amount>`
5. Parsed amount exactly equals the ATmega-requested price.
6. Text contains:
   `TrxID <id>`
7. That TrxID has not already been accepted.

The parser does NOT use the Fee or Balance values as the payment amount.

## Install

1. Open this V4 project in Android Studio.
2. Connect the same Android phone.
3. Press Run.
4. Android Studio should update the existing app.
5. Confirm Notification Access is still enabled.
6. Connect the app to `Vending-bKash`.

## Test real payment

1. Turn ON:
   `Auto-approve verified bKash SMS payments`
2. Select Slot 1 or Slot 2.
3. Select bKash.
4. App should show the matching pending amount.
5. Send the exact real bKash payment.
6. Google Messages receives the bKash SMS.
7. The app verifies source/title/amount/TrxID.
8. App sends:
   `PAYMENT_OK:<amount>:<trxid>`
9. ESP32 verifies pending amount and sends:
   `BKASH_OK:<amount>`
10. ATmega starts the selected dispenser.

## Expected examples

Slot 1:
- pending price = 50
- SMS = `You have received Tk 50.00 ...`
- accepted

Slot 2:
- pending price = 25
- SMS = `You have received Tk 25.00 ...`
- accepted

If pending price is 50 but the incoming SMS says Tk 25.00:
- rejected
- no motor action

If a previously used TrxID is seen again:
- rejected by the bridge
- no motor action

## Keep the phone bridge connected

The Android app's foreground Bluetooth service should remain connected to
`Vending-bKash` during vending operation.
