package com.vending.bkashbridge;

import android.Manifest;
import android.app.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.*;
import android.provider.Settings;
import android.view.*;
import android.widget.*;

import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

public class MainActivity extends Activity {

    private static final int REQ_PERMS = 500;

    private static final int C_BG       = Color.rgb(36, 22, 34);
    private static final int C_CARD     = Color.rgb(55, 29, 47);
    private static final int C_ORANGE   = Color.rgb(255, 122, 61);
    private static final int C_MAGENTA  = Color.rgb(233, 75, 135);
    private static final int C_PEACH    = Color.rgb(255, 179, 107);
    private static final int C_CREAM    = Color.rgb(255, 241, 214);
    private static final int C_MUTED    = Color.rgb(201, 135, 157);
    private static final int C_DARKTEXT = Color.rgb(47, 24, 38);

    private TextView btStatus;
    private TextView pendingStatus;
    private TextView lastNotification;
    private TextView rawNotification;
    private TextView logText;

    private EditText sourcePackage;
    private EditText rawCommand;
    private Switch autoApprove;

    private LinearLayout diagnosticsPanel;
    private boolean diagnosticsVisible = false;

    private BroadcastReceiver stateReceiver;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        getWindow().setStatusBarColor(C_BG);
        getWindow().setNavigationBarColor(C_BG);

        setContentView(buildUi());

        stateReceiver = new BroadcastReceiver() {
            @Override
            public void onReceive(Context context, Intent intent) {
                refreshUi();
                String s = intent.getStringExtra("status");
                if (s != null && !s.isEmpty()) appendLog(s);
            }
        };

