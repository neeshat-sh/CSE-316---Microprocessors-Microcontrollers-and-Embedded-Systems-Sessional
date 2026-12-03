/*
=========================================================
 BLUETOOTH MODULE - FINAL VENDING PAYMENT BRIDGE
 Hardware implementation: ESP32
=========================================================

SYSTEM ROLE
-----------
ATmega32 is the CENTRAL vending-machine controller.

This ESP32 is used only as the Bluetooth/UART communication module:

Android phone
    <-> Bluetooth Classic SPP
Bluetooth Module (ESP32)
    <-> UART2 @ 9600 baud
ATmega32 central controller

The module does NOT decide whether an amount is sufficient.
It forwards the ACTUAL received bKash amount to the ATmega32.

ATmega32 -> Bluetooth Module:
    BKASH_START:<requestedPrice>
    BKASH_CANCEL

Bluetooth Module -> ATmega32:
    BKASH_PAID:<actualPaidAmount>
    BKASH_FAIL

Phone -> Bluetooth Module:
    PAYMENT_RECEIVED:<actualAmount>:<trxid>
    PAYMENT_FAIL
    STATUS
    PING

Bluetooth Module -> Phone:
    PAYMENT_REQUEST:<requestedPrice>
    PAYMENT_ACCEPTED:<actualAmount>
    PAYMENT_REJECTED:...
    PAYMENT_CANCELLED
    PONG
    STATUS:...

WIRING
------
GPIO16 / RX2
    <- ATmega32 PD1 / TXD through 5V -> 3.3V divider

GPIO17 / TX2
    -> ATmega32 PD0 / RXD

GND
    -> ATmega32 common GND

Power this Bluetooth module by USB during the current build.

IMPORTANT
---------
Bluetooth Classic SPP is used through BluetoothSerial.
The target hardware must support Bluetooth Classic.
=========================================================
*/

#include <Arduino.h>
#include "BluetoothSerial.h"

#define USB_BAUD       115200
#define VENDING_BAUD   9600
#define MODULE_RX2_PIN 16
#define MODULE_TX2_PIN 17

const char *BT_DEVICE_NAME = "Vending-bKash";

HardwareSerial VendingSerial(2);
BluetoothSerial SerialBT;

bool paymentPending = false;
uint16_t pendingAmount = 0;
String lastAcceptedTrxId = "";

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

bool parsePhonePayment(const String &line, uint16_t &amount, String &trxId)
{
    const String prefix = "PAYMENT_RECEIVED:";

    if (!line.startsWith(prefix))
        return false;

    String rest = line.substring(prefix.length());
    int colon = rest.indexOf(':');

    if (colon <= 0)
        return false;

    String amountText = rest.substring(0, colon);
    trxId = rest.substring(colon + 1);

    amountText.trim();
    trxId.trim();

    if (!parsePositiveAmount(amountText, amount))
        return false;

    if (trxId.length() == 0)
        return false;

    return true;
}

void handleAtmegaMessage(String line)
{
    line.trim();
    if (line.length() == 0)
        return;

    Serial.print("[ATMEGA -> MODULE] ");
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
        Serial.println("NEW bKash VENDING REQUEST");
        Serial.print("Requested price: ");
        Serial.print(pendingAmount);
        Serial.println(" Tk");
        Serial.println("Waiting for phone payment notification...");
        Serial.println("================================");

        sendPhoneLine("PAYMENT_REQUEST:" + String(pendingAmount));
        return;
    }

    if (line == "BKASH_CANCEL")
    {
        if (paymentPending)
            Serial.println("[ATMEGA] Payment window timed out/cancelled.");

        paymentPending = false;
        pendingAmount = 0;
        sendPhoneLine("PAYMENT_CANCELLED");
        return;
    }

    Serial.println("[INFO] Unknown ATmega message ignored.");
}

