package com.vending.bkashbridge;

import java.util.Locale;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

public final class NotificationParser {

    public static final class Result {
        public final Integer amount;
        public final String trxId;
        public final boolean looksLikeBkashReceive;

        public Result(
                Integer amount,
                String trxId,
                boolean looksLikeBkashReceive) {

            this.amount = amount;
            this.trxId = trxId;
            this.looksLikeBkashReceive = looksLikeBkashReceive;
        }

        public boolean isComplete() {
            return looksLikeBkashReceive
                    && amount != null
                    && trxId != null
                    && !trxId.isEmpty();
        }
    }

    private NotificationParser() {}


    /*
     * Exact format observed on the user's receiving phone:
     *
     * You have received Tk 50.00 from 01XXXXXXXXX.
     * Fee Tk 0.00. Balance Tk 292.46.
     * TrxID DII2LV2ZQ2 at 18/09/2026 03:27
     *
     * We intentionally parse the amount ONLY from the
     * "You have received Tk ..." phrase.
     *
     * This prevents Fee and Balance from ever being mistaken for
     * the vending payment amount.
     */
    private static final Pattern RECEIVED_AMOUNT = Pattern.compile(
            "(?i)you\\s+have\\s+received\\s+tk\\s+" +
            "([0-9][0-9,]*(?:\\.\\d{1,2})?)"
    );

    private static final Pattern TRX_ID = Pattern.compile(
            "(?i)trxid\\s+([A-Z0-9]+)"
    );


    public static Result parse(String text) {
        if (text == null) text = "";

        Integer amount = null;
        String trxId = null;
        boolean looksLikeReceive = false;

        Matcher amountMatcher = RECEIVED_AMOUNT.matcher(text);

        if (amountMatcher.find()) {
            looksLikeReceive = true;

            try {
                String n = amountMatcher.group(1).replace(",", "");
                double value = Double.parseDouble(n);

                /*
                 * Current vending balance/price protocol is integer Tk.
                 * Accept 50.00 as 50, but do not silently round 50.50.
                 */
                if (value > 0
                        && value <= 65535
                        && Math.floor(value) == value) {

                    amount = (int) value;
                }

            } catch (Exception ignored) {}
        }

        Matcher trxMatcher = TRX_ID.matcher(text);

        if (trxMatcher.find()) {
            trxId = trxMatcher.group(1)
                    .trim()
                    .toUpperCase(Locale.US);
        }

        return new Result(amount, trxId, looksLikeReceive);
    }
}