        requestNeededPermissions();
        refreshUi();
    }

    private View buildUi() {
        ScrollView scroll = new ScrollView(this);
        scroll.setBackgroundColor(C_BG);
        scroll.setFillViewport(true);

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dp(16), dp(18), dp(16), dp(30));
        scroll.addView(root);

        LinearLayout header = card(C_CARD, C_ORANGE);
        TextView art = label(
                "╭─ VENDING PAYMENT ─╮\n" +
                "     ▣  ◇  ▣  ◇\n" +
                "╰───────────────────╯",
                17, true, C_PEACH);
        art.setGravity(Gravity.CENTER);
        art.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        header.addView(art, match());

        TextView sub = label(
                "ATmega32 central controller  •  Bluetooth payment link",
                12, false, C_MUTED);
        sub.setGravity(Gravity.CENTER);
        header.addView(sub, match());
        root.addView(header, matchWithBottom(14));

        LinearLayout linkCard = card(C_CARD, C_MAGENTA);
        linkCard.addView(section("◇  BLUETOOTH MODULE  ◇"));

        btStatus = label("Bluetooth Module: —", 16, true, C_CREAM);
        pendingStatus = label("Payment: —", 16, false, C_PEACH);
        linkCard.addView(btStatus);
        linkCard.addView(pendingStatus);
        addGap(linkCard, 10);

        LinearLayout row1 = horizontal();
        Button btSettings = button("Bluetooth settings", false);
        btSettings.setOnClickListener(v ->
                startActivity(new Intent(Settings.ACTION_BLUETOOTH_SETTINGS)));

        Button connect = button("Connect Bluetooth Module", true);
        connect.setOnClickListener(v -> {
            if (ensureBluetoothPermission()) {
                serviceAction(BluetoothBridgeService.ACTION_CONNECT);
            }
        });

        row1.addView(btSettings, weightWithMargin(0, 4));
        row1.addView(connect, weightWithMargin(4, 0));
        linkCard.addView(row1);

        Button disconnect = button("Disconnect", false);
        disconnect.setOnClickListener(v ->
                serviceAction(BluetoothBridgeService.ACTION_DISCONNECT));
        linkCard.addView(disconnect, matchWithTop(8));
        root.addView(linkCard, matchWithBottom(14));

        LinearLayout verifyCard = card(C_CARD, C_ORANGE);
        verifyCard.addView(section("◆  bKash VERIFICATION  ◆"));
        verifyCard.addView(label(
                "Verified source: Google Messages  •  sender: bKash",
                12, false, C_MUTED));

        autoApprove = new Switch(this);
        autoApprove.setText("Automatic verified-payment forwarding");
        autoApprove.setTextColor(C_CREAM);
        autoApprove.setTextSize(14);
        autoApprove.setPadding(0, dp(7), 0, dp(7));
        autoApprove.setOnCheckedChangeListener((buttonView, isChecked) ->
                AppPrefs.get(this).edit()
                        .putBoolean(AppPrefs.KEY_AUTO_APPROVE, isChecked)
                        .apply());
        verifyCard.addView(autoApprove);

        Button notifAccess = button("Notification access", false);
        notifAccess.setOnClickListener(v -> {
            Intent i = new Intent(
                    "android.settings.ACTION_NOTIFICATION_LISTENER_SETTINGS");
            try { startActivity(i); }
            catch (Exception e) { startActivity(new Intent(Settings.ACTION_SETTINGS)); }
        });
        verifyCard.addView(notifAccess, match());

        TextView miniArt = label(
                "─── ◇ ◆ ◇ ───\n  [ PAY ]  →  [ VEND ]",
                12, false, C_PEACH);
        miniArt.setTypeface(Typeface.MONOSPACE);
        miniArt.setGravity(Gravity.CENTER);
        verifyCard.addView(miniArt, matchWithTop(10));

        lastNotification = label(
                "No payment notification captured yet.",
                13, false, C_CREAM);
        lastNotification.setTextIsSelectable(true);
        lastNotification.setTypeface(Typeface.MONOSPACE);
        verifyCard.addView(lastNotification, matchWithTop(8));
        root.addView(verifyCard, matchWithBottom(14));

        Button diagnosticsToggle = button("▦  Show / hide diagnostics", false);
        diagnosticsToggle.setOnClickListener(v -> {
            diagnosticsVisible = !diagnosticsVisible;
            diagnosticsPanel.setVisibility(
                    diagnosticsVisible ? View.VISIBLE : View.GONE);
        });
        root.addView(diagnosticsToggle, matchWithBottom(10));

        diagnosticsPanel = new LinearLayout(this);
        diagnosticsPanel.setOrientation(LinearLayout.VERTICAL);
        diagnosticsPanel.setVisibility(View.GONE);

        LinearLayout sourceCard = card(C_CARD, C_MAGENTA);
        sourceCard.addView(section("▦  NOTIFICATION DIAGNOSTICS"));

        sourcePackage = editText("Observed source package", true);
        sourceCard.addView(sourcePackage, match());

        LinearLayout sourceButtons = horizontal();
        Button useLast = button("Use last package", false);
        useLast.setOnClickListener(v -> {
            String pkg = AppPrefs.get(this)
                    .getString(AppPrefs.KEY_LAST_PACKAGE, "");
            sourcePackage.setText(pkg);
        });

        Button saveSource = button("Save package", false);
        saveSource.setOnClickListener(v -> {
            String pkg = sourcePackage.getText().toString().trim();
            AppPrefs.get(this).edit()
                    .putString(AppPrefs.KEY_SOURCE_PACKAGE, pkg)
                    .apply();
            appendLog("Saved diagnostic package: " + pkg);
        });

        sourceButtons.addView(useLast, weightWithMargin(0, 4));
        sourceButtons.addView(saveSource, weightWithMargin(4, 0));
        sourceCard.addView(sourceButtons, matchWithTop(7));

        rawNotification = label(
                "No raw notification captured yet.",
                11, false, C_MUTED);
        rawNotification.setTypeface(Typeface.MONOSPACE);
        rawNotification.setTextIsSelectable(true);
        sourceCard.addView(rawNotification, matchWithTop(10));
        diagnosticsPanel.addView(sourceCard, matchWithBottom(12));

        LinearLayout testCard = card(C_CARD, C_ORANGE);
        testCard.addView(section("◇  MANUAL LINK TESTS"));
        testCard.addView(label(
                "These imitate a verified payment notification while a " +
                "vending request is pending.",
                12, false, C_MUTED));

        LinearLayout manual = horizontal();
        Button send50 = button("Paid 50 Tk", true);
        send50.setOnClickListener(v ->
                sendRaw("PAYMENT_RECEIVED:50:APPTEST50"));
        Button send25 = button("Paid 25 Tk", true);
        send25.setOnClickListener(v ->
                sendRaw("PAYMENT_RECEIVED:25:APPTEST25"));
        manual.addView(send50, weightWithMargin(0, 4));
        manual.addView(send25, weightWithMargin(4, 0));
        testCard.addView(manual, matchWithTop(7));

        Button ping = button("Send PING", false);
        ping.setOnClickListener(v -> sendRaw("PING"));
        testCard.addView(ping, matchWithTop(7));

        rawCommand = editText("Raw command, e.g. STATUS", true);
        testCard.addView(rawCommand, matchWithTop(7));

        Button sendRaw = button("Send raw command", false);
        sendRaw.setOnClickListener(v ->
                sendRaw(rawCommand.getText().toString().trim()));
        testCard.addView(sendRaw, matchWithTop(7));
        diagnosticsPanel.addView(testCard, matchWithBottom(12));

        LinearLayout logCard = card(C_CARD, C_MAGENTA);
        logCard.addView(section("▪  LIVE LOG"));
        logText = label("", 11, false, C_MUTED);
        logText.setTypeface(Typeface.MONOSPACE);
        logText.setTextIsSelectable(true);
        logCard.addView(logText);
        diagnosticsPanel.addView(logCard, matchWithBottom(14));
        root.addView(diagnosticsPanel);

        TextView footer = label(
                "─── ▣ ◇ ▣ ───\n" +
                "Bluetooth Module = wireless bridge\n" +
                "ATmega32 = central controller",
                11, false, C_MUTED);
        footer.setGravity(Gravity.CENTER);
        footer.setTypeface(Typeface.MONOSPACE);
        root.addView(footer, matchWithTop(8));

        return scroll;
    }

    private void refreshUi() {
        boolean connected = AppPrefs.get(this)
                .getBoolean(AppPrefs.KEY_BT_CONNECTED, false);
        boolean pending = AppPrefs.get(this)
                .getBoolean(AppPrefs.KEY_PENDING, false);
        int amount = AppPrefs.get(this)
                .getInt(AppPrefs.KEY_PENDING_AMOUNT, 0);

        btStatus.setText(connected
                ? "● Bluetooth Module connected"
                : "○ Bluetooth Module not connected");
        pendingStatus.setText(pending
                ? "◆ Payment window: " + amount + " Tk requested"
                : "◇ Payment window: idle");

        if (sourcePackage != null) {
            String configuredPkg = AppPrefs.get(this)
                    .getString(AppPrefs.KEY_SOURCE_PACKAGE, "");
            if (!sourcePackage.hasFocus()) sourcePackage.setText(configuredPkg);
        }

        autoApprove.setChecked(AppPrefs.get(this)
                .getBoolean(AppPrefs.KEY_AUTO_APPROVE, false));

        String pkg = AppPrefs.get(this)
                .getString(AppPrefs.KEY_LAST_PACKAGE, "");
        String title = AppPrefs.get(this)
                .getString(AppPrefs.KEY_LAST_TITLE, "");
        String body = AppPrefs.get(this)
                .getString(AppPrefs.KEY_LAST_BODY, "");

        if (pkg.isEmpty()) {
            lastNotification.setText("No payment notification captured yet.");
        } else {
            NotificationParser.Result p = NotificationParser.parse(body);
            String parsedAmount = p.amount == null ? "not found" : p.amount + " Tk";
            String parsedTrx = p.trxId == null ? "not found" : p.trxId;

            lastNotification.setText(
                    "┌─ LAST PAYMENT SIGNAL ─┐" +
                    "\nSource: " + pkg +
                    "\nSender: " + title +
                    "\nAmount: " + parsedAmount +
                    "\nTrxID: " + parsedTrx +
                    "\n└───────────────────────┘");
        }

        if (rawNotification != null) {
            String raw = AppPrefs.get(this)
                    .getString(AppPrefs.KEY_LAST_RAW, "");
            rawNotification.setText(
                    raw == null || raw.isEmpty()
                            ? "No raw notification captured yet."
                            : raw);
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
            requestPermissions(new String[] {
                    Manifest.permission.BLUETOOTH_CONNECT,
                    Manifest.permission.POST_NOTIFICATIONS
            }, REQ_PERMS);
        } else if (Build.VERSION.SDK_INT >= 31) {
            requestPermissions(new String[] {
                    Manifest.permission.BLUETOOTH_CONNECT
            }, REQ_PERMS);
        }
    }

    private boolean ensureBluetoothPermission() {
        if (Build.VERSION.SDK_INT < 31) return true;
        if (checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT)
                == PackageManager.PERMISSION_GRANTED) return true;
        requestPermissions(new String[] {
                Manifest.permission.BLUETOOTH_CONNECT
        }, REQ_PERMS);
        return false;
    }

    @Override
    protected void onResume() {
        super.onResume();
        IntentFilter f = new IntentFilter(BluetoothBridgeService.ACTION_STATE);
        if (Build.VERSION.SDK_INT >= 33) {
            registerReceiver(stateReceiver, f, Context.RECEIVER_NOT_EXPORTED);
        } else {
            registerReceiver(stateReceiver, f);
        }
        refreshUi();
    }

    @Override
    protected void onPause() {
        try { unregisterReceiver(stateReceiver); }
        catch (Exception ignored) {}
        super.onPause();
    }

    private void appendLog(String msg) {
        if (logText == null) return;
        String stamp = new SimpleDateFormat("HH:mm:ss", Locale.US)
                .format(new Date());
        String old = logText.getText().toString();
        String next = "[" + stamp + "] " + msg +
                (old.isEmpty() ? "" : "\n" + old);
        if (next.length() > 7000) next = next.substring(0, 7000);
        logText.setText(next);
    }

    private LinearLayout card(int fill, int stroke) {
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        l.setPadding(dp(14), dp(13), dp(14), dp(13));
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(fill);
        bg.setCornerRadius(dp(16));
        bg.setStroke(dp(1), stroke);
        l.setBackground(bg);
        return l;
    }

    private TextView section(String text) {
        TextView v = label(text, 16, true, C_PEACH);
        v.setPadding(0, 0, 0, dp(8));
        v.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        return v;
    }

    private TextView label(String text, int sp, boolean bold, int color) {
        TextView v = new TextView(this);
        v.setText(text);
        v.setTextSize(sp);
        v.setTextColor(color);
        if (bold) v.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        v.setPadding(0, dp(3), 0, dp(3));
        return v;
    }

    private Button button(String text, boolean primary) {
        Button b = new Button(this);
        b.setText(text);
        b.setAllCaps(false);
        b.setTextSize(13);
        b.setTextColor(primary ? C_DARKTEXT : C_CREAM);
        b.setPadding(dp(8), dp(5), dp(8), dp(5));
        GradientDrawable bg = new GradientDrawable();
        bg.setCornerRadius(dp(12));
        if (primary) {
            bg.setColor(C_ORANGE);
            bg.setStroke(dp(1), C_PEACH);
        } else {
            bg.setColor(Color.rgb(77, 39, 62));
            bg.setStroke(dp(1), C_MAGENTA);
        }
        b.setBackground(bg);
        return b;
    }

    private EditText editText(String hint, boolean singleLine) {
        EditText e = new EditText(this);
        e.setHint(hint);
        e.setHintTextColor(C_MUTED);
        e.setTextColor(C_CREAM);
        e.setTextSize(13);
        e.setSingleLine(singleLine);
        e.setPadding(dp(10), dp(8), dp(10), dp(8));
        GradientDrawable bg = new GradientDrawable();
        bg.setColor(Color.rgb(43, 25, 39));
        bg.setCornerRadius(dp(10));
        bg.setStroke(dp(1), C_MUTED);
        e.setBackground(bg);
        return e;
    }

    private LinearLayout horizontal() {
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.HORIZONTAL);
        return l;
    }

    private LinearLayout.LayoutParams weightWithMargin(int leftDp, int rightDp) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(
                0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        p.setMargins(dp(leftDp), 0, dp(rightDp), 0);
        return p;
    }

    private LinearLayout.LayoutParams match() {
        return new LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.MATCH_PARENT,
                LinearLayout.LayoutParams.WRAP_CONTENT);
    }

    private LinearLayout.LayoutParams matchWithTop(int topDp) {
        LinearLayout.LayoutParams p = match();
        p.topMargin = dp(topDp);
        return p;
    }

    private LinearLayout.LayoutParams matchWithBottom(int bottomDp) {
        LinearLayout.LayoutParams p = match();
        p.bottomMargin = dp(bottomDp);
        return p;
    }

    private void addGap(LinearLayout root, int amountDp) {
        Space s = new Space(this);
        s.setLayoutParams(new LinearLayout.LayoutParams(1, dp(amountDp)));
        root.addView(s);
    }

    private int dp(int value) {
        return (int)(value * getResources().getDisplayMetrics().density);
    }
}
