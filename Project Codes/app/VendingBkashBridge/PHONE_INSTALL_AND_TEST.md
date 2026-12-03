# How to run Vending bKash Bridge on your Android phone

## A. Before Android Studio

1. Keep the working ATmega V7 firmware.
2. Flash `ESP32_BKASH_PHONE_BRIDGE.ino` to the ESP32.
3. Power the ESP32.
4. On the Android phone, open:
   Settings -> Bluetooth -> Pair new device.
5. Pair with:
   `Vending-bKash`

The app only talks to an already-paired device. It does not perform
Bluetooth scanning.

---

## B. Install Android Studio on the PC

Install the current stable Android Studio from Google's official Android
developer site.

During first launch, allow Android Studio to install:
- Android SDK
- SDK Platform 34 if requested
- platform tools
- build tools
- JDK supplied by Android Studio

---

## C. Open this project

1. Extract `VendingBkashBridge.zip`.
2. Start Android Studio.
3. Choose `Open`.
4. Select the extracted `VendingBkashBridge` folder.
5. Wait for Gradle Sync to finish.

If Android Studio offers to install missing SDK Platform 34 or build tools,
accept it.

Do not create a new project; open this supplied project directly.

---

## D. Enable USB debugging on the phone

On the Android phone:

1. Settings -> About phone.
2. Tap `Build number` seven times.
3. Enter the phone PIN if asked.
4. Go back to Settings.
5. Open `Developer options`.
6. Turn on `USB debugging`.

Menu wording varies by Android manufacturer.

---

## E. Run the app directly from Android Studio

1. Connect the phone to the PC with a USB DATA cable.
2. Unlock the phone.
3. Accept:
   `Allow USB debugging?`
4. In Android Studio, your phone should appear in the device selector.
5. Select the phone.
6. Click the green Run triangle.

Android Studio builds the APK, installs it on the phone, and launches it.

You do not have to manually copy an APK for this method.

---

## F. First-launch permissions

The app may request:

### Nearby devices
Allow it.

This is Android's `BLUETOOTH_CONNECT` permission and is needed to talk to
the paired ESP32.

### Notifications
Allow it.

This is for the app's persistent foreground-service notification while the
Bluetooth bridge is running.

---

## G. Grant notification access

Inside the app, press:

`Open notification-access settings`

Android opens the special Notification Access page.

Enable:

`Vending bKash notification listener`

Android will show a strong privacy warning because notification-listener
access can read notification contents. Accept only if this is the phone you
intend to use for the vending prototype.

Return to the app.

---

## H. Connect the app to the ESP32

1. Make sure the ESP32 is powered.
2. Make sure Android Bluetooth settings already show `Vending-bKash` as
   paired.
3. In the app press:
   `Connect ESP32`

The app should show:

`Bluetooth: connected to Vending-bKash`

A persistent Android notification also keeps the Bluetooth bridge alive.

If connection fails:
- confirm ESP32 is powered,
- confirm it is paired,
- confirm your ESP32 firmware advertises exactly `Vending-bKash`,
- disconnect other Bluetooth-serial apps from the ESP32.

---

## I. First test: PING

In the app press:

`Send PING`

The ESP32 should return:

`PONG`

The live log should show the phone-to-ESP32 and ESP32-to-phone messages.

---

## J. Full manual vending test

### Slot 1

1. On the vending machine select Slot 1.
2. Select bKash.
3. The ATmega sends `BKASH_START:50` to the ESP32.
4. ESP32 sends `PAYMENT_REQUEST:50` to the phone.
5. The Android app should show:
   `Payment pending: 50 Tk`
6. Press:
   `Approve 50 Tk`

The app sends:

`PAYMENT_OK:50:APPTEST50`

ESP32 verifies the pending amount and sends:

`BKASH_OK:50`

to the ATmega.

The vending machine should dispense Slot 1.

### Slot 2

Repeat, but press:

`Approve 25 Tk`

The message is:

`PAYMENT_OK:25:APPTEST25`

---

## K. Discover the real bKash notification

Do NOT enable auto-approval yet.

1. Leave Notification Access enabled.
2. Make one small real bKash payment to the intended receiving account.
3. Wait for the receiver phone to get its normal SMS/app notification.
4. Open Vending bKash Bridge.
5. Look at:
   `Last package`
   `Title`
   `Captured text`
   `Parser result`

The app records notification package/title/body for discovery.

It ignores its own bridge notification.

If the generic parser recognizes the amount and TrxID, they are displayed.

If not, copy the displayed notification text and update
`NotificationParser.java` to the real format.

---

## L. Configure the allowed notification source

After receiving a genuine payment notification:

1. Press:
   `Use last package`
2. Verify that the source-package field now contains the package that
   genuinely generated the payment notification.
3. Press:
   `Save package`

Examples may be an SMS app package or a bKash-related app package; do not
guess this in advance. Use the package actually observed on the receiving
phone.

---

## M. Enable automatic approval only after verification

Once:
- source package is correct,
- amount parsing is correct,
- TrxID parsing is correct,

turn on:

`Auto-approve only when package + amount + TrxID match`

Automatic approval now requires all of these:

1. a vending payment is currently pending,
2. exact configured notification package,
3. notification contains a parseable amount,
4. amount equals the current vending price,
5. notification contains a parseable TrxID,
6. that TrxID was not already accepted.

Only then does the app send:

`PAYMENT_OK:<amount>:<trxid>`

to the ESP32.

---

## N. Build an APK instead of running through USB

In Android Studio:

Build -> Build Bundle(s) / APK(s) -> Build APK(s)

After the build completes, Android Studio gives a link to the generated
debug APK, normally under:

`app/build/outputs/apk/debug/app-debug.apk`

Copy that APK to the Android phone and open it to install.

Android may require you to allow installation from the file-manager/browser
used to open the APK.

For project testing, Android Studio's direct Run button is usually simpler.

---

## Important current limitation

This notification-listener approach is appropriate for the academic/demo
prototype.

The app deliberately refuses to auto-approve a notification that lacks a
transaction ID or comes from an unconfigured package.

For a production payment machine, server-side merchant payment verification
is preferable to trusting phone notification text.
