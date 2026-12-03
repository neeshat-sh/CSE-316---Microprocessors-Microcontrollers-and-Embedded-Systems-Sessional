/*
=========================================================
 ESP32 bKash PHONE BRIDGE
=========================================================

ROLE
----
ATmega32 remains the vending-machine controller.

ATmega32 <-> ESP32:
    UART2 @ 9600 baud

Android phone <-> ESP32:
    Bluetooth Classic Serial Port Profile (SPP)

ATmega protocol is kept compatible with the existing V7 firmware.

ATmega -> ESP32:
    BKASH_START:50
    BKASH_START:25
    BKASH_CANCEL

ESP32 -> ATmega:
    BKASH_OK:50
    BKASH_OK:25
    BKASH_FAIL

Phone -> ESP32 over Bluetooth:
    PAYMENT_OK:<amount>:<trxid>     preferred final format
    PAYMENT_OK:<amount>             allowed during early testing
    PAYMENT_FAIL
    STATUS
    PING

ESP32 -> Phone over Bluetooth:
    PAYMENT_REQUEST:<amount>
    PAYMENT_ACCEPTED:<amount>
    PAYMENT_REJECTED:...
    PAYMENT_CANCELLED
    PONG
    STATUS:...

WIRING
------
ESP32 D16 / GPIO16 / RX2
    <- ATmega32 PD1 / TXD through 5V -> 3.3V divider

ESP32 D17 / GPIO17 / TX2
    -> ATmega32 PD0 / RXD

ESP32 GND
    -> ATmega32 GND

Power ESP32 by USB during development.

IMPORTANT
---------
This sketch uses Bluetooth Classic SPP via BluetoothSerial.
It is intended for the original ESP32 family that supports Classic BT.
=========================================================
*/

#include <Arduino.h>
#include "BluetoothSerial.h"


/* ---------------- USB DEBUG SERIAL ---------------- */
#define USB_BAUD 115200


/* ---------------- UART TO ATMEGA ---------------- */
#define VENDING_BAUD 9600
#define ESP_RX2_PIN  16
#define ESP_TX2_PIN  17


/* ---------------- BLUETOOTH ---------------- */
const char *BT_DEVICE_NAME = "Vending-bKash";


/*
   0 = allow PAYMENT_OK:<amount> while bringing the system up.
   1 = require PAYMENT_OK:<amount>:<trxid>.

   Keep 0 for the first Tasker tests.
   Once the actual bKash notification parser is working, change to 1.
*/
#define REQUIRE_TRX_ID 0


HardwareSerial VendingSerial(2);
BluetoothSerial SerialBT;


/* ---------------- PAYMENT STATE ---------------- */
bool paymentPending = false;
uint16_t pendingAmount = 0;

String lastAcceptedTrxId = "";


/* =========================================================
   HELPERS
   ========================================================= */

String readLineFrom(Stream &port)
{
    String line = port.readStringUntil('\n');
    line.trim();
    return line;
}


void sendPhoneLine(const String &line)
{
    SerialBT.println(line);

    Serial.print("[BT -> PHONE] ");
    Serial.println(line);
}


void sendAtmegaLine(const String &line)
{
    VendingSerial.println(line);

    Serial.print("[UART -> ATMEGA] ");
    Serial.println(line);
}


bool parsePositiveAmount(const String &text, uint16_t &amount)
{
    if (text.length() == 0)
        return false;

    for (size_t i = 0; i < text.length(); i++)
    {
        if (!isDigit(text[i]))
            return false;
    }

    long value = text.toInt();

    if (value <= 0 || value > 65535)
        return false;

    amount = (uint16_t)value;
    return true;
}


/*
   Parse:
       PAYMENT_OK:50
   or:
       PAYMENT_OK:50:ABC123XYZ

   Returns true only if the syntax is valid.
*/
bool parsePhonePaymentOk(
    const String &line,
    uint16_t &amount,
    String &trxId)
{
    const String prefix = "PAYMENT_OK:";

    if (!line.startsWith(prefix))
        return false;

    String rest = line.substring(prefix.length());

    int colon = rest.indexOf(':');

    String amountText;

    if (colon < 0)
    {
        amountText = rest;
        trxId = "";
    }
    else
    {
        amountText = rest.substring(0, colon);
        trxId = rest.substring(colon + 1);
        trxId.trim();
    }

    amountText.trim();

    if (!parsePositiveAmount(amountText, amount))
        return false;

#if REQUIRE_TRX_ID
    if (trxId.length() == 0)
        return false;
#endif

    return true;
}


