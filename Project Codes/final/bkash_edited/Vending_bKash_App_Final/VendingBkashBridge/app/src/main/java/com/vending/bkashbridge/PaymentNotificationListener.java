package com.vending.bkashbridge;

import android.app.Notification;
import android.app.Person;
import android.content.Intent;
import android.os.Bundle;
import android.os.Parcelable;
import android.service.notification.NotificationListenerService;
import android.service.notification.StatusBarNotification;

import java.lang.reflect.Array;
import java.util.ArrayList;
import java.util.Set;

public class PaymentNotificationListener extends NotificationListenerService {

    /*
     * Exact source observed on the receiving phone:
     * Google Messages notification generated for an SMS sender named bKash.
     */
    private static final String EXPECTED_PACKAGE =
            "com.google.android.apps.messaging";

    private static final String EXPECTED_TITLE =
            "bKash";

    @Override
    public void onNotificationPosted(StatusBarNotification sbn) {
        if (sbn == null || sbn.getNotification() == null) return;

        String pkg = sbn.getPackageName();

        // Ignore our own foreground-service notification.
        if (getPackageName().equals(pkg)) return;

        Notification n = sbn.getNotification();

        /*
         * IMPORTANT:
         * Android may post an automatic GROUP SUMMARY immediately after
         * the real bKash child notification.
         *
         * Those summary notifications commonly contain no title/body and
         * were overwriting the useful child notification in V1/V2.
         *
         * Ignore them completely.
         */
        if ((n.flags & Notification.FLAG_GROUP_SUMMARY) != 0) {
            Intent ui = new Intent(BluetoothBridgeService.ACTION_STATE);
            ui.setPackage(getPackageName());
            ui.putExtra(
                    "status",
                    "Ignored group-summary notification from " + pkg
            );
            sendBroadcast(ui);
            return;
        }

        Bundle extras = n.extras;

        String title = firstNonEmpty(
                safe(extras.getCharSequence(Notification.EXTRA_TITLE)),
                safe(extras.getCharSequence(Notification.EXTRA_TITLE_BIG))
        );

        StringBuilder body = new StringBuilder();

        append(body, title);
        append(body, safe(extras.getCharSequence(Notification.EXTRA_TEXT)));
        append(body, safe(extras.getCharSequence(Notification.EXTRA_BIG_TEXT)));
        append(body, safe(extras.getCharSequence(Notification.EXTRA_SUB_TEXT)));
        append(body, safe(extras.getCharSequence(Notification.EXTRA_INFO_TEXT)));
        append(body, safe(extras.getCharSequence(Notification.EXTRA_SUMMARY_TEXT)));

        CharSequence[] lines =
                extras.getCharSequenceArray(Notification.EXTRA_TEXT_LINES);

        if (lines != null) {
            for (CharSequence cs : lines) {
                append(body, safe(cs));
            }
        }

        // MessagingStyle can store visible text under android.messages.
        Parcelable[] messages =
                extras.getParcelableArray(Notification.EXTRA_MESSAGES);

        if (messages != null) {
            for (Parcelable p : messages) {
                if (!(p instanceof Bundle)) continue;

                Bundle b = (Bundle) p;
                append(body, safe(b.getCharSequence("text")));

                Object sender = b.get("sender");
                if (sender != null) append(body, stringify(sender));

                Object senderPerson = b.get("sender_person");
                if (senderPerson instanceof Person) {
                    append(body, safe(((Person) senderPerson).getName()));
                }
            }
        }

        // Some apps still populate old ticker text.
        append(body, safe(n.tickerText));

        String combined = body.toString().trim();
        String rawDump = buildRawDump(sbn, n, extras);

        AppPrefs.get(this).edit()
                .putString(AppPrefs.KEY_LAST_PACKAGE, pkg)
                .putString(AppPrefs.KEY_LAST_TITLE, title)
                .putString(AppPrefs.KEY_LAST_BODY, combined)
                .putString(AppPrefs.KEY_LAST_RAW, rawDump)
                .apply();

        Intent ui = new Intent(BluetoothBridgeService.ACTION_STATE);
        ui.setPackage(getPackageName());
        ui.putExtra("status", "Captured notification from " + pkg);
        sendBroadcast(ui);

        boolean autoApprove = AppPrefs.get(this)
                .getBoolean(AppPrefs.KEY_AUTO_APPROVE, false);

        /*
         * Final observed-source validation.
         *
         * The real payment SMS is surfaced by Google Messages and its
         * notification title is "bKash".
         *
         * Both must match before we even attempt payment parsing.
         */
        if (!autoApprove) return;

        if (!EXPECTED_PACKAGE.equals(pkg)) return;

        if (!EXPECTED_TITLE.equalsIgnoreCase(title.trim())) return;

        boolean pending = AppPrefs.get(this)
                .getBoolean(AppPrefs.KEY_PENDING, false);

        int pendingAmount = AppPrefs.get(this)
                .getInt(AppPrefs.KEY_PENDING_AMOUNT, 0);

        if (!pending || pendingAmount <= 0) return;

        NotificationParser.Result parsed =
                NotificationParser.parse(combined);

        /*
         * Forward any complete, verified receive notification while a
         * vending payment request is pending. The ATmega32 central
         * controller decides underpayment / exact / overpayment policy.
         */
        if (!parsed.isComplete()) return;

        Intent approve =
                new Intent(this, BluetoothBridgeService.class);

        approve.setAction(
                BluetoothBridgeService.ACTION_NOTIFICATION_PAYMENT
        );

        approve.putExtra(
                BluetoothBridgeService.EXTRA_AMOUNT,
                parsed.amount
        );

        approve.putExtra(
                BluetoothBridgeService.EXTRA_TRX,
                parsed.trxId
        );

        startService(approve);
    }