void handlePhoneMessage(String line)
{
    line.trim();
    if (line.length() == 0)
        return;

    Serial.print("[PHONE -> MODULE] ");
    Serial.println(line);

    if (line.equalsIgnoreCase("PING"))
    {
        sendPhoneLine("PONG");
        return;
    }

    if (line.equalsIgnoreCase("STATUS"))
    {
        if (paymentPending)
            sendPhoneLine("STATUS:PENDING:" + String(pendingAmount));
        else
            sendPhoneLine("STATUS:IDLE");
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

    uint16_t receivedAmount = 0;
    String trxId;

    if (parsePhonePayment(line, receivedAmount, trxId))
    {
        if (!paymentPending)
        {
            sendPhoneLine("PAYMENT_REJECTED:NO_REQUEST");
            return;
        }

        if (trxId == lastAcceptedTrxId)
        {
            sendPhoneLine("PAYMENT_REJECTED:DUPLICATE_TRX");
            return;
        }

        /*
           No amount comparison is done here.
           ATmega32 owns the under/exact/over-payment policy.
        */
        sendAtmegaLine("BKASH_PAID:" + String(receivedAmount));
        lastAcceptedTrxId = trxId;
        sendPhoneLine("PAYMENT_ACCEPTED:" + String(receivedAmount));

        Serial.print("[PAYMENT] Requested = ");
        Serial.print(pendingAmount);
        Serial.print(" Tk, received = ");
        Serial.print(receivedAmount);
        Serial.println(" Tk. Forwarded to ATmega.");

        paymentPending = false;
        pendingAmount = 0;
        return;
    }

    sendPhoneLine("ERROR:UNKNOWN_COMMAND");
}

void handleUsbCommand(String line)
{
    line.trim();
    if (line.length() == 0)
        return;

    if (line.equalsIgnoreCase("STATUS"))
    {
        Serial.print("Payment pending: ");
        Serial.println(paymentPending ? "YES" : "NO");
        if (paymentPending)
        {
            Serial.print("Requested amount: ");
            Serial.print(pendingAmount);
            Serial.println(" Tk");
        }
        return;
    }

    /* Bench test: simulate an exact payment. */
    if (line.equalsIgnoreCase("SUCCESS") || line.equalsIgnoreCase("OK"))
    {
        if (!paymentPending)
        {
            Serial.println("[USB] No payment request is pending.");
            return;
        }

        sendAtmegaLine("BKASH_PAID:" + String(pendingAmount));
        sendPhoneLine("PAYMENT_ACCEPTED:" + String(pendingAmount));
        paymentPending = false;
        pendingAmount = 0;
        Serial.println("[USB] Exact test payment forwarded.");
        return;
    }

    /* Bench-test arbitrary amount: PAID 25, PAID 70, etc. */
    if (line.startsWith("PAID "))
    {
        if (!paymentPending)
        {
            Serial.println("[USB] No payment request is pending.");
            return;
        }

        uint16_t amount = 0;
        String value = line.substring(5);
        value.trim();

        if (!parsePositiveAmount(value, amount))
        {
            Serial.println("[USB] Invalid PAID amount.");
            return;
        }

        sendAtmegaLine("BKASH_PAID:" + String(amount));
        sendPhoneLine("PAYMENT_ACCEPTED:" + String(amount));
        paymentPending = false;
        pendingAmount = 0;

        Serial.print("[USB] Test payment forwarded: ");
        Serial.print(amount);
        Serial.println(" Tk");
        return;
    }

    if (line.equalsIgnoreCase("FAIL"))
    {
        if (!paymentPending)
        {
            Serial.println("[USB] No payment request is pending.");
            return;
        }

        sendAtmegaLine("BKASH_FAIL");
        sendPhoneLine("PAYMENT_FAILED_SENT");
        paymentPending = false;
        pendingAmount = 0;
        Serial.println("[USB] Failure sent.");
        return;
    }

    Serial.println("Commands: STATUS, SUCCESS, PAID <amount>, FAIL");
}

void setup()
{
    Serial.begin(USB_BAUD);
    Serial.setTimeout(25);

    VendingSerial.begin(
        VENDING_BAUD,
        SERIAL_8N1,
        MODULE_RX2_PIN,
        MODULE_TX2_PIN
    );
    VendingSerial.setTimeout(25);

    SerialBT.begin(BT_DEVICE_NAME);
    SerialBT.setTimeout(25);

    Serial.println();
    Serial.println("================================");
    Serial.println("VENDING BLUETOOTH MODULE READY");
    Serial.println("ATmega32 remains the central controller.");
    Serial.print("Bluetooth device: ");
    Serial.println(BT_DEVICE_NAME);
    Serial.println("UART2: 9600 baud, RX=GPIO16, TX=GPIO17");
    Serial.println("USB commands: STATUS, SUCCESS, PAID <amount>, FAIL");
    Serial.println("================================");
}

void loop()
{
    while (VendingSerial.available())
    {
        String line = readLineFrom(VendingSerial);
        if (line.length() > 0)
            handleAtmegaMessage(line);
    }

    while (SerialBT.available())
    {
        String line = readLineFrom(SerialBT);
        if (line.length() > 0)
            handlePhoneMessage(line);
    }

    while (Serial.available())
    {
        String line = readLineFrom(Serial);
        if (line.length() > 0)
            handleUsbCommand(line);
    }

    delay(2);
}