/* =========================================================
   ATMEGA -> ESP32
   ========================================================= */

void handleAtmegaMessage(String line)
{
    line.trim();

    if (line.length() == 0)
        return;

    Serial.print("[ATMEGA -> UART] ");
    Serial.println(line);


    if (line.startsWith("BKASH_START:"))
    {
        String amountText = line.substring(String("BKASH_START:").length());
        uint16_t amount;

        if (!parsePositiveAmount(amountText, amount))
        {
            Serial.println("[ERROR] Invalid BKASH_START amount.");
            sendAtmegaLine("BKASH_FAIL");
            return;
        }

        pendingAmount = amount;
        paymentPending = true;

        Serial.println();
        Serial.println("================================");
        Serial.println("NEW VENDING bKash REQUEST");
        Serial.print("Amount: ");
        Serial.print(pendingAmount);
        Serial.println(" Tk");
        Serial.println("Waiting for phone confirmation...");
        Serial.println("================================");

        /*
           If Tasker/plugin is connected, it can also receive this.
           This is useful later if we want Tasker to know exactly what
           amount the machine is waiting for.
        */
        sendPhoneLine(
            "PAYMENT_REQUEST:" + String(pendingAmount)
        );

        return;
    }


    if (line == "BKASH_CANCEL")
    {
        if (paymentPending)
        {
            Serial.println("[ATMEGA] Current payment timed out/cancelled.");
        }

        paymentPending = false;
        pendingAmount = 0;

        sendPhoneLine("PAYMENT_CANCELLED");
        return;
    }


    Serial.println("[INFO] Unknown ATmega message ignored.");
}


/* =========================================================
   PHONE -> ESP32
   ========================================================= */

void handlePhoneMessage(String line)
{
    line.trim();

    if (line.length() == 0)
        return;

    Serial.print("[PHONE -> BT] ");
    Serial.println(line);


    if (line.equalsIgnoreCase("PING"))
    {
        sendPhoneLine("PONG");
        return;
    }


    if (line.equalsIgnoreCase("STATUS"))
    {
        if (paymentPending)
        {
            sendPhoneLine(
                "STATUS:PENDING:" + String(pendingAmount)
            );
        }
        else
        {
            sendPhoneLine("STATUS:IDLE");
        }

        return;
    }


    if (line.equalsIgnoreCase("PAYMENT_FAIL"))
    {
        if (!paymentPending)
        {
            sendPhoneLine("PAYMENT_REJECTED:NO_REQUEST");
            return;
        }

        sendAtmegaLine("BKASH_FAIL");

        paymentPending = false;
        pendingAmount = 0;

        sendPhoneLine("PAYMENT_FAILED_SENT");
        return;
    }


    uint16_t receivedAmount;
    String trxId;

    if (parsePhonePaymentOk(line, receivedAmount, trxId))
    {
        /*
           Never approve payment unless the vending machine is actually
           waiting for one.
        */
        if (!paymentPending)
        {
            sendPhoneLine("PAYMENT_REJECTED:NO_REQUEST");
            return;
        }


        /*
           Amount must match the exact amount requested by the ATmega.
        */
        if (receivedAmount != pendingAmount)
        {
            sendPhoneLine(
                "PAYMENT_REJECTED:AMOUNT_MISMATCH"
            );

            Serial.print("[SECURITY] Pending amount = ");
            Serial.print(pendingAmount);
            Serial.print(", phone reported = ");
            Serial.println(receivedAmount);

            return;
        }


        /*
           When a transaction ID is available, reject an already accepted
           transaction ID.

           This becomes important once real notification parsing is used.
        */
        if (trxId.length() > 0 &&
            trxId == lastAcceptedTrxId)
        {
            sendPhoneLine(
                "PAYMENT_REJECTED:DUPLICATE_TRX"
            );
            return;
        }


        /*
           Preserve the ATmega V7 protocol exactly.
        */
        sendAtmegaLine(
            "BKASH_OK:" + String(pendingAmount)
        );


        if (trxId.length() > 0)
        {
            lastAcceptedTrxId = trxId;
        }


        sendPhoneLine(
            "PAYMENT_ACCEPTED:" + String(pendingAmount)
        );


        paymentPending = false;
        pendingAmount = 0;

        return;
    }


    sendPhoneLine("ERROR:UNKNOWN_COMMAND");
}


