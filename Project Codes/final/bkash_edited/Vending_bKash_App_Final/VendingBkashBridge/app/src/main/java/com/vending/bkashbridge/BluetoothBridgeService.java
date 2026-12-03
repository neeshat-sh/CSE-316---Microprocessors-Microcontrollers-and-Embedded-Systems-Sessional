package com.vending.bkashbridge;

import android.Manifest;
import android.app.*;
import android.bluetooth.*;
import android.content.*;
import android.content.pm.PackageManager;
import android.os.*;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.util.Set;
import java.util.UUID;

public class BluetoothBridgeService extends Service {

    public static final String ACTION_CONNECT =
            "com.vending.bkashbridge.CONNECT";
    public static final String ACTION_DISCONNECT =
            "com.vending.bkashbridge.DISCONNECT";
    public static final String ACTION_SEND_RAW =
            "com.vending.bkashbridge.SEND_RAW";
    public static final String ACTION_NOTIFICATION_PAYMENT =
            "com.vending.bkashbridge.NOTIFICATION_PAYMENT";

    public static final String ACTION_STATE =
            "com.vending.bkashbridge.STATE";

    public static final String EXTRA_TEXT = "text";
    public static final String EXTRA_AMOUNT = "amount";
    public static final String EXTRA_TRX = "trx";

    private static final String TARGET_NAME = "Vending-bKash";
    private static final String CHANNEL_ID = "bridge_service";
    private static final int NOTIFICATION_ID = 1001;

    private static final UUID SPP_UUID =
            UUID.fromString("00001101-0000-1000-8000-00805F9B34FB");

    private BluetoothSocket socket;
    private InputStream input;
    private OutputStream output;
    private Thread readerThread;
    private volatile boolean running;

    private int pendingAmount = 0;

    @Override
    public void onCreate() {
        super.onCreate();
        createChannel();
        startForeground(NOTIFICATION_ID, buildNotification("Bridge idle"));

        pendingAmount = AppPrefs.get(this)
                .getInt(AppPrefs.KEY_PENDING_AMOUNT, 0);
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        if (intent == null || intent.getAction() == null) {
            return START_STICKY;
        }

        String action = intent.getAction();

        if (ACTION_CONNECT.equals(action)) {
            connectAsync();
        } else if (ACTION_DISCONNECT.equals(action)) {
            disconnect();
        } else if (ACTION_SEND_RAW.equals(action)) {
            String text = intent.getStringExtra(EXTRA_TEXT);
            if (text != null) sendLine(text);
        } else if (ACTION_NOTIFICATION_PAYMENT.equals(action)) {
            int amount = intent.getIntExtra(EXTRA_AMOUNT, -1);
            String trx = intent.getStringExtra(EXTRA_TRX);
            handleNotificationPayment(amount, trx);
        }

        return START_STICKY;
    }

