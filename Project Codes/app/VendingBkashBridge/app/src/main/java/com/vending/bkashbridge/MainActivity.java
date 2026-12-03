package com.vending.bkashbridge;

import android.Manifest;
import android.app.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.graphics.Typeface;
import android.os.*;
import android.provider.Settings;
import android.view.*;
import android.widget.*;
import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

public class MainActivity extends Activity {

    private static final int REQ_PERMS = 500;

    private TextView btStatus;
    private TextView pendingStatus;
    private TextView lastNotification;
    private TextView rawNotification;
    private TextView logText;

    private EditText sourcePackage;
    private EditText rawCommand;
    private Switch autoApprove;

    private BroadcastReceiver stateReceiver;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        setContentView(buildUi());

        stateReceiver = new BroadcastReceiver() {
            @Override
            public void onReceive(Context context, Intent intent) {
                refreshUi();

                String s = intent.getStringExtra("status");

                if (s != null && !s.isEmpty()) {
                    appendLog(s);
                }
            }
        };

        requestNeededPermissions();
        refreshUi();
    }

    private View buildUi() {
        ScrollView scroll = new ScrollView(this);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dp(18), dp(18), dp(18), dp(28));

        scroll.addView(root);

        TextView title = label(
                "Vending bKash Bridge",
                24,
                true
        );
        root.addView(title);

        root.addView(label(
                "Phone ↔ ESP32 ↔ ATmega32",
                14,
                false
        ));

        addGap(root, 16);

        btStatus = label("Bluetooth: —", 16, true);
        pendingStatus = label("Payment: —", 16, false);

        root.addView(btStatus);
        root.addView(pendingStatus);

        addGap(root, 12);

        LinearLayout row1 = horizontal();

        Button btSettings = button("Bluetooth settings");
        btSettings.setOnClickListener(v ->
                startActivity(new Intent(Settings.ACTION_BLUETOOTH_SETTINGS))
        );

        Button connect = button("Connect ESP32");
        connect.setOnClickListener(v -> {
            if (ensureBluetoothPermission()) {
                serviceAction(BluetoothBridgeService.ACTION_CONNECT);
            }
        });

        row1.addView(btSettings, weight());
        row1.addView(connect, weight());

        root.addView(row1);

        Button disconnect = button("Disconnect bridge");
        disconnect.setOnClickListener(v ->
                serviceAction(BluetoothBridgeService.ACTION_DISCONNECT)
        );
        root.addView(disconnect, match());

        addGap(root, 18);

        root.addView(section("1. Notification access"));

        Button notifAccess = button("Open notification-access settings");
        notifAccess.setOnClickListener(v -> {
            Intent i = new Intent("android.settings.ACTION_NOTIFICATION_LISTENER_SETTINGS");
            try {
                startActivity(i);
            } catch (Exception e) {
                startActivity(new Intent(Settings.ACTION_SETTINGS));
            }
        });
        root.addView(notifAccess, match());

        root.addView(label(
                "Enable “Vending bKash notification listener”. " +
                "This permission is required before the app can inspect " +
                "incoming payment notifications.",
                13,
                false
        ));

        addGap(root, 18);

        root.addView(section("2. bKash payment notification"));

        sourcePackage = new EditText(this);
        sourcePackage.setHint("Allowed source package, e.g. com.example.app");
        sourcePackage.setSingleLine(true);
        root.addView(sourcePackage, match());

        LinearLayout sourceButtons = horizontal();

        Button useLast = button("Use last package");
        useLast.setOnClickListener(v -> {
            String pkg = AppPrefs.get(this)
                    .getString(AppPrefs.KEY_LAST_PACKAGE, "");

            sourcePackage.setText(pkg);
        });

        Button saveSource = button("Save package");
        saveSource.setOnClickListener(v -> {
            String pkg = sourcePackage.getText().toString().trim();

            AppPrefs.get(this).edit()
                    .putString(AppPrefs.KEY_SOURCE_PACKAGE, pkg)
                    .apply();

            appendLog("Saved allowed notification package: " + pkg);
        });

        sourceButtons.addView(useLast, weight());
        sourceButtons.addView(saveSource, weight());
        root.addView(sourceButtons);

        autoApprove = new Switch(this);
        autoApprove.setText(
                "Auto-approve verified bKash SMS payments"
        );
        autoApprove.setOnCheckedChangeListener((buttonView, isChecked) -> {
            AppPrefs.get(this).edit()
                    .putBoolean(AppPrefs.KEY_AUTO_APPROVE, isChecked)
                    .apply();
        });
        root.addView(autoApprove);

        lastNotification = label(
                "No notification captured yet.",
                13,
                false
        );
        lastNotification.setTextIsSelectable(true);
        root.addView(lastNotification);

        addGap(root, 12);

        root.addView(section("Raw notification diagnostic"));

        root.addView(label(
                "After a real payment, copy or screenshot this section. " +
                "It shows every notification field Android exposes.",
                13,
                false
        ));

        rawNotification = label(
                "No raw notification captured yet.",
                12,
                false
        );
        rawNotification.setTypeface(Typeface.MONOSPACE);
        rawNotification.setTextIsSelectable(true);
        root.addView(rawNotification);

        addGap(root, 18);

        root.addView(section("3. Manual end-to-end tests"));

        root.addView(label(
                "First select bKash on the vending machine so an amount is " +
                "pending. These buttons imitate a verified phone payment.",
                13,
                false
        ));

        LinearLayout manual = horizontal();

        Button send50 = button("Approve 50 Tk");
        send50.setOnClickListener(v ->
                sendRaw("PAYMENT_OK:50:APPTEST50")
        );

        Button send25 = button("Approve 25 Tk");
        send25.setOnClickListener(v ->
                sendRaw("PAYMENT_OK:25:APPTEST25")
        );

        manual.addView(send50, weight());
        manual.addView(send25, weight());
        root.addView(manual);

        Button ping = button("Send PING");
        ping.setOnClickListener(v -> sendRaw("PING"));
        root.addView(ping, match());

        rawCommand = new EditText(this);
        rawCommand.setHint("Raw command, e.g. STATUS");
        rawCommand.setSingleLine(true);
        root.addView(rawCommand, match());

        Button sendRaw = button("Send raw command");
        sendRaw.setOnClickListener(v ->
                sendRaw(rawCommand.getText().toString().trim())
        );
        root.addView(sendRaw, match());

        addGap(root, 18);

        root.addView(section("Live log"));

        logText = label("", 12, false);
        logText.setTypeface(Typeface.MONOSPACE);
        logText.setTextIsSelectable(true);
        root.addView(logText);

        return scroll;
    }

    private void refreshUi() {
        boolean connected = AppPrefs.get(this)
                .getBoolean(AppPrefs.KEY_BT_CONNECTED, false);

        boolean pending = AppPrefs.get(this)
                .getBoolean(AppPrefs.KEY_PENDING, false);

        int amount = AppPrefs.get(this)
                .getInt(AppPrefs.KEY_PENDING_AMOUNT, 0);

        String status = AppPrefs.get(this)
                .getString(AppPrefs.KEY_STATUS, "Idle");

        btStatus.setText(
                connected
                        ? "Bluetooth: connected to Vending-bKash"
                        : "Bluetooth: not connected"
        );

        pendingStatus.setText(
                pending
                        ? "Payment pending: " + amount + " Tk"
                        : "Payment pending: none"
        );

        String configuredPkg = AppPrefs.get(this)
                .getString(AppPrefs.KEY_SOURCE_PACKAGE, "");

        if (!sourcePackage.hasFocus()) {
            sourcePackage.setText(configuredPkg);
        }

        autoApprove.setChecked(
                AppPrefs.get(this)
                        .getBoolean(AppPrefs.KEY_AUTO_APPROVE, false)
        );

        String pkg = AppPrefs.get(this)
                .getString(AppPrefs.KEY_LAST_PACKAGE, "");

        String title = AppPrefs.get(this)
                .getString(AppPrefs.KEY_LAST_TITLE, "");

        String body = AppPrefs.get(this)
                .getString(AppPrefs.KEY_LAST_BODY, "");

        if (pkg.isEmpty()) {
            lastNotification.setText("No notification captured yet.");
        } else {
            NotificationParser.Result p =
                    NotificationParser.parse(body);

            String parsedAmount =
                    p.amount == null ? "not found" : p.amount + " Tk";

            String parsedTrx =
                    p.trxId == null ? "not found" : p.trxId;

            lastNotification.setText(
                    "Last package:\n" + pkg +
                    "\n\nTitle:\n" + title +
                    "\n\nCaptured text:\n" + body +
                    "\n\nParser result:" +
                    "\nAmount: " + parsedAmount +
                    "\nTrxID: " + parsedTrx
            );
        }

        String raw = AppPrefs.get(this)
                .getString(AppPrefs.KEY_LAST_RAW, "");

        if (raw == null || raw.isEmpty()) {
            rawNotification.setText(
                    "No raw notification captured yet."
            );
        } else {
            rawNotification.setText(raw);
        }

        if (status != null && !status.isEmpty()) {
            // Don't constantly append on every resume; status is visible above.
        }
    }

    private void sendRaw(String text) {
        if (text == null || text.trim().isEmpty()) return;

        Intent i = new Intent(this, BluetoothBridgeService.class);
        i.setAction(BluetoothBridgeService.ACTION_SEND_RAW);
        i.putExtra(BluetoothBridgeService.EXTRA_TEXT, text.trim());

        startService(i);
    }

    private void serviceAction(String action) {
        Intent i = new Intent(this, BluetoothBridgeService.class);
        i.setAction(action);

        if (Build.VERSION.SDK_INT >= 26 &&
                BluetoothBridgeService.ACTION_CONNECT.equals(action)) {
            startForegroundService(i);
        } else {
            startService(i);
        }
    }

    private void requestNeededPermissions() {
        if (Build.VERSION.SDK_INT >= 33) {
            requestPermissions(
                    new String[] {
                            Manifest.permission.BLUETOOTH_CONNECT,
                            Manifest.permission.POST_NOTIFICATIONS
                    },
                    REQ_PERMS
            );
        } else if (Build.VERSION.SDK_INT >= 31) {
            requestPermissions(
                    new String[] {
                            Manifest.permission.BLUETOOTH_CONNECT
                    },
                    REQ_PERMS
            );
        }
    }

    private boolean ensureBluetoothPermission() {
        if (Build.VERSION.SDK_INT < 31) return true;

        if (checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT)
                == PackageManager.PERMISSION_GRANTED) {
            return true;
        }

        requestPermissions(
                new String[] { Manifest.permission.BLUETOOTH_CONNECT },
                REQ_PERMS
        );

        return false;
    }

    @Override
    protected void onResume() {
        super.onResume();

        IntentFilter f = new IntentFilter(
                BluetoothBridgeService.ACTION_STATE
        );

        if (Build.VERSION.SDK_INT >= 33) {
            registerReceiver(
                    stateReceiver,
                    f,
                    Context.RECEIVER_NOT_EXPORTED
            );
        } else {
            registerReceiver(stateReceiver, f);
        }

        refreshUi();
    }

    @Override
    protected void onPause() {
        try {
            unregisterReceiver(stateReceiver);
        } catch (Exception ignored) {}

        super.onPause();
    }

    private void appendLog(String msg) {
        if (logText == null) return;

        String stamp = new SimpleDateFormat(
                "HH:mm:ss",
                Locale.US
        ).format(new Date());

        String old = logText.getText().toString();

        String next =
                "[" + stamp + "] " + msg +
                (old.isEmpty() ? "" : "\n" + old);

        if (next.length() > 7000) {
            next = next.substring(0, 7000);
        }

        logText.setText(next);
    }

    private TextView section(String text) {
        TextView v = label(text, 18, true);
        v.setPadding(0, dp(4), 0, dp(8));
        return v;
    }

    private TextView label(String text, int sp, boolean bold) {
        TextView v = new TextView(this);
        v.setText(text);
        v.setTextSize(sp);

        if (bold) {
            v.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        }

        v.setPadding(0, dp(3), 0, dp(3));
        return v;
    }

    private Button button(String text) {
        Button b = new Button(this);
        b.setText(text);
        b.setAllCaps(false);
        return b;
    }

    private LinearLayout horizontal() {
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.HORIZONTAL);
        return l;
    }

    private LinearLayout.LayoutParams weight() {
        return new LinearLayout.LayoutParams(
                0,
                LinearLayout.LayoutParams.WRAP_CONTENT,
                1f
        );
    }

    private LinearLayout.LayoutParams match() {
        return new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT
        );
    }

    private void addGap(LinearLayout root, int dp) {
        Space s = new Space(this);
        s.setLayoutParams(
                new LinearLayout.LayoutParams(1, dp(dp))
        );
        root.addView(s);
    }

    private int dp(int value) {
        return (int) (
                value *
                getResources().getDisplayMetrics().density
        );
    }
}
