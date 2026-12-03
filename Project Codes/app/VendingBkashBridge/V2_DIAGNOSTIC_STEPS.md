# V2 diagnostic build

This build is for the situation where Android reports:

- package: `com.bKash.customerapp`
- blank standard title/text
- amount not found
- TrxID not found

## Install/update

1. Open this V2 project in Android Studio.
2. Connect the same Android phone.
3. Press Run.

It uses the same application ID, so Android Studio should update the existing
app.

## Test

1. Open the updated app.
2. Confirm Notification Access is still enabled.
3. Connect to `Vending-bKash`.
4. Keep auto-approve OFF for this diagnostic test.
5. Select bKash on the vending machine.
6. Make one real bKash payment.
7. Open the app.
8. Scroll to **Raw notification diagnostic**.
9. Copy/screenshot the whole dump.

The new build inspects:
- standard notification fields
- ticker text
- MessagingStyle messages
- all keys inside `Notification.extras`
- channel/category/group/sort-key
- notification action titles

Redact private names/numbers if they appear, but leave field names, amount
format, Reference/TrxID format visible.