    private void connectAsync() {
        new Thread(() -> {
            setStatus("Connecting to " + TARGET_NAME + "...", false);

            if (Build.VERSION.SDK_INT >= 31 &&
                    checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT)
                            != PackageManager.PERMISSION_GRANTED) {
                setStatus("Nearby devices permission is missing.", false);
                return;
            }

            BluetoothAdapter adapter = BluetoothAdapter.getDefaultAdapter();
            if (adapter == null) {
                setStatus("This phone has no Bluetooth adapter.", false);
                return;
            }

            if (!adapter.isEnabled()) {
                setStatus("Turn Bluetooth on first.", false);
                return;
            }

            BluetoothDevice target = null;

            try {
                Set<BluetoothDevice> bonded = adapter.getBondedDevices();

                for (BluetoothDevice d : bonded) {
                    if (TARGET_NAME.equals(d.getName())) {
                        target = d;
                        break;
                    }
                }

                if (target == null) {
                    setStatus(
                            "Pair with '" + TARGET_NAME +
                            "' in Android Bluetooth settings first.",
                            false
                    );
                    return;
                }

                disconnectInternal(false);

                socket = target.createRfcommSocketToServiceRecord(SPP_UUID);
                socket.connect();

                input = socket.getInputStream();
                output = socket.getOutputStream();

                running = true;

                setStatus("Connected to " + TARGET_NAME, true);
                updateForeground("Connected to " + TARGET_NAME);

                startReader();

                // Simple link check.
                sendLine("STATUS");

            } catch (Exception e) {
                disconnectInternal(false);
                setStatus("Bluetooth connect failed: " + e.getMessage(), false);
            }
        }).start();
    }

    private void startReader() {
        readerThread = new Thread(() -> {
            StringBuilder line = new StringBuilder();

            try {
                while (running && input != null) {
                    int b = input.read();

                    if (b < 0) break;

                    char c = (char) b;

                    if (c == '\n') {
                        String msg = line.toString().trim();
                        line.setLength(0);

                        if (!msg.isEmpty()) {
                            handleModuleMessage(msg);
                        }
                    } else if (c != '\r') {
                        if (line.length() < 256) {
                            line.append(c);
                        }
                    }
                }
            } catch (Exception e) {
                if (running) {
                    setStatus("Bluetooth link lost: " + e.getMessage(), false);
                }
            } finally {
                disconnectInternal(false);
            }
        }, "BluetoothModuleReader");

        readerThread.start();
    }

    private synchronized boolean sendLine(String text) {
        if (output == null || socket == null || !socket.isConnected()) {
            setStatus("Not connected to Bluetooth Module.", false);
            return false;
        }

        try {
            output.write((text + "\n").getBytes(StandardCharsets.UTF_8));
            output.flush();

            broadcastLog("PHONE -> MODULE: " + text);
            return true;

        } catch (Exception e) {
            setStatus("Send failed: " + e.getMessage(), false);
            return false;
        }
    }

    private void handleModuleMessage(String msg) {
        broadcastLog("MODULE -> PHONE: " + msg);

        if (msg.startsWith("PAYMENT_REQUEST:")) {
            try {
                int amount = Integer.parseInt(
                        msg.substring("PAYMENT_REQUEST:".length()).trim()
                );

                pendingAmount = amount;

                AppPrefs.get(this).edit()
                        .putBoolean(AppPrefs.KEY_PENDING, true)
                        .putInt(AppPrefs.KEY_PENDING_AMOUNT, amount)
                        .apply();

                setStatus("Payment pending: " + amount + " Tk", true);
                updateForeground("Payment pending: " + amount + " Tk");

            } catch (Exception e) {
                broadcastLog("Bad PAYMENT_REQUEST received.");
            }

            return;
        }

        if ("PAYMENT_CANCELLED".equals(msg)) {
            clearPending();
            setStatus("Payment request cancelled.", true);
            updateForeground("Connected");
            return;
        }

        if (msg.startsWith("PAYMENT_ACCEPTED:")) {
            clearPending();
            setStatus("Payment forwarded by Bluetooth Module.", true);
            updateForeground("Connected");
            return;
        }

        if (msg.startsWith("PAYMENT_REJECTED:")) {
            setStatus(msg, true);
        }
    }

    private void handleNotificationPayment(int amount, String trx) {
        if (trx == null) trx = "";
        trx = trx.trim();

        if (pendingAmount <= 0) {
            broadcastLog("Notification ignored: no pending vending payment.");
            return;
        }

        if (trx.isEmpty()) {
            broadcastLog("Notification ignored: no transaction ID parsed.");
            return;
        }

        String lastTrx = AppPrefs.get(this)
                .getString(AppPrefs.KEY_LAST_TRX, "");

        if (trx.equalsIgnoreCase(lastTrx)) {
            broadcastLog("Notification ignored: duplicate transaction ID.");
            return;
        }

        String cmd = "PAYMENT_RECEIVED:" + amount + ":" + trx;

        if (sendLine(cmd)) {
            AppPrefs.get(this).edit()
                    .putString(AppPrefs.KEY_LAST_TRX, trx)
                    .apply();

            String relation;
            if (amount < pendingAmount) {
                relation = "underpayment";
            } else if (amount > pendingAmount) {
                relation = "overpayment";
            } else {
                relation = "exact payment";
            }

            broadcastLog(
                    "Verified bKash payment sent to Bluetooth Module: " +
                    amount + " Tk (" + relation + ")."
            );
        }
    }

    private void clearPending() {
        pendingAmount = 0;

        AppPrefs.get(this).edit()
                .putBoolean(AppPrefs.KEY_PENDING, false)
                .putInt(AppPrefs.KEY_PENDING_AMOUNT, 0)
                .apply();
    }

    private void setStatus(String status, boolean connected) {
        AppPrefs.get(this).edit()
                .putString(AppPrefs.KEY_STATUS, status)
                .putBoolean(AppPrefs.KEY_BT_CONNECTED, connected)
                .apply();

        Intent i = new Intent(ACTION_STATE);
        i.setPackage(getPackageName());
        i.putExtra("status", status);
        i.putExtra("connected", connected);
        sendBroadcast(i);
    }

    private void broadcastLog(String text) {
        AppPrefs.get(this).edit()
                .putString(AppPrefs.KEY_STATUS, text)
                .apply();

        Intent i = new Intent(ACTION_STATE);
        i.setPackage(getPackageName());
        i.putExtra("status", text);
        i.putExtra(
                "connected",
                AppPrefs.get(this)
                        .getBoolean(AppPrefs.KEY_BT_CONNECTED, false)
        );
        sendBroadcast(i);
    }

    private void disconnect() {
        disconnectInternal(true);
        setStatus("Disconnected.", false);
        updateForeground("Bridge idle");
    }

    private synchronized void disconnectInternal(boolean clearState) {
        running = false;

        try { if (input != null) input.close(); } catch (Exception ignored) {}
        try { if (output != null) output.close(); } catch (Exception ignored) {}
        try { if (socket != null) socket.close(); } catch (Exception ignored) {}

        input = null;
        output = null;
        socket = null;

        if (clearState) {
            clearPending();
        }
    }

    private void createChannel() {
        if (Build.VERSION.SDK_INT >= 26) {
            NotificationChannel channel = new NotificationChannel(
                    CHANNEL_ID,
                    "Vending Bluetooth Module link",
                    NotificationManager.IMPORTANCE_LOW
            );

            NotificationManager nm = getSystemService(NotificationManager.class);
            nm.createNotificationChannel(channel);
        }
    }

    private Notification buildNotification(String text) {
        Intent open = new Intent(this, MainActivity.class);

        PendingIntent pi = PendingIntent.getActivity(
                this,
                0,
                open,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE
        );

        return new Notification.Builder(this, CHANNEL_ID)
                .setContentTitle("Vending Payment Link")
                .setContentText(text)
                .setSmallIcon(R.drawable.ic_bridge)
                .setContentIntent(pi)
                .setOngoing(true)
                .build();
    }

    private void updateForeground(String text) {
        NotificationManager nm =
                (NotificationManager) getSystemService(NOTIFICATION_SERVICE);

        nm.notify(NOTIFICATION_ID, buildNotification(text));
    }

    @Override
    public void onDestroy() {
        disconnectInternal(false);
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