    private static String buildRawDump(
            StatusBarNotification sbn,
            Notification n,
            Bundle extras) {

        StringBuilder out = new StringBuilder();

        line(out, "package", sbn.getPackageName());
        line(out, "id", String.valueOf(sbn.getId()));
        line(out, "tag", String.valueOf(sbn.getTag()));
        line(out, "postTime", String.valueOf(sbn.getPostTime()));

        if (android.os.Build.VERSION.SDK_INT >= 26) {
            line(out, "channelId", safe(n.getChannelId()));
        }

        line(out, "category", safe(n.category));
        line(out, "group", safe(n.getGroup()));
        line(out, "sortKey", safe(n.getSortKey()));
        line(out, "tickerText", safe(n.tickerText));
        line(out, "flags", String.valueOf(n.flags));
        line(
                out,
                "isGroupSummary",
                ((n.flags & Notification.FLAG_GROUP_SUMMARY) != 0)
                        ? "true"
                        : "false"
        );
        line(out, "visibility", String.valueOf(n.visibility));

        if (n.actions != null) {
            for (int i = 0; i < n.actions.length; i++) {
                Notification.Action a = n.actions[i];

                line(
                        out,
                        "action[" + i + "].title",
                        a == null ? "" : safe(a.title)
                );
            }
        }

        out.append("\n--- EXTRAS ---\n");

        try {
            Set<String> keys = extras.keySet();

            for (String key : keys) {
                Object value;

                try {
                    value = extras.get(key);
                } catch (Exception e) {
                    value = "<error reading>";
                }

                out.append(key)
                        .append(" = ")
                        .append(stringify(value))
                        .append('\n');
            }

        } catch (Exception e) {
            out.append("<could not enumerate extras>\n");
        }

        return out.toString().trim();
    }


    private static String stringify(Object value) {
        if (value == null) return "<null>";

        if (value instanceof CharSequence) {
            return value.toString();
        }

        if (value instanceof Bundle) {
            Bundle b = (Bundle) value;
            StringBuilder s = new StringBuilder("{");

            boolean first = true;

            for (String key : b.keySet()) {
                if (!first) s.append(", ");
                first = false;

                Object nested;

                try {
                    nested = b.get(key);
                } catch (Exception e) {
                    nested = "<error>";
                }

                s.append(key)
                        .append("=")
                        .append(stringify(nested));
            }

            s.append("}");
            return s.toString();
        }

        Class<?> cls = value.getClass();

        if (cls.isArray()) {
            int len = Array.getLength(value);
            StringBuilder s = new StringBuilder("[");

            for (int i = 0; i < len; i++) {
                if (i > 0) s.append(", ");
                s.append(stringify(Array.get(value, i)));
            }

            s.append("]");
            return s.toString();
        }

        if (value instanceof ArrayList<?>) {
            StringBuilder s = new StringBuilder("[");
            ArrayList<?> list = (ArrayList<?>) value;

            for (int i = 0; i < list.size(); i++) {
                if (i > 0) s.append(", ");
                s.append(stringify(list.get(i)));
            }

            s.append("]");
            return s.toString();
        }

        if (value instanceof Person) {
            Person p = (Person) value;
            return "Person{name=" + safe(p.getName()) + "}";
        }

        return String.valueOf(value);
    }


    private static String firstNonEmpty(String... values) {
        for (String s : values) {
            if (s != null && !s.trim().isEmpty()) return s.trim();
        }
        return "";
    }


    private static String safe(CharSequence cs) {
        return cs == null ? "" : cs.toString();
    }


    private static String safe(String s) {
        return s == null ? "" : s;
    }


    private static void append(StringBuilder b, String s) {
        if (s == null || s.trim().isEmpty()) return;

        String value = s.trim();

        if (b.indexOf(value) >= 0) return;

        if (b.length() > 0) b.append("\n");
        b.append(value);
    }


    private static void line(
            StringBuilder out,
            String key,
            String value) {

        out.append(key)
                .append(" = ")
                .append(value == null ? "" : value)
                .append('\n');
    }
}
