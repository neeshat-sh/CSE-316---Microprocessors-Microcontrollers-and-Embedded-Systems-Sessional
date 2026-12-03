package com.vending.bkashbridge;

import android.content.Context;
import android.content.SharedPreferences;

public final class AppPrefs {
    private AppPrefs() {}

    private static final String FILE = "bridge_prefs";

    public static final String KEY_SOURCE_PACKAGE = "source_package";
    public static final String KEY_AUTO_APPROVE = "auto_approve";
    public static final String KEY_LAST_PACKAGE = "last_package";
    public static final String KEY_LAST_TITLE = "last_title";
    public static final String KEY_LAST_BODY = "last_body";
    public static final String KEY_LAST_RAW = "last_raw";
    public static final String KEY_LAST_TRX = "last_trx";
    public static final String KEY_PENDING = "pending";
    public static final String KEY_PENDING_AMOUNT = "pending_amount";
    public static final String KEY_BT_CONNECTED = "bt_connected";
    public static final String KEY_STATUS = "status";

    public static SharedPreferences get(Context c) {
        return c.getSharedPreferences(FILE, Context.MODE_PRIVATE);
    }
}