/* =========================================================
   USB SERIAL TEST COMMANDS
   ========================================================= */

/*
   USB Serial Monitor is retained as a diagnostic fallback.

   Commands:
       STATUS
       SUCCESS
       FAIL

   SUCCESS mimics a phone approval using the current pending amount.
*/
void handleUsbCommand(String line)
{
    line.trim();

    if (line.length() == 0)
        return;

    String upper = line;
    upper.toUpperCase();


    if (upper == "STATUS")
    {
        if (paymentPending)
        {
            Serial.print("Payment pending: ");
            Serial.print(pendingAmount);
            Serial.println(" Tk");
        }
        else
        {
            Serial.println("No payment pending.");
        }

        return;
    }


    if (upper == "SUCCESS" || upper == "OK")
    {
        if (!paymentPending)
        {
            Serial.println("No payment pending.");
            return;
        }

        String simulated =
            "PAYMENT_OK:" + String(pendingAmount) + ":USBTEST";

        Serial.print("[USB TEST] Simulating phone message: ");
        Serial.println(simulated);

        handlePhoneMessage(simulated);
        return;
    }


    if (upper == "FAIL")
    {
        handlePhoneMessage("PAYMENT_FAIL");
        return;
    }


    Serial.println("USB commands: SUCCESS, FAIL, STATUS");
}


/* =========================================================
   SETUP
   ========================================================= */

void setup()
{
    Serial.begin(USB_BAUD);
    Serial.setTimeout(50);


    VendingSerial.begin(
        VENDING_BAUD,
        SERIAL_8N1,
        ESP_RX2_PIN,
        ESP_TX2_PIN
    );

    VendingSerial.setTimeout(50);


#if !defined(CONFIG_BT_ENABLED) || !defined(CONFIG_BLUEDROID_ENABLED)
#error Bluetooth is not enabled for this ESP32 target
#endif

#if !defined(CONFIG_BT_SPP_ENABLED)
#error Bluetooth Classic SPP is not available on this ESP32 target
#endif


    if (!SerialBT.begin(BT_DEVICE_NAME))
    {
        Serial.println("[FATAL] BluetoothSerial failed to start.");
        while (true)
        {
            delay(1000);
        }
    }

    SerialBT.setTimeout(50);


    delay(500);

    Serial.println();
    Serial.println("ESP32 bKash PHONE bridge ready.");
    Serial.print("Bluetooth device name: ");
    Serial.println(BT_DEVICE_NAME);
    Serial.println("Pair the Android phone with this device.");
    Serial.println();
    Serial.println("ATmega UART: 9600 baud on D16/D17");
    Serial.println("USB debug:   115200 baud");
    Serial.println();
    Serial.println("Phone command formats:");
    Serial.println("  PAYMENT_OK:<amount>");
    Serial.println("  PAYMENT_OK:<amount>:<trxid>");
    Serial.println("  PAYMENT_FAIL");
    Serial.println("  STATUS");
    Serial.println("  PING");
}


/* =========================================================
   MAIN LOOP
   ========================================================= */

void loop()
{
    /*
       ATmega -> ESP32 UART
    */
    if (VendingSerial.available())
    {
        String line = readLineFrom(VendingSerial);

        if (line.length() > 0)
        {
            handleAtmegaMessage(line);
        }
    }


    /*
       Android phone -> ESP32 Bluetooth SPP
    */
    if (SerialBT.available())
    {
        String line = readLineFrom(SerialBT);

        if (line.length() > 0)
        {
            handlePhoneMessage(line);
        }
    }


    /*
       USB Serial Monitor diagnostic path
    */
    if (Serial.available())
    {
        String line = readLineFrom(Serial);

        if (line.length() > 0)
        {
            handleUsbCommand(line);
        }
    }


    delay(5);
}
