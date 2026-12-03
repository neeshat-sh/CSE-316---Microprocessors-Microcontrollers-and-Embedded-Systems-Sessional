# V3 child-notification fix

The V2 diagnostic captured this bKash notification:

- tag/group contained `g:Aggregate_AlertingSection`
- flags included Android `FLAG_GROUP_SUMMARY`
- title/body were blank

That means V2 was storing Android's group-summary notification instead of
the actual bKash payment child notification.

V3 ignores all `FLAG_GROUP_SUMMARY` notifications.

## Install

1. Open this V3 project in Android Studio.
2. Connect the same Android phone.
3. Press Run.
4. Android Studio should update the existing app.

## Test

1. Open Vending bKash Bridge.
2. Confirm notification access is still enabled.
3. Connect ESP32.
4. TURN AUTO-APPROVE OFF for this test.
5. Select a bKash transaction on the vending machine.
6. Make one real bKash payment.
7. Open the app.
8. Look at:
   - Last package
   - Title
   - Captured text
   - Parser result
   - Raw notification diagnostic

The live log may show:
`Ignored group-summary notification from com.bKash.customerapp`

That is expected.

The stored notification should now be the real child notification rather
than the blank aggregate summary.

Send a screenshot of the updated Captured text / Parser result / Raw
notification diagnostic.
