#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include <stdint.h>
#include <stdbool.h>

/*
=========================================================
 ATmega32 + MFRC522 + I2C LCD
 + TWO-SLOT SERVO DISPENSER + HC-SR04
 INTEGRATED VENDING MACHINE FINAL - BLUETOOTH BKASH
=========================================================

RC522:
  SDA/SS -> PB4
  SCK    -> PB7
  MOSI   -> PB5
  MISO   -> PB6
  RST    -> PD2
  VCC    -> 3.3V
  GND    -> GND

I2C LCD:
  SDA    -> PC1
  SCL    -> PC0
  VCC    -> 5V
  GND    -> GND

Slot touch sensors:
  SLOT 1 OUT -> PA0
  SLOT 2 OUT -> PA1
  VCC        -> 5V
  GND        -> GND

Payment selector touch sensors:
  RFID OUT   -> PA2
  bKash OUT  -> PA3
  VCC        -> 5V
  GND        -> GND

Servo / continuous-rotation motors:
  SLOT 1 signal -> PD5 (OC1A)
  SLOT 2 signal -> PD4 (OC1B)
  VCC           -> suitable servo supply
  GND           -> common GND with ATmega32

HC-SR04:
  TRIG   -> PA4
  ECHO   -> PA5
  VCC    -> 5V
  GND    -> GND

Bluetooth Module UART:
  PD0 / RXD <- Bluetooth Module D17 / GPIO17 / TX2
  PD1 / TXD -> Bluetooth Module D16 / GPIO16 / RX2 through 5V->3.3V divider
  GND       -> Bluetooth Module GND

Indicators:
  Sonar/drop LED -> PD6
  Dispense LED   -> PD7

MIFARE Classic 1K:
  Balance block = 4
  Key A = FF FF FF FF FF FF

Products:
  Slot 1 price = 50 Tk
  Slot 2 price = 25 Tk

Block 4:
  byte 0 = 0x42
  byte 1 = 0x4C
  byte 2 = balance high byte
  byte 3 = balance low byte

Integrated vending flow:
  Select Slot 1 (50 Tk) or Slot 2 (25 Tk)
    -> select RFID or bKash

  RFID:
    -> scan RFID
    -> read balance
    -> touch the SAME slot button to confirm BUY
    -> deduct selected slot price and verify RFID write
    -> show new balance
    -> run ONLY selected slot motor
    -> shared sonar monitors product drop
    -> motor stops on object detection or 8-second timeout
    -> on timeout, same-card refund restores original balance
    -> remove RFID card
    -> return to product selection
=========================================================
*/


/* ---------------- SETTINGS ---------------- */

#define SLOT1_PRICE      50
#define SLOT2_PRICE      25

#define SLOT_1           1
#define SLOT_2           2

#define BALANCE_BLOCK    4

#define RFID_SS          PB4
#define RFID_RST         PD2

/* Each slot has its own product touch button. */
#define SLOT1_TOUCH_PIN  PA0
#define SLOT2_TOUCH_PIN  PA1

/*
   Dedicated payment-method selectors.
   RFID and bKash are chosen explicitly using separate TTP223 sensors.
*/
#define RFID_TOUCH_PIN   PA2
#define BKASH_TOUCH_PIN  PA3

#define PAYMENT_RFID     1
#define PAYMENT_BKASH    2

#define LCD_ADDR         0x27

/* ---------------- PAYMENT-METHOD BASE SETTINGS ---------------- */

/*
   bKash communication uses the Bluetooth Module over UART.
   After selection it waits this long, reports no payment, then returns
   to product selection.
*/
/*
   Bluetooth Module UART settings.

   9600 baud is intentionally conservative and reliable for this first
   ATmega32 <-> Bluetooth Module UART link.

   After bKash is selected, the ATmega waits up to 2 minutes for the
   Bluetooth Module to report the actual received amount.
*/
#define UART_BAUD                     9600UL
#define UART_UBRR_VALUE               ((F_CPU / (16UL * UART_BAUD)) - 1UL)

#define BKASH_ESP_TIMEOUT_MS          120000UL
#define RFID_PAYMENT_TIMEOUT_MS       120000UL

#define BKASH_PAY_OK                  50
#define BKASH_PAY_FAIL                51
#define BKASH_PAY_TIMEOUT             52
#define BKASH_PAY_BAD_RESPONSE        53

/*
   Future bKash-dispense-failure refund policy:
   offer RFID credit for a limited time rather than waiting forever.
   The helper is included now but is not called until real bKash payment
   confirmation is added in a later version.
*/
#define BKASH_REFUND_CARD_TIMEOUT_MS   15000

#define BKASH_REFUND_OK                40
#define BKASH_REFUND_TIMEOUT           41
#define BKASH_REFUND_ERROR             42

/* ---------------- DISPENSER SETTINGS ---------------- */

#define DETECT_DISTANCE       18

#define SLOT1_SERVO_STOP      3070
#define SLOT1_SERVO_RUN       2400
#define SLOT2_SERVO_STOP      3070
#define SLOT2_SERVO_RUN       2400

#define DISPENSE_TIMEOUT_MS   8000
#define SERVO_PERIOD_MS       20
#define DISPENSE_TIMEOUT_TICKS (DISPENSE_TIMEOUT_MS / SERVO_PERIOD_MS)

/*
   HC-SR04 moved away from PD0/PD1 so hardware UART remains available
   for the Bluetooth Module UART link.
*/
#define SONAR_TRIG            PA4
#define SONAR_ECHO            PA5

/* Timer1 hardware PWM outputs */
#define SLOT1_SERVO_PIN       PD5   /* OC1A */
#define SLOT2_SERVO_PIN       PD4   /* OC1B */

/* Indicators */
#define SONAR_LED             PD6
#define DISPENSE_LED          PD7

#define DISPENSE_OK           1
#define DISPENSE_TIMEOUT      0

/* Refund internal status codes */
#define REFUND_ERR_AUTH       31
#define REFUND_ERR_READ       32
#define REFUND_ERR_FORMAT     33
#define REFUND_ERR_BALANCE    34
#define REFUND_ERR_VERIFY     35


/* ---------------- STATUS ---------------- */

#define STATUS_OK       0
#define STATUS_ERROR    1
#define STATUS_TIMEOUT  2
#define STATUS_COLLISION 3
#define STATUS_NO_ROOM   4

/* Payment-specific error codes shown on the LCD while debugging. */
#define PAY_ERR_FORMAT        15
#define PAY_ERR_LOW_BAL       16
#define PAY_ERR_VERIFY        18

/* Detailed MIFARE write errors. */
#define PAY_ERR_W1_CRC        21
#define PAY_ERR_W1_TX         22
#define PAY_ERR_W1_ACK        23
#define PAY_ERR_W2_CRC        24
#define PAY_ERR_W2_TX         25
#define PAY_ERR_W2_ACK        26

/*
V7 payment error codes:
15 = invalid balance block format
16 = current balance too low
18 = final read-back verification failed

21 = write stage 1 CRC calculation failed
22 = write stage 1 transceive failed
23 = write stage 1 ACK missing/invalid
24 = write stage 2 CRC calculation failed
25 = write stage 2 transceive failed
26 = write stage 2 ACK missing/invalid

V7 does NOT generate ERR:14.
The initial successful read caches the whole block, and processPayment()
uses that cached block directly.

V7 also uses the MFRC522's default 33 dB receiver gain instead of the
maximum 48 dB gain. This is more suitable when a card may be resting
directly on the antenna.
*/


/* =========================================================
   MFRC522 REGISTERS
   ========================================================= */

#define CommandReg      0x01
#define ComIEnReg       0x02
#define DivIEnReg       0x03
#define ComIrqReg       0x04
#define DivIrqReg       0x05
#define ErrorReg        0x06
#define Status1Reg      0x07
#define Status2Reg      0x08
#define FIFODataReg     0x09
#define FIFOLevelReg    0x0A
#define ControlReg      0x0C
#define BitFramingReg   0x0D
#define CollReg         0x0E

#define ModeReg         0x11
#define TxModeReg       0x12
#define RxModeReg       0x13
#define TxControlReg    0x14
#define TxASKReg        0x15
#define RFCfgReg        0x26
#define ModWidthReg     0x24

#define CRCResultRegH   0x21
#define CRCResultRegL   0x22

#define TModeReg        0x2A
#define TPrescalerReg   0x2B
#define TReloadRegH     0x2C
#define TReloadRegL     0x2D

#define VersionReg      0x37


/* =========================================================
   PCD COMMANDS
   ========================================================= */

#define PCD_Idle        0x00
#define PCD_CalcCRC     0x03
#define PCD_Transceive  0x0C
#define PCD_MFAuthent   0x0E
#define PCD_SoftReset   0x0F


/* =========================================================
   PICC COMMANDS
   ========================================================= */

#define PICC_REQA       0x26
#define PICC_WUPA       0x52
#define PICC_ANTICOLL   0x93
#define PICC_SELECT     0x93

#define PICC_AUTH_A     0x60
#define PICC_READ       0x30
#define PICC_WRITE      0xA0
#define PICC_HALT       0x50


/* =========================================================
   GLOBALS
   ========================================================= */

uint8_t uid[4];

/*
   Cache the complete block read during the initial scan.
   This avoids issuing a second MIFARE READ after the user touches BUY.
*/
uint8_t cachedBalanceBlock[16];

/* Timer1 overflow gives one tick every 20 ms during dispensing. */
volatile uint16_t dispenseTicks = 0;
volatile uint8_t dispenseTimedOut = 0;

const uint8_t defaultKey[6] =
{
    0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF
};

/* Forward references */
void MIFARE_StopCrypto1(void);

/*
   These functions are defined later in the file, but the bKash-base
   helper functions call them earlier. Since this source is compiled as
   C++, their declarations must be visible before those calls.
*/
void Disconnect_All_Motors(void);
void showReady(void);


/* =========================================================
   DELAY
   ========================================================= */

void delay_ms(uint16_t ms)
{
    while (ms--)
        _delay_ms(1);
}


/* =========================================================
   I2C / TWI
   ========================================================= */

void TWI_Init(void)
{
    /* PC0 = SCL, PC1 = SDA */
    DDRC &= ~((1 << PC0) | (1 << PC1));
    PORTC |= (1 << PC0) | (1 << PC1);

    TWSR = 0x00;

    /* 100 kHz at 16 MHz */
    TWBR = 72;

    TWCR = (1 << TWEN);
}

void TWI_Start(void)
{
    TWCR = (1 << TWINT) | (1 << TWSTA) | (1 << TWEN);
    while (!(TWCR & (1 << TWINT)));
}

void TWI_Stop(void)
{
    TWCR = (1 << TWINT) | (1 << TWSTO) | (1 << TWEN);
    delay_ms(1);
}

void TWI_Write(uint8_t data)
{
    TWDR = data;
    TWCR = (1 << TWINT) | (1 << TWEN);
    while (!(TWCR & (1 << TWINT)));
}


/* =========================================================
   LCD
   ========================================================= */

void LCD_ExpanderWrite(uint8_t data)
{
    TWI_Start();
    TWI_Write(LCD_ADDR << 1);
    /* 0x08 keeps backlight enabled */
    TWI_Write(data | 0x08);
    TWI_Stop();
}

void LCD_Pulse(uint8_t data)
{
    LCD_ExpanderWrite(data | 0x04);
    delay_ms(1);
    LCD_ExpanderWrite(data & (uint8_t)~0x04);
    delay_ms(1);
}

void LCD_Write4(uint8_t data)
{
    LCD_ExpanderWrite(data);
    LCD_Pulse(data);
}

void LCD_Send(uint8_t data, uint8_t mode)
{
    uint8_t high = data & 0xF0;
    uint8_t low  = (data << 4) & 0xF0;

    LCD_Write4(high | mode);
    LCD_Write4(low | mode);
}

void LCD_Command(uint8_t command)
{
    LCD_Send(command, 0);
    delay_ms(2);
}

void LCD_Data(uint8_t data)
{
    LCD_Send(data, 1);
}

void LCD_Init(void)
{
    delay_ms(50);

    LCD_ExpanderWrite(0x00);
    delay_ms(5);

    LCD_Write4(0x30);
    delay_ms(5);

    LCD_Write4(0x30);
    delay_ms(1);

    LCD_Write4(0x30);
    delay_ms(1);

    LCD_Write4(0x20);
    delay_ms(1);

    LCD_Command(0x28);
    LCD_Command(0x08);
    LCD_Command(0x01);
    delay_ms(3);
    LCD_Command(0x06);
    LCD_Command(0x0C);
}

void LCD_Clear(void)
{
    LCD_Command(0x01);
    delay_ms(3);
}

void LCD_SetCursor(uint8_t col, uint8_t row)
{
    uint8_t address;

    if (row == 0)
        address = col;
    else
        address = 0x40 + col;

    LCD_Command(0x80 | address);
}

void LCD_Print(const char *text)
{
    while (*text)
        LCD_Data((uint8_t)*text++);
}

void LCD_PrintNumber(uint16_t value)
{
    char buffer[6];
    uint8_t i = 0;

    if (value == 0)
    {
        LCD_Data('0');
        return;
    }

    while (value > 0)
    {
        buffer[i++] = (char)('0' + (value % 10));
        value /= 10;
    }

    while (i)
        LCD_Data((uint8_t)buffer[--i]);
}


/* =========================================================
   HARDWARE UART: ATmega32 <-> BLUETOOTH MODULE
   ========================================================= */

/*
   ATmega32 hardware USART pins:
     PD0 = RXD
     PD1 = TXD

   Final UART protocol:

   ATmega -> Bluetooth Module:
     BKASH_START:<requestedPrice>
     BKASH_CANCEL

   Bluetooth Module -> ATmega:
     BKASH_PAID:<actualPaidAmount>
     BKASH_FAIL

   The Bluetooth Module reports the ACTUAL bKash amount received.
   ATmega32 remains the central controller and decides:

     paid < price  -> no dispense, RFID refund full paid amount
     paid = price  -> dispense normally
     paid > price  -> dispense, RFID refund the change

   If dispensing fails after a sufficient payment, the full amount paid
   is offered back as RFID credit.

   Every message ends with '\n'.
*/

void UART_Init(void)
{
    uint16_t ubrr = (uint16_t)UART_UBRR_VALUE;

    UBRRH = (uint8_t)(ubrr >> 8);
    UBRRL = (uint8_t)(ubrr & 0xFF);

    /*
       Normal speed, 8 data bits, no parity, 1 stop bit.
    */
    UCSRA = 0x00;
    UCSRB = (1 << RXEN) | (1 << TXEN);

    /*
       On ATmega32, URSEL must be 1 when writing UCSRC.
    */
    UCSRC = (1 << URSEL) | (1 << UCSZ1) | (1 << UCSZ0);
}


void UART_SendChar(char c)
{
    while (!(UCSRA & (1 << UDRE)))
    {
        /* wait */
    }

    UDR = c;
}


void UART_SendString(const char *s)
{
    while (*s)
    {
        UART_SendChar(*s);
        s++;
    }
}


void UART_SendNumber(uint16_t value)
{
    char digits[6];
    uint8_t count = 0;

    if (value == 0)
    {
        UART_SendChar('0');
        return;
    }

    while (value > 0 && count < sizeof(digits))
    {
        digits[count++] = (char)('0' + (value % 10));
        value /= 10;
    }

    while (count > 0)
    {
        UART_SendChar(digits[--count]);
    }
}


bool UART_RxAvailable(void)
{
    return (UCSRA & (1 << RXC)) != 0;
}


char UART_ReadChar(void)
{
    while (!UART_RxAvailable())
    {
        /* wait */
    }

    return (char)UDR;
}


void UART_FlushRx(void)
{
    while (UART_RxAvailable())
    {
        volatile uint8_t dummy = UDR;
        (void)dummy;
    }
}


/*
   Read one newline-terminated ASCII line.

   Returns true if '\n' arrived before timeout.
   '\r' is ignored so CRLF also works.

   timeoutMs is uint32_t so long future waits remain possible.
*/
bool UART_ReadLine(
    char *buffer,
    uint8_t bufferSize,
    uint32_t timeoutMs)
{
    uint8_t index = 0;
    uint32_t elapsed = 0;

    if (bufferSize == 0)
        return false;

    while (elapsed < timeoutMs)
    {
        if (UART_RxAvailable())
        {
            char c = (char)UDR;

            if (c == '\n')
            {
                buffer[index] = '\0';
                return true;
            }

            if (c != '\r')
            {
                if (index < (uint8_t)(bufferSize - 1))
                {
                    buffer[index++] = c;
                }
            }
        }
        else
        {
            delay_ms(1);
            elapsed++;
        }
    }

    buffer[index] = '\0';
    return false;
}


bool StringEquals(const char *a, const char *b)
{
    while (*a && *b)
    {
        if (*a != *b)
            return false;

        a++;
        b++;
    }

    return (*a == '\0' && *b == '\0');
}


/*
   Parse BKASH_PAID:<actualAmount>.

   The Bluetooth Module forwards the actual amount received.
   The ATmega32 decides underpayment / exact / overpayment behavior.
*/
bool ParseBkashPaidAmount(const char *line, uint16_t *paidAmount)
{
    const char prefix[] = "BKASH_PAID:";
    uint8_t i = 0;
    uint16_t value = 0;
    bool hasDigit = false;

    while (prefix[i] != '\0')
    {
        if (line[i] != prefix[i])
            return false;
        i++;
    }

    while (line[i] != '\0')
    {
        char c = line[i];
        if (c < '0' || c > '9')
            return false;
        hasDigit = true;
        if (value > 6553U)
            return false;
        value = (uint16_t)(value * 10U + (uint16_t)(c - '0'));
        i++;
    }

    if (!hasDigit || value == 0)
        return false;

    *paidAmount = value;
    return true;
}


/*
   Start one bKash transaction through the Bluetooth Module and wait
   for the actual amount received from the verified phone notification.
*/
uint8_t ProcessBkashViaBluetoothModule(uint16_t requestedPrice, uint16_t *paidAmount)
{
    char response[32];

    UART_FlushRx();

    UART_SendString("BKASH_START:");
    UART_SendNumber(requestedPrice);
    UART_SendChar('\n');

    LCD_Clear();
    LCD_Print("bKash WAITING");
    LCD_SetCursor(0, 1);
    LCD_Print("2 min to pay");

    if (!UART_ReadLine(response, sizeof(response), BKASH_ESP_TIMEOUT_MS))
    {
        UART_SendString("BKASH_CANCEL\n");
        return BKASH_PAY_TIMEOUT;
    }

    if (ParseBkashPaidAmount(response, paidAmount))
        return BKASH_PAY_OK;

    if (StringEquals(response, "BKASH_FAIL"))
        return BKASH_PAY_FAIL;

    return BKASH_PAY_BAD_RESPONSE;
}


/* =========================================================
   SPI
   ========================================================= */

void SPI_Init(void)
{
    /* PB4 = SS, PB5 = MOSI, PB6 = MISO, PB7 = SCK */
    DDRB |= (1 << PB4) | (1 << PB5) | (1 << PB7);
    DDRB &= ~(1 << PB6);

    PORTB |= (1 << PB4);

    /* SPI master, Mode 0, F_CPU / 16 = 1 MHz */
    SPCR = (1 << SPE) | (1 << MSTR) | (1 << SPR0);
    SPSR = 0;
}

uint8_t SPI_Transfer(uint8_t data)
{
    SPDR = data;
    while (!(SPSR & (1 << SPIF)));
    return SPDR;
}


/* =========================================================
   RC522 REGISTER ACCESS
   ========================================================= */

void RC522_Write(uint8_t reg, uint8_t value)
{
    PORTB &= ~(1 << RFID_SS);
    SPI_Transfer((reg << 1) & 0x7E);
    SPI_Transfer(value);
    PORTB |= (1 << RFID_SS);
}

uint8_t RC522_Read(uint8_t reg)
{
    uint8_t value;
    PORTB &= ~(1 << RFID_SS);
    SPI_Transfer(((reg << 1) & 0x7E) | 0x80);
    value = SPI_Transfer(0x00);
    PORTB |= (1 << RFID_SS);
    return value;
}

void RC522_SetMask(uint8_t reg, uint8_t mask)
{
    RC522_Write(reg, RC522_Read(reg) | mask);
}

void RC522_ClearMask(uint8_t reg, uint8_t mask)
{
    RC522_Write(reg, RC522_Read(reg) & (uint8_t)~mask);
}

void RC522_AntennaOn(void)
{
    if ((RC522_Read(TxControlReg) & 0x03) != 0x03)
    {
        RC522_SetMask(TxControlReg, 0x03);
    }
}


/* =========================================================
   CRC
   ========================================================= */

uint8_t RC522_CRC(uint8_t *data, uint8_t length, uint8_t *result)
{
    uint16_t timeout = 5000;
    uint8_t i;

    RC522_Write(CommandReg, PCD_Idle);
    
    /* FIX: Clear CRCIRq bit in DivIrqReg before starting calculation */
    RC522_Write(DivIrqReg, 0x04);

    RC522_SetMask(FIFOLevelReg, 0x80);

    for (i = 0; i < length; i++)
    {
        RC522_Write(FIFODataReg, data[i]);
    }

    RC522_Write(CommandReg, PCD_CalcCRC);

    while (timeout--)
    {
        if (RC522_Read(DivIrqReg) & 0x04)
        {
            RC522_Write(CommandReg, PCD_Idle);
            result[0] = RC522_Read(CRCResultRegL);
            result[1] = RC522_Read(CRCResultRegH);
            return STATUS_OK;
        }

        _delay_us(100);
    }

    RC522_Write(CommandReg, PCD_Idle);
    return STATUS_TIMEOUT;
}


/* =========================================================
   TRANSCEIVE
   ========================================================= */

uint8_t RC522_Transceive(
    uint8_t *sendData,
    uint8_t sendLength,
    uint8_t *receiveData,
    uint8_t *receiveLength,
    uint8_t txLastBits,
    uint8_t *rxLastBits)
{
    uint8_t irq;
    uint8_t error;
    uint8_t n;
    uint8_t i;

    uint16_t timeout = 20000;

    *rxLastBits = 0;

    RC522_Write(CommandReg, PCD_Idle);
    RC522_Write(ComIrqReg, 0x7F);
    RC522_SetMask(FIFOLevelReg, 0x80);

    for (i = 0; i < sendLength; i++)
    {
        RC522_Write(FIFODataReg, sendData[i]);
    }

    RC522_Write(BitFramingReg, txLastBits & 0x07);
    RC522_Write(CommandReg, PCD_Transceive);
    RC522_SetMask(BitFramingReg, 0x80);

    while (timeout--)
    {
        irq = RC522_Read(ComIrqReg);

        if (irq & 0x30)
            break;

        if (irq & 0x01)
        {
            RC522_ClearMask(BitFramingReg, 0x80);
            return STATUS_TIMEOUT;
        }

        _delay_us(100);
    }

    RC522_ClearMask(BitFramingReg, 0x80);

    if (!(irq & 0x30))
        return STATUS_TIMEOUT;

    error = RC522_Read(ErrorReg);

    /* BufferOvfl, ParityErr, ProtocolErr */
    if (error & 0x13)
        return STATUS_ERROR;

    n = RC522_Read(FIFOLevelReg);

    /* The caller passes the available receive-buffer size in *receiveLength. */
    if (n > *receiveLength)
        return STATUS_NO_ROOM;

    *receiveLength = n;
    *rxLastBits = RC522_Read(ControlReg) & 0x07;

    for (i = 0; i < n; i++)
    {
        receiveData[i] = RC522_Read(FIFODataReg);
    }

    if (error & 0x08)       /* CollErr */
        return STATUS_COLLISION;

    return STATUS_OK;
}


/* =========================================================
   RC522 INIT
   ========================================================= */

uint8_t RC522_Init(void)
{
    uint8_t version;

    DDRD |= (1 << RFID_RST);

    /* Hardware reset */
    PORTD &= ~(1 << RFID_RST);
    delay_ms(50);
    PORTD |= (1 << RFID_RST);
    delay_ms(50);

    /* Software reset */
    RC522_Write(CommandReg, PCD_SoftReset);
    delay_ms(50);

    for (uint8_t i = 0; i < 3; i++)
    {
        if (!(RC522_Read(CommandReg) & (1 << 4)))
            break;
        delay_ms(50);
    }

    version = RC522_Read(VersionReg);

    if (version == 0x00 || version == 0xFF)
        return STATUS_ERROR;

    RC522_Write(TxModeReg, 0x00);
    RC522_Write(RxModeReg, 0x00);
    RC522_Write(ModWidthReg, 0x26);

    RC522_Write(TModeReg, 0x80);
    RC522_Write(TPrescalerReg, 0xA9);
    RC522_Write(TReloadRegH, 0x03);
    RC522_Write(TReloadRegL, 0xE8);

    RC522_Write(TxASKReg, 0x40);
    RC522_Write(ModeReg, 0x3D);

    /*
       Use the datasheet reset/default receiver gain:
       RFCfgReg = 0x48 -> RxGain[2:0] = 100 -> 33 dB.
       Do not force maximum 48 dB gain for a card resting very close
       to the antenna.
    */
    RC522_Write(RFCfgReg, 0x48);

    RC522_Write(CommandReg, PCD_Idle);
    RC522_Write(ComIrqReg, 0x7F);
    RC522_Write(FIFOLevelReg, 0x80);
    RC522_Write(BitFramingReg, 0x00);
    RC522_Write(CollReg, 0x80);

    RC522_AntennaOn();

    /* Give the RF field/card a short settling interval. */
    delay_ms(5);

    return STATUS_OK;
}

void RC522_PrepareNewCard(void)
{
    MIFARE_StopCrypto1();
    RC522_Write(CommandReg, PCD_Idle);
    RC522_Write(ComIrqReg, 0x7F);
    RC522_Write(FIFOLevelReg, 0x80);
    RC522_Write(BitFramingReg, 0x00);
    RC522_Write(CollReg, 0x80);
    RC522_AntennaOn();
}


/* =========================================================
   REQUEST
   ========================================================= */

uint8_t RFID_Request(void)
{
    uint8_t command = PICC_REQA;
    uint8_t buffer[4];
    uint8_t length = sizeof(buffer);
    uint8_t rxLastBits;

    RC522_ClearMask(CollReg, 0x80);

    if (RC522_Transceive(
            &command, 1,
            buffer, &length,
            7, &rxLastBits) != STATUS_OK)
    {
        return STATUS_ERROR;
    }

    if (length != 2 || rxLastBits != 0)
        return STATUS_ERROR;

    return STATUS_OK;
}

/* =========================================================
   WAKEUP
   ========================================================= */

uint8_t RFID_Wakeup(void)
{
    uint8_t command = PICC_WUPA;
    uint8_t buffer[4];
    uint8_t length = sizeof(buffer);
    uint8_t rxLastBits;

    RC522_ClearMask(CollReg, 0x80);

    if (RC522_Transceive(
            &command, 1,
            buffer, &length,
            7, &rxLastBits) != STATUS_OK)
    {
        return STATUS_ERROR;
    }

    if (length != 2 || rxLastBits != 0)
        return STATUS_ERROR;

    return STATUS_OK;
}


/* =========================================================
   READ UID
   ========================================================= */

uint8_t RFID_ReadUID(void)
{
    uint8_t command[2];
    uint8_t buffer[18];
    uint8_t length;
    uint8_t rxLastBits;
    uint8_t selectCommand[9];
    uint8_t crc[2];
    uint8_t i;

    command[0] = PICC_ANTICOLL;
    command[1] = 0x20;
    length = sizeof(buffer);

    RC522_Write(CollReg, 0x80);
    RC522_Write(BitFramingReg, 0x00);

    if (RC522_Transceive(
            command, 2,
            buffer, &length,
            0, &rxLastBits) != STATUS_OK)
    {
        return STATUS_ERROR;
    }

    if (length != 5 || rxLastBits != 0)
        return STATUS_ERROR;

    if ((buffer[0] ^ buffer[1] ^ buffer[2] ^ buffer[3]) != buffer[4])
    {
        return STATUS_ERROR;
    }

    for (i = 0; i < 4; i++)
        uid[i] = buffer[i];

    selectCommand[0] = PICC_SELECT;
    selectCommand[1] = 0x70;

    for (i = 0; i < 5; i++)
    {
        selectCommand[i + 2] = buffer[i];
    }

    if (RC522_CRC(selectCommand, 7, crc) != STATUS_OK)
    {
        return STATUS_ERROR;
    }

    selectCommand[7] = crc[0];
    selectCommand[8] = crc[1];

    length = sizeof(buffer);

    if (RC522_Transceive(
            selectCommand, 9,
            buffer, &length,
            0, &rxLastBits) != STATUS_OK)
    {
        return STATUS_ERROR;
    }

    /* SELECT response = SAK + CRC_A. */
    if (length != 3 || rxLastBits != 0)
        return STATUS_ERROR;

    {
        uint8_t sakCRC[2];

        if (RC522_CRC(buffer, 1, sakCRC) != STATUS_OK)
            return STATUS_ERROR;

        if (buffer[1] != sakCRC[0] || buffer[2] != sakCRC[1])
            return STATUS_ERROR;
    }

    /* This simple project supports 4-byte UIDs only.
       SAK cascade bit set means another cascade level is required. */
    if (buffer[0] & 0x04)
        return STATUS_ERROR;

    return STATUS_OK;
}


/* =========================================================
   AUTHENTICATE
   ========================================================= */

uint8_t MIFARE_Authenticate(uint8_t block)
{
    uint8_t command[12];
    uint8_t irq;
    uint8_t error;
    uint8_t i;
    uint16_t timeout = 20000;

    command[0] = PICC_AUTH_A;
    command[1] = block;

    for (i = 0; i < 6; i++)
    {
        command[i + 2] = defaultKey[i];
    }

    for (i = 0; i < 4; i++)
    {
        command[i + 8] = uid[i];
    }

    RC522_ClearMask(Status2Reg, 0x08);
    RC522_Write(CommandReg, PCD_Idle);
    RC522_Write(ComIrqReg, 0x7F);
    RC522_SetMask(FIFOLevelReg, 0x80);

    for (i = 0; i < 12; i++)
    {
        RC522_Write(FIFODataReg, command[i]);
    }

    RC522_Write(CommandReg, PCD_MFAuthent);

    while (timeout--)
    {
        irq = RC522_Read(ComIrqReg);

        if (irq & 0x10)
            break;

        if (irq & 0x01)
            return STATUS_TIMEOUT;

        _delay_us(100);
    }

    if (!(irq & 0x10))
        return STATUS_TIMEOUT;

    error = RC522_Read(ErrorReg);

    if (error & 0x13)
        return STATUS_ERROR;

    if (!(RC522_Read(Status2Reg) & 0x08))
    {
        return STATUS_ERROR;
    }

    return STATUS_OK;
}


/* =========================================================
   MIFARE ACK
   ========================================================= */

uint8_t MIFARE_CheckACK(uint8_t *buffer, uint8_t length, uint8_t rxLastBits)
{
    if (length != 1)
        return STATUS_ERROR;

    if (rxLastBits != 4)
        return STATUS_ERROR;

    if ((buffer[0] & 0x0F) != 0x0A)
        return STATUS_ERROR;

    return STATUS_OK;
}


/* =========================================================
   READ BLOCK
   ========================================================= */

uint8_t MIFARE_Read(uint8_t block, uint8_t *data)
{
    uint8_t command[4];
    uint8_t crc[2];
    uint8_t buffer[18];
    uint8_t length;
    uint8_t rxLastBits;
    uint8_t i;

    command[0] = PICC_READ;
    command[1] = block;

    if (RC522_CRC(command, 2, crc) != STATUS_OK)
    {
        return STATUS_ERROR;
    }

    command[2] = crc[0];
    command[3] = crc[1];

    length = sizeof(buffer);

    if (RC522_Transceive(
            command, 4,
            buffer, &length,
            0, &rxLastBits) != STATUS_OK)
    {
        return STATUS_ERROR;
    }

    if (length != 18 || rxLastBits != 0)
        return STATUS_ERROR;

    {
        uint8_t calcCRC[2];

        if (RC522_CRC(buffer, 16, calcCRC) != STATUS_OK)
        {
            return STATUS_ERROR;
        }

        if (buffer[16] != calcCRC[0] || buffer[17] != calcCRC[1])
        {
            return STATUS_ERROR;
        }
    }

    for (i = 0; i < 16; i++)
        data[i] = buffer[i];

    return STATUS_OK;
}


/* =========================================================
   WRITE BLOCK
   ========================================================= */

uint8_t MIFARE_Write(uint8_t block, uint8_t *data)
{
    uint8_t command[4];
    uint8_t packet[18];
    uint8_t crc[2];
    uint8_t buffer[4];
    uint8_t length;
    uint8_t rxLastBits;
    uint8_t i;

    /* ---------------- WRITE STAGE 1 ----------------
       A0 + block address + CRC_A -> expect 4-bit ACK
    */
    command[0] = PICC_WRITE;
    command[1] = block;

    if (RC522_CRC(command, 2, crc) != STATUS_OK)
        return PAY_ERR_W1_CRC;

    command[2] = crc[0];
    command[3] = crc[1];

    length = sizeof(buffer);

    if (RC522_Transceive(
            command, 4,
            buffer, &length,
            0, &rxLastBits) != STATUS_OK)
    {
        return PAY_ERR_W1_TX;
    }

    if (MIFARE_CheckACK(buffer, length, rxLastBits) != STATUS_OK)
        return PAY_ERR_W1_ACK;

    /* ---------------- WRITE STAGE 2 ----------------
       16 data bytes + CRC_A -> expect final 4-bit ACK
    */
    for (i = 0; i < 16; i++)
        packet[i] = data[i];

    if (RC522_CRC(packet, 16, crc) != STATUS_OK)
        return PAY_ERR_W2_CRC;

    packet[16] = crc[0];
    packet[17] = crc[1];

    length = sizeof(buffer);

    if (RC522_Transceive(
            packet, 18,
            buffer, &length,
            0, &rxLastBits) != STATUS_OK)
    {
        return PAY_ERR_W2_TX;
    }

    if (MIFARE_CheckACK(buffer, length, rxLastBits) != STATUS_OK)
        return PAY_ERR_W2_ACK;

    return STATUS_OK;
}


/* =========================================================
   STOP CRYPTO1
   ========================================================= */

void MIFARE_StopCrypto1(void)
{
    RC522_ClearMask(Status2Reg, 0x08);
}


/* =========================================================
   HALT
   ========================================================= */

void RFID_Halt(void)
{
    uint8_t command[4];
    uint8_t crc[2];
    uint8_t buffer[4];
    uint8_t length;
    uint8_t rxLastBits;

    command[0] = PICC_HALT;
    command[1] = 0x00;

    if (RC522_CRC(command, 2, crc) != STATUS_OK)
    {
        MIFARE_StopCrypto1();
        return;
    }

    command[2] = crc[0];
    command[3] = crc[1];

    length = sizeof(buffer);

    RC522_Transceive(command, 4, buffer, &length, 0, &rxLastBits);
    MIFARE_StopCrypto1();
}


/* =========================================================
   READ BALANCE
   ========================================================= */

uint8_t readBalance(uint16_t *balance)
{
    uint8_t data[16];
    uint8_t i;
    if (MIFARE_Authenticate(BALANCE_BLOCK) != STATUS_OK)
    {
        RFID_Halt();
        return STATUS_ERROR;
    }

    if (MIFARE_Read(BALANCE_BLOCK, data) != STATUS_OK)
    {
        RFID_Halt();
        return STATUS_ERROR;
    }

    /*
       Save the COMPLETE block while this read is known to have succeeded.
       The payment step will modify only bytes 2 and 3.
    */
    for (i = 0; i < 16; i++)
    {
        cachedBalanceBlock[i] = data[i];
    }
    if (data[0] != 0x42 || data[1] != 0x4C)
    {
        *balance = 0;

        /*
           Keep the current card session alive until main() handles the
           low-balance/uninitialized-card path.
        */
        return STATUS_OK;
    }

    *balance =
        ((uint16_t)data[2] << 8) |
        (uint16_t)data[3];

    /*
       IMPORTANT:
       Do not HALT or stop Crypto1 here.
       The same card/session remains active while waiting for BUY.
    */
    return STATUS_OK;
}


/* =========================================================
   PAYMENT / WRITE BALANCE
   ========================================================= */

uint8_t processPayment(uint16_t price, uint16_t *newBalance)
{
    uint8_t data[16];
    uint8_t verifyData[16];
    uint8_t i;
    uint16_t currentBalance;
    uint8_t writeStatus;

    /*
       main() calls processPayment() only after readBalance() succeeded.
       Therefore cachedBalanceBlock[] already contains a valid 16-byte
       copy. No separate one-byte "valid" flag is needed.
    */

    for (i = 0; i < 16; i++)
    {
        data[i] = cachedBalanceBlock[i];
    }

    if (data[0] != 0x42 || data[1] != 0x4C)
    {
        RFID_Halt();
        return PAY_ERR_FORMAT;
    }

    currentBalance =
        ((uint16_t)data[2] << 8) |
        (uint16_t)data[3];

    if (currentBalance < price)
    {
        RFID_Halt();
        return PAY_ERR_LOW_BAL;
    }

    *newBalance = currentBalance - price;

    /*
       Preserve every byte except the two balance bytes.
    */
    data[2] = (uint8_t)((*newBalance >> 8) & 0xFF);
    data[3] = (uint8_t)(*newBalance & 0xFF);

    /*
       Because the same Crypto1 session is still active, removing or
       replacing the card before BUY should make this encrypted write
       fail rather than writing to a different card.

       Give the RF interface a very short quiet interval before the
       two-stage EEPROM write.
    */
    delay_ms(5);
    writeStatus = MIFARE_Write(BALANCE_BLOCK, data);

    /*
       If the write routine reports an RF/ACK failure, try a read-back.
       The EEPROM may have been written even if the final ACK was missed.
    */
    if (writeStatus != STATUS_OK)
    {
        if (MIFARE_Read(BALANCE_BLOCK, verifyData) == STATUS_OK)
        {
            if (verifyData[0] == 0x42 &&
                verifyData[1] == 0x4C &&
                verifyData[2] == data[2] &&
                verifyData[3] == data[3])
            {
                RFID_Halt();
                return STATUS_OK;
            }
        }
        RFID_Halt();
        return writeStatus;
    }

    /*
       Verify the successful write before reporting PAYMENT SUCCESS.
    */
    if (MIFARE_Read(BALANCE_BLOCK, verifyData) != STATUS_OK)
    {
        RFID_Halt();
        return PAY_ERR_VERIFY;
    }

    if (verifyData[0] != 0x42 ||
        verifyData[1] != 0x4C ||
        verifyData[2] != data[2] ||
        verifyData[3] != data[3])
    {
        RFID_Halt();
        return PAY_ERR_VERIFY;
    }
    RFID_Halt();
    return STATUS_OK;
}


/* =========================================================
   SLOT SELECTION / PURCHASE CONFIRMATION
   ========================================================= */

uint16_t GetSlotPrice(uint8_t slot)
{
    return (slot == SLOT_2) ? SLOT2_PRICE : SLOT1_PRICE;
}

uint8_t GetSlotTouchPin(uint8_t slot)
{
    return (slot == SLOT_2) ? SLOT2_TOUCH_PIN : SLOT1_TOUCH_PIN;
}

void showSlotSelection(void)
{
    LCD_Clear();
    LCD_SetCursor(0, 0);
    LCD_Print("SELECT PRODUCT");
    LCD_SetCursor(0, 1);
    LCD_Print("S1:50  S2:25");
}

uint8_t waitForSlotSelection(void)
{
    while (1)
    {
        bool s1 = (PINA & (1 << SLOT1_TOUCH_PIN)) != 0;
        bool s2 = (PINA & (1 << SLOT2_TOUCH_PIN)) != 0;

        if (s1 && !s2)
        {
            delay_ms(80);
            if ((PINA & (1 << SLOT1_TOUCH_PIN)) && !(PINA & (1 << SLOT2_TOUCH_PIN)))
            {
                while (PINA & (1 << SLOT1_TOUCH_PIN)) delay_ms(5);
                return SLOT_1;
            }
        }

        if (s2 && !s1)
        {
            delay_ms(80);
            if ((PINA & (1 << SLOT2_TOUCH_PIN)) && !(PINA & (1 << SLOT1_TOUCH_PIN)))
            {
                while (PINA & (1 << SLOT2_TOUCH_PIN)) delay_ms(5);
                return SLOT_2;
            }
        }
        delay_ms(10);
    }
}

bool waitForPurchaseTouch(uint8_t slot)
{
    uint16_t elapsed = 0;
    uint8_t pin = GetSlotTouchPin(slot);

    while (elapsed < 30000)
    {
        if (PINA & (1 << pin))
        {
            delay_ms(80);
            if (PINA & (1 << pin))
            {
                while (PINA & (1 << pin)) delay_ms(5);
                return true;
            }
        }
        delay_ms(10);
        elapsed += 10;
    }
    return false;
}



/* =========================================================
   PAYMENT METHOD BASE
   ========================================================= */

/*
   After product selection, payment method is selected explicitly:

     PA2 -> RFID
     PA3 -> bKash

   No RFID card scanning begins until the RFID selector is touched.
*/


void showPaymentChoice(uint8_t slot, uint16_t price)
{
    LCD_Clear();

    if (slot == SLOT_1)
        LCD_Print("S1 ");
    else
        LCD_Print("S2 ");

    LCD_PrintNumber(price);
    LCD_Print(" Tk");

    LCD_SetCursor(0, 1);
    LCD_Print("RFID / bKash");
}


/*
   Wait for exactly one payment-method touch.

   If both sensors are active simultaneously, ignore that ambiguous state.
*/
uint8_t waitForPaymentSelection(void)
{
    while (1)
    {
        bool rfidPressed  = (PINA & (1 << RFID_TOUCH_PIN)) != 0;
        bool bkashPressed = (PINA & (1 << BKASH_TOUCH_PIN)) != 0;

        if (rfidPressed && !bkashPressed)
        {
            delay_ms(80);

            if ((PINA & (1 << RFID_TOUCH_PIN)) &&
                !(PINA & (1 << BKASH_TOUCH_PIN)))
            {
                while (PINA & (1 << RFID_TOUCH_PIN))
                    delay_ms(5);

                return PAYMENT_RFID;
            }
        }

        if (bkashPressed && !rfidPressed)
        {
            delay_ms(80);

            if ((PINA & (1 << BKASH_TOUCH_PIN)) &&
                !(PINA & (1 << RFID_TOUCH_PIN)))
            {
                while (PINA & (1 << BKASH_TOUCH_PIN))
                    delay_ms(5);

                return PAYMENT_BKASH;
            }
        }

        delay_ms(10);
    }
}




/* =========================================================
   RFID PAYMENT CARD WAIT WITH TIMEOUT
   ========================================================= */

/*
   After the user explicitly selects RFID payment, wait up to
   RFID_PAYMENT_TIMEOUT_MS for a card to appear.

   This mirrors the 2-minute bKash payment window.

   The later "Touch S1/S2 to BUY" confirmation has its own
   separate 30-second timeout.
*/
bool WaitForRFIDCardWithTimeout(uint32_t timeoutMs)
{
    uint32_t elapsed = 0;

    while (elapsed < timeoutMs)
    {
        if (RFID_Request() == STATUS_OK)
        {
            return true;
        }

        /*
           Preserve the proven idle-motor behavior while waiting.
        */
        Disconnect_All_Motors();

        delay_ms(10);
        elapsed += 10;
    }

    return false;
}


/* =========================================================
   bKash DISPENSE FAILURE REFUND -> RFID CREDIT
   ========================================================= */

/*
   This helper handles bKash RFID-credit refunds and change.

   Intended use:
     verified bKash payment
       -> dispensing timeout
       -> offer RFID credit for BKASH_REFUND_CARD_TIMEOUT_MS
       -> customer may tap ANY valid vending RFID card
       -> add exactly the failed product's price as stored-value credit

   If no RFID card is presented before the timeout:
     return BKASH_REFUND_TIMEOUT
     and let the future higher-level UI handle the unclaimed refund.

   This is intentionally different from the normal RFID-payment refund:
   there is no original payer RFID UID in a bKash transaction.
*/
uint8_t BkashRefundToRFIDWithTimeout(
    uint16_t amount,
    uint16_t *creditedBalance)
{
    uint32_t elapsed = 0;
    uint8_t data[16];
    uint8_t verifyData[16];
    uint8_t i;
    uint8_t writeStatus;
    uint16_t currentBalance;
    uint16_t targetBalance;

    if (RC522_Init() != STATUS_OK)
        return BKASH_REFUND_ERROR;

    LCD_Clear();
    LCD_Print("REFUND: RFID");
    LCD_SetCursor(0, 1);
    LCD_Print("Tap card 15 sec");

    while (elapsed < BKASH_REFUND_CARD_TIMEOUT_MS)
    {
        if (RFID_Request() == STATUS_OK)
        {
            if (RFID_ReadUID() != STATUS_OK)
            {
                MIFARE_StopCrypto1();
                RC522_PrepareNewCard();
                delay_ms(100);
                elapsed += 100;
                continue;
            }

            /*
               Reuse the proven balance-read path.
               It authenticates block 4 and fills cachedBalanceBlock[].
            */
            if (readBalance(&currentBalance) != STATUS_OK)
            {
                RFID_Halt();
                RC522_PrepareNewCard();
                delay_ms(200);
                elapsed += 200;
                continue;
            }

            /*
               Only an already initialized vending RFID card is accepted.
            */
            if (cachedBalanceBlock[0] != 0x42 ||
                cachedBalanceBlock[1] != 0x4C)
            {
                RFID_Halt();

                LCD_Clear();
                LCD_Print("INVALID RFID");
                LCD_SetCursor(0, 1);
                LCD_Print("Use vend card");

                delay_ms(700);

                if (RC522_Init() != STATUS_OK)
                    return BKASH_REFUND_ERROR;

                elapsed += 700;
                continue;
            }

            /*
               uint16_t overflow protection.
            */
            if (currentBalance > (uint16_t)(65535U - amount))
            {
                RFID_Halt();
                return BKASH_REFUND_ERROR;
            }

            targetBalance = currentBalance + amount;

            for (i = 0; i < 16; i++)
                data[i] = cachedBalanceBlock[i];

            data[2] = (uint8_t)((targetBalance >> 8) & 0xFF);
            data[3] = (uint8_t)(targetBalance & 0xFF);

            LCD_Clear();
            LCD_Print("REFUNDING...");
            LCD_SetCursor(0, 1);
            LCD_Print("Keep card here");

            delay_ms(5);
            writeStatus = MIFARE_Write(BALANCE_BLOCK, data);

            /*
               Same robust rule as payment:
               if an ACK is lost, read back before deciding the write failed.
            */
            if (writeStatus != STATUS_OK)
            {
                if (MIFARE_Read(BALANCE_BLOCK, verifyData) == STATUS_OK)
                {
                    if (verifyData[0] == 0x42 &&
                        verifyData[1] == 0x4C &&
                        verifyData[2] == data[2] &&
                        verifyData[3] == data[3])
                    {
                        *creditedBalance = targetBalance;
                        RFID_Halt();
                        return BKASH_REFUND_OK;
                    }
                }

                RFID_Halt();
                return BKASH_REFUND_ERROR;
            }

            if (MIFARE_Read(BALANCE_BLOCK, verifyData) != STATUS_OK)
            {
                RFID_Halt();
                return BKASH_REFUND_ERROR;
            }

            if (verifyData[0] != 0x42 ||
                verifyData[1] != 0x4C ||
                verifyData[2] != data[2] ||
                verifyData[3] != data[3])
            {
                RFID_Halt();
                return BKASH_REFUND_ERROR;
            }

            *creditedBalance = targetBalance;
            RFID_Halt();
            return BKASH_REFUND_OK;
        }

        delay_ms(50);
        elapsed += 50;
    }

    return BKASH_REFUND_TIMEOUT;
}



/* =========================================================
   SERVO / DISPENSER
   ========================================================= */

/*
   IMPORTANT:
   Continuous-rotation servos can have different neutral/STOP pulse widths.

   Therefore, while the machine is idle, BOTH Timer1 compare outputs are
   disconnected completely. No continuous servo PWM is sent until a
   verified payment starts dispensing a selected slot.
*/

void Disconnect_All_Motors(void)
{
    /* Disconnect both OC1A and OC1B from Timer1. */
    TCCR1A &= (uint8_t)~(
        (1 << COM1A1) |
        (1 << COM1A0) |
        (1 << COM1B1) |
        (1 << COM1B0)
    );

    /* Drive the now-normal GPIO pins LOW. */
    PORTD &= ~(
        (1 << SLOT1_SERVO_PIN) |
        (1 << SLOT2_SERVO_PIN)
    );
}


void Start_Selected_Motor(uint8_t slot)
{
    /*
       Ensure the unselected motor receives no PWM at all.
    */
    Disconnect_All_Motors();

    if (slot == SLOT_2)
    {
        OCR1B = SLOT2_SERVO_RUN;
        TCCR1A |= (1 << COM1B1);
    }
    else
    {
        OCR1A = SLOT1_SERVO_RUN;
        TCCR1A |= (1 << COM1A1);
    }
}


void Stop_Selected_Motor(uint8_t slot)
{
    /*
       Separate stop values are retained for calibration.
       The caller disconnects PWM after this brief STOP command.
    */
    if (slot == SLOT_2)
        OCR1B = SLOT2_SERVO_STOP;
    else
        OCR1A = SLOT1_SERVO_STOP;
}


/*
   Timer1 Fast PWM, TOP = ICR1.

   F_CPU = 16 MHz
   prescaler = 8
   timer clock = 2 MHz

   ICR1 = 39999 -> 20 ms -> 50 Hz.

   OC1A / PD5 = Slot 1 motor
   OC1B / PD4 = Slot 2 motor

   PWM outputs are enabled only while a motor is actually dispensing.
*/
void Servo_PWM_Init(void)
{
    DDRD |= (1 << SLOT1_SERVO_PIN) | (1 << SLOT2_SERVO_PIN);

    /*
       Fast PWM mode 14.
       Do NOT connect OC1A/OC1B here.
    */
    TCCR1A = (1 << WGM11);

    TCCR1B =
        (1 << WGM13) |
        (1 << WGM12) |
        (1 << CS11);

    ICR1 = 39999;

    OCR1A = SLOT1_SERVO_STOP;
    OCR1B = SLOT2_SERVO_STOP;

    Disconnect_All_Motors();

    TIMSK &= ~(1 << TOIE1);
}


/*
   One Timer1 overflow every 20 ms.
   300 overflows = 6000 ms.
*/
ISR(TIMER1_OVF_vect)
{
    if (dispenseTicks < DISPENSE_TIMEOUT_TICKS)
        dispenseTicks++;

    if (dispenseTicks >= DISPENSE_TIMEOUT_TICKS)
    {
        /*
           Safety cutoff: remove PWM from BOTH motors immediately.
        */
        Disconnect_All_Motors();
        dispenseTimedOut = 1;
    }
}



/* =========================================================
   HC-SR04 ULTRASONIC
   ========================================================= */

void Ultrasonic_Init(void)
{
    DDRA |= (1 << SONAR_TRIG);
    DDRA &= ~(1 << SONAR_ECHO);

    PORTA &= ~(1 << SONAR_TRIG);
}


uint16_t Read_Distance(void)
{
    uint16_t count = 0;

    /* 10 us trigger pulse. */
    PORTA |= (1 << SONAR_TRIG);
    _delay_us(10);
    PORTA &= ~(1 << SONAR_TRIG);

    /*
       Wait for ECHO to go HIGH.
       If no echo starts, return a large distance.
    */
    while (!(PINA & (1 << SONAR_ECHO)))
    {
        _delay_us(1);
        count++;

        if (count > 4000)
            return 400;
    }

    count = 0;

    /*
       Measure HIGH pulse width in approximately microseconds.
    */
    while (PINA & (1 << SONAR_ECHO))
    {
        _delay_us(1);
        count++;

        if (count > 30000)
            break;
    }

    return count / 58;
}


/* =========================================================
   DISPENSE ONE PRODUCT
   ========================================================= */

/*
   Called ONLY after RFID payment has succeeded.

   Motor stops when either:
     1. HC-SR04 detects an object/drop closer than DETECT_DISTANCE, OR
     2. six seconds have elapsed.

   Return:
     DISPENSE_OK      -> sonar detected the product
     DISPENSE_TIMEOUT -> no product detected within six seconds
*/
uint8_t Dispense_Product(uint8_t slot)
{
    uint16_t distance;

    /*
       Before dispensing, neither motor is receiving a signal.
    */
    Disconnect_All_Motors();

    PORTD &= ~(1 << SONAR_LED);
    PORTD &= ~(1 << DISPENSE_LED);

    dispenseTicks = 0;
    dispenseTimedOut = 0;

    TCNT1 = 0;
    TIFR = (1 << TOV1);

    /* Start ONLY the selected motor after verified payment. */
    PORTD |= (1 << DISPENSE_LED);
    Start_Selected_Motor(slot);

    TIMSK |= (1 << TOIE1);

    while (!dispenseTimedOut)
    {
        distance = Read_Distance();

        if (distance < DETECT_DISTANCE)
        {
            /*
               Product detected:
               first send the selected servo its individual neutral pulse,
               then remove PWM entirely.
            */
            Stop_Selected_Motor(slot);
            delay_ms(80);
            Disconnect_All_Motors();

            TIMSK &= ~(1 << TOIE1);
            PORTD &= ~(1 << DISPENSE_LED);

            for (uint8_t i = 0; i < 3; i++)
            {
                PORTD |= (1 << SONAR_LED);
                delay_ms(120);
                PORTD &= ~(1 << SONAR_LED);
                delay_ms(120);
            }

            return DISPENSE_OK;
        }

        delay_ms(20);
    }

    /*
       Timeout ISR already removed PWM. Repeat defensively.
    */
    TIMSK &= ~(1 << TOIE1);
    Disconnect_All_Motors();

    PORTD &= ~(1 << DISPENSE_LED);
    PORTD &= ~(1 << SONAR_LED);

    return DISPENSE_TIMEOUT;
}



/* =========================================================
   REFUND AFTER DISPENSE TIMEOUT
   ========================================================= */

/*
   Refund rules:
   - Only the UID that actually paid can receive the refund.
   - Restore exactly the original pre-payment balance.
   - If the refund already reached the card but an ACK was lost,
     detect that and do not refund twice.
   - Keep waiting until a verified refund succeeds.
*/
void Refund_Payment(
    const uint8_t payerUid[4],
    uint16_t expectedPaidBalance,
    uint16_t originalBalance,
    uint16_t *refundedBalance)
{
    uint8_t data[16];
    uint8_t verifyData[16];
    uint8_t i;
    uint16_t currentBalance;
    uint8_t writeStatus;

    while (1)
    {
        /*
           The successful payment ended with RFID_Halt().
           Reinitialize the reader so a card that is still present, or
           one placed back later, starts a fresh REQA/SELECT transaction.
        */
        if (RC522_Init() != STATUS_OK)
        {
            LCD_Clear();
            LCD_Print("REFUND WAIT");
            LCD_SetCursor(0, 1);
            LCD_Print("RFID restarting");
            delay_ms(500);
            continue;
        }

        LCD_Clear();
        LCD_Print("REFUND AVAILABLE");
        LCD_SetCursor(0, 1);
        LCD_Print("Place paid card");

        if (RFID_Request() != STATUS_OK)
        {
            delay_ms(150);
            continue;
        }

        if (RFID_ReadUID() != STATUS_OK)
        {
            MIFARE_StopCrypto1();
            delay_ms(150);
            continue;
        }

        /*
           Reject every card except the exact card that paid.
        */
        for (i = 0; i < 4; i++)
        {
            if (uid[i] != payerUid[i])
            {
                RFID_Halt();

                LCD_Clear();
                LCD_Print("WRONG CARD");
                LCD_SetCursor(0, 1);
                LCD_Print("Use paid card");

                delay_ms(900);
                break;
            }
        }

        if (i != 4)
            continue;

        LCD_Clear();
        LCD_Print("REFUNDING...");
        LCD_SetCursor(0, 1);
        LCD_Print("Keep card here");

        if (MIFARE_Authenticate(BALANCE_BLOCK) != STATUS_OK)
        {
            RFID_Halt();

            LCD_Clear();
            LCD_Print("REFUND RETRY");
            LCD_SetCursor(0, 1);
            LCD_Print("ERR:");
            LCD_PrintNumber(REFUND_ERR_AUTH);

            delay_ms(700);
            continue;
        }

        if (MIFARE_Read(BALANCE_BLOCK, data) != STATUS_OK)
        {
            RFID_Halt();

            LCD_Clear();
            LCD_Print("REFUND RETRY");
            LCD_SetCursor(0, 1);
            LCD_Print("ERR:");
            LCD_PrintNumber(REFUND_ERR_READ);

            delay_ms(700);
            continue;
        }

        if (data[0] != 0x42 || data[1] != 0x4C)
        {
            RFID_Halt();

            LCD_Clear();
            LCD_Print("CARD DATA ERROR");
            LCD_SetCursor(0, 1);
            LCD_Print("ERR:");
            LCD_PrintNumber(REFUND_ERR_FORMAT);

            delay_ms(900);
            continue;
        }

        currentBalance =
            ((uint16_t)data[2] << 8) |
            (uint16_t)data[3];

        /*
           Duplicate-refund protection:
           if the exact original balance is already present, the refund
           must already have succeeded on a previous attempt.
        */
        if (currentBalance == originalBalance)
        {
            *refundedBalance = originalBalance;
            RFID_Halt();
            return;
        }

        /*
           A verified payment left the card at expectedPaidBalance.
           Do not blindly add PRICE if the balance is something else,
           because that could create a duplicate or incorrect refund.
        */
        if (currentBalance != expectedPaidBalance)
        {
            RFID_Halt();

            LCD_Clear();
            LCD_Print("BALANCE CHANGED");
            LCD_SetCursor(0, 1);
            LCD_Print("Refund paused");

            delay_ms(1000);
            continue;
        }

        /*
           Preserve all other bytes and restore only the balance.
        */
        data[2] = (uint8_t)((originalBalance >> 8) & 0xFF);
        data[3] = (uint8_t)(originalBalance & 0xFF);

        delay_ms(5);
        writeStatus = MIFARE_Write(BALANCE_BLOCK, data);

        /*
           Even if a write-stage ACK is missed, first read back to see
           whether the EEPROM actually contains the refunded balance.
        */
        if (writeStatus != STATUS_OK)
        {
            if (MIFARE_Read(BALANCE_BLOCK, verifyData) == STATUS_OK)
            {
                uint16_t verifyBalance =
                    ((uint16_t)verifyData[2] << 8) |
                    (uint16_t)verifyData[3];

                if (verifyData[0] == 0x42 &&
                    verifyData[1] == 0x4C &&
                    verifyBalance == originalBalance)
                {
                    *refundedBalance = originalBalance;
                    RFID_Halt();
                    return;
                }
            }

            RFID_Halt();

            LCD_Clear();
            LCD_Print("REFUND RETRY");
            LCD_SetCursor(0, 1);
            LCD_Print("ERR:");
            LCD_PrintNumber(writeStatus);

            delay_ms(800);
            continue;
        }

        /*
           Normal read-back verification.
        */
        if (MIFARE_Read(BALANCE_BLOCK, verifyData) != STATUS_OK)
        {
            RFID_Halt();

            LCD_Clear();
            LCD_Print("REFUND RETRY");
            LCD_SetCursor(0, 1);
            LCD_Print("ERR:");
            LCD_PrintNumber(REFUND_ERR_VERIFY);

            delay_ms(800);
            continue;
        }

        if (verifyData[0] != 0x42 ||
            verifyData[1] != 0x4C ||
            (((uint16_t)verifyData[2] << 8) |
             (uint16_t)verifyData[3]) != originalBalance)
        {
            RFID_Halt();

            LCD_Clear();
            LCD_Print("REFUND RETRY");
            LCD_SetCursor(0, 1);
            LCD_Print("ERR:");
            LCD_PrintNumber(REFUND_ERR_VERIFY);

            delay_ms(800);
            continue;
        }

        *refundedBalance = originalBalance;
        RFID_Halt();
        return;
    }
}


/* =========================================================
   CARD REMOVAL
   ========================================================= */

void waitForCardRemoval(void)
{
    uint8_t absentCount = 0;

    /*
       Do NOT use WUPA here. WUPA has already proved unreliable on this
       hardware.

       Instead, each poll performs a full MFRC522 hard reset. NRSTPD is
       driven LOW inside RC522_Init(), which powers the reader down and
       removes the RF field. A card still physically present then powers
       up fresh when the reader is initialized again and will answer REQA.

       We require three consecutive "no card" observations to avoid a
       momentary RF miss being mistaken for physical card removal.
    */
    while (absentCount < 3)
    {
        if (RC522_Init() != STATUS_OK)
        {
            absentCount = 0;
            delay_ms(100);
            continue;
        }

        if (RFID_Request() == STATUS_OK)
        {
            /* Card is still physically on/near the antenna. */
            absentCount = 0;
        }
        else
        {
            absentCount++;
        }

        delay_ms(100);
    }

    /*
       Leave the MFRC522 in a known, freshly initialized state for
       the next customer/card.
    */
    RC522_Init();
}


/*
   FULL READER RESET BETWEEN CUSTOMERS

   RC522_PrepareNewCard() only clears some current transaction state.
   That was not enough on this hardware after changing to another card.

   RC522_Init() performs the MFRC522 hardware reset + software reset
   and restores all timer/RF settings. We use it only after a transaction
   has ended, never between READ and WRITE of the same payment.
*/
uint8_t RC522_ResetForNextCard(void)
{
    MIFARE_StopCrypto1();
    RC522_Write(CommandReg, PCD_Idle);
    delay_ms(5);

    return RC522_Init();
}


/* =========================================================
   READY
   ========================================================= */

void showReady(void)
{
    /*
       Slot-selection/idle state must never drive a servo.
    */
    Disconnect_All_Motors();
    showSlotSelection();
}


void showReaderErrorAndStop(void)
{
    LCD_Clear();
    LCD_Print("RC522 ERROR");
    LCD_SetCursor(0, 1);
    LCD_Print("Reset circuit");

    while (1)
    {
        /* Stop because the RFID reader could not be reinitialized. */
    }
}


void resetAndShowReady(void)
{
    /*
       waitForCardRemoval() already leaves the reader freshly initialized.
       Do not reset it a second time here.
    */
    showReady();
}


/* =========================================================
   MAIN
   ========================================================= */

int main(void)
{
    uint16_t balance;
    uint16_t newBalance;
    uint16_t refundedBalance;
    uint16_t selectedPrice;
    uint8_t selectedSlot;
    uint8_t paymentMethod;
    uint8_t paymentStatus;
    uint8_t dispenseStatus;
    uint8_t payerUid[4];
    uint8_t i;

    /*
       PA0 = Slot 1 touch
       PA1 = Slot 2 touch
       PA2 = RFID payment selector
       PA3 = bKash payment selector
       PA4 = HC-SR04 TRIG (configured by Ultrasonic_Init)
       PA5 = HC-SR04 ECHO (configured by Ultrasonic_Init)
    */
    DDRA &= ~(
        (1 << SLOT1_TOUCH_PIN) |
        (1 << SLOT2_TOUCH_PIN) |
        (1 << RFID_TOUCH_PIN) |
        (1 << BKASH_TOUCH_PIN)
    );

    PORTA &= ~(
        (1 << SLOT1_TOUCH_PIN) |
        (1 << SLOT2_TOUCH_PIN) |
        (1 << RFID_TOUCH_PIN) |
        (1 << BKASH_TOUCH_PIN)
    );

    /* Dispenser hardware */
    Servo_PWM_Init();
    Ultrasonic_Init();

    DDRD |= (1 << SONAR_LED) | (1 << DISPENSE_LED);
    PORTD &= ~((1 << SONAR_LED) | (1 << DISPENSE_LED));

    /* RFID + LCD hardware */
    SPI_Init();
    TWI_Init();
    LCD_Init();

    /* Bluetooth Module UART link on PD0/RXD and PD1/TXD */
    UART_Init();

    /*
       Timer1 overflow interrupt is normally disabled.
       Global interrupts are enabled so Dispense_Product() can enable
       the Timer1 overflow source only during motor operation.
    */
    sei();

    LCD_Clear();
    LCD_Print("VENDING READY");
    LCD_SetCursor(0, 1);
    LCD_Print("2 PRODUCTS");

    delay_ms(1200);

    if (RC522_Init() != STATUS_OK)
    {
        showReaderErrorAndStop();
    }

    showReady();

    while (1)
    {
        /* Every new transaction begins with product selection. */
        selectedSlot = waitForSlotSelection();
        selectedPrice = GetSlotPrice(selectedSlot);

        LCD_Clear();
        if (selectedSlot == SLOT_1) LCD_Print("SLOT 1 SELECTED");
        else                        LCD_Print("SLOT 2 SELECTED");
        LCD_SetCursor(0, 1);
        LCD_Print("Price:");
        LCD_PrintNumber(selectedPrice);
        LCD_Print(" Tk");
        delay_ms(1200);

        /*
           =====================================================
           STATE 2: SELECT PAYMENT METHOD
           =====================================================
        */

        Disconnect_All_Motors();
        showPaymentChoice(selectedSlot, selectedPrice);

        paymentMethod = waitForPaymentSelection();

        /*
           =====================================================
           bKash route through Bluetooth Module UART
           =====================================================

           Final flow:
             1. ATmega sends BKASH_START:<selectedPrice>
             2. Phone verifies the real bKash receive notification
             3. Bluetooth Module forwards BKASH_PAID:<actualAmount>
             4. ATmega applies under/exact/overpayment policy
        */
        if (paymentMethod == PAYMENT_BKASH)
        {
            uint8_t bkashStatus;
            uint16_t paidAmount = 0;
            uint16_t refundAmount = 0;

            Disconnect_All_Motors();

            LCD_Clear();
            LCD_Print("bKash SELECTED");
            LCD_SetCursor(0, 1);
            LCD_Print("Price:");
            LCD_PrintNumber(selectedPrice);
            LCD_Print(" Tk");
            delay_ms(700);

            bkashStatus = ProcessBkashViaBluetoothModule(selectedPrice, &paidAmount);

            if (bkashStatus != BKASH_PAY_OK)
            {
                LCD_Clear();
                if (bkashStatus == BKASH_PAY_TIMEOUT)
                {
                    LCD_Print("bKash TIMEOUT");
                    LCD_SetCursor(0, 1);
                    LCD_Print("No payment");
                }
                else if (bkashStatus == BKASH_PAY_FAIL)
                {
                    LCD_Print("bKash FAILED");
                    LCD_SetCursor(0, 1);
                    LCD_Print("Not confirmed");
                }
                else
                {
                    LCD_Print("bKash ERROR");
                    LCD_SetCursor(0, 1);
                    LCD_Print("Bad response");
                }
                delay_ms(1800);
                selectedSlot = 0;
                selectedPrice = 0;
                showReady();
                continue;
            }

            /* UNDERPAYMENT: no dispense; refund everything received. */
            if (paidAmount < selectedPrice)
            {
                LCD_Clear();
                LCD_Print("UNDERPAID");
                LCD_SetCursor(0, 1);
                LCD_Print("Refund:");
                LCD_PrintNumber(paidAmount);
                LCD_Print(" Tk");
                delay_ms(1200);

                paymentStatus = BkashRefundToRFIDWithTimeout(paidAmount, &refundedBalance);

                if (paymentStatus == BKASH_REFUND_OK)
                {
                    LCD_Clear();
                    LCD_Print("REFUND SUCCESS");
                    LCD_SetCursor(0, 1);
                    LCD_Print("Balance:");
                    LCD_PrintNumber(refundedBalance);
                    delay_ms(1800);
                    RC522_PrepareNewCard();
                    LCD_Clear();
                    LCD_Print("Remove card");
                    LCD_SetCursor(0, 1);
                    LCD_Print("Credit added");
                    waitForCardRemoval();
                    resetAndShowReady();
                }
                else if (paymentStatus == BKASH_REFUND_TIMEOUT)
                {
                    LCD_Clear();
                    LCD_Print("REFUND TIMEOUT");
                    LCD_SetCursor(0, 1);
                    LCD_Print("No RFID card");
                    delay_ms(2200);
                    showReady();
                }
                else
                {
                    LCD_Clear();
                    LCD_Print("REFUND FAILED");
                    LCD_SetCursor(0, 1);
                    LCD_Print("RFID error");
                    delay_ms(2200);
                    showReady();
                }
                selectedSlot = 0;
                selectedPrice = 0;
                continue;
            }

            LCD_Clear();
            LCD_Print("PAYMENT RECEIVED");
            LCD_SetCursor(0, 1);
            LCD_Print("Paid:");
            LCD_PrintNumber(paidAmount);
            LCD_Print(" Tk");
            delay_ms(1000);

            LCD_Clear();
            if (selectedSlot == SLOT_1) LCD_Print("DISPENSING S1");
            else                        LCD_Print("DISPENSING S2");
            LCD_SetCursor(0, 1);
            LCD_Print("Please wait");

            dispenseStatus = Dispense_Product(selectedSlot);

            if (dispenseStatus == DISPENSE_OK)
            {
                if (paidAmount == selectedPrice)
                {
                    LCD_Clear();
                    LCD_Print("ITEM DISPENSED");
                    LCD_SetCursor(0, 1);
                    LCD_Print("Payment exact");
                    delay_ms(1800);
                    selectedSlot = 0;
                    selectedPrice = 0;
                    showReady();
                    continue;
                }

                /* OVERPAYMENT + successful dispense: refund only change. */
                refundAmount = (uint16_t)(paidAmount - selectedPrice);
                LCD_Clear();
                LCD_Print("ITEM DISPENSED");
                LCD_SetCursor(0, 1);
                LCD_Print("Change:");
                LCD_PrintNumber(refundAmount);
                LCD_Print(" Tk");
                delay_ms(1200);

                paymentStatus = BkashRefundToRFIDWithTimeout(refundAmount, &refundedBalance);

                if (paymentStatus == BKASH_REFUND_OK)
                {
                    LCD_Clear();
                    LCD_Print("CHANGE RETURNED");
                    LCD_SetCursor(0, 1);
                    LCD_Print("Balance:");
                    LCD_PrintNumber(refundedBalance);
                    delay_ms(1800);
                    RC522_PrepareNewCard();
                    LCD_Clear();
                    LCD_Print("Remove card");
                    LCD_SetCursor(0, 1);
                    LCD_Print("Change added");
                    waitForCardRemoval();
                    resetAndShowReady();
                }
                else if (paymentStatus == BKASH_REFUND_TIMEOUT)
                {
                    LCD_Clear();
                    LCD_Print("CHANGE TIMEOUT");
                    LCD_SetCursor(0, 1);
                    LCD_Print("No RFID card");
                    delay_ms(2200);
                    showReady();
                }
                else
                {
                    LCD_Clear();
                    LCD_Print("CHANGE FAILED");
                    LCD_SetCursor(0, 1);
                    LCD_Print("RFID error");
                    delay_ms(2200);
                    showReady();
                }
                selectedSlot = 0;
                selectedPrice = 0;
                continue;
            }

            /* DISPENSE FAILURE: refund the entire paid amount. */
            refundAmount = paidAmount;
            LCD_Clear();
            LCD_Print("DISPENSE FAILED");
            LCD_SetCursor(0, 1);
            LCD_Print("Refund:");
            LCD_PrintNumber(refundAmount);
            LCD_Print(" Tk");
            delay_ms(1000);

            paymentStatus = BkashRefundToRFIDWithTimeout(refundAmount, &refundedBalance);

            if (paymentStatus == BKASH_REFUND_OK)
            {
                LCD_Clear();
                LCD_Print("REFUND SUCCESS");
                LCD_SetCursor(0, 1);
                LCD_Print("Balance:");
                LCD_PrintNumber(refundedBalance);
                delay_ms(2000);
                RC522_PrepareNewCard();
                LCD_Clear();
                LCD_Print("Remove card");
                LCD_SetCursor(0, 1);
                LCD_Print("Credit added");
                waitForCardRemoval();
                resetAndShowReady();
            }
            else if (paymentStatus == BKASH_REFUND_TIMEOUT)
            {
                LCD_Clear();
                LCD_Print("REFUND TIMEOUT");
                LCD_SetCursor(0, 1);
                LCD_Print("No RFID card");
                delay_ms(2200);
                showReady();
            }
            else
            {
                LCD_Clear();
                LCD_Print("REFUND FAILED");
                LCD_SetCursor(0, 1);
                LCD_Print("RFID error");
                delay_ms(2200);
                showReady();
            }

            selectedSlot = 0;
            selectedPrice = 0;
            continue;
        }

        /*
           RFID was explicitly selected through PA2.

           Start the reader from a clean state only now. This is before any
           card SELECT/authentication, so it is safe.
        */
        if (RC522_Init() != STATUS_OK)
        {
            showReaderErrorAndStop();
        }

        Disconnect_All_Motors();

        LCD_Clear();
        LCD_Print("RFID SELECTED");
        LCD_SetCursor(0, 1);
        LCD_Print("Scan card...");

        if (!WaitForRFIDCardWithTimeout(RFID_PAYMENT_TIMEOUT_MS))
        {
            /*
               No RFID card was presented within the 2-minute
               payment window. Nothing has been charged.
            */
            MIFARE_StopCrypto1();
            RC522_PrepareNewCard();

            LCD_Clear();
            LCD_Print("RFID TIMEOUT");
            LCD_SetCursor(0, 1);
            LCD_Print("No card scanned");

            delay_ms(1800);

            selectedSlot = 0;
            selectedPrice = 0;
            showReady();
            continue;
        }

        if (RFID_ReadUID() != STATUS_OK)
        {
            MIFARE_StopCrypto1();
            RC522_PrepareNewCard();
            delay_ms(100);
            showReady();
            continue;
        }

        /*
           Save the exact UID that entered this purchase.
           Only this card can receive a timeout refund.
        */
        for (i = 0; i < 4; i++)
        {
            payerUid[i] = uid[i];
        }

        LCD_Clear();
        LCD_SetCursor(0, 0);
        LCD_Print("Reading card...");

        if (readBalance(&balance) != STATUS_OK)
        {
            LCD_Clear();
            LCD_Print("READ FAILED");
            LCD_SetCursor(0, 1);
            LCD_Print("Try again");

            delay_ms(1500);
            RFID_Halt();

            LCD_Clear();
            LCD_Print("Remove card");
            LCD_SetCursor(0, 1);
            LCD_Print("Then try again");

            waitForCardRemoval();
            resetAndShowReady();
            continue;
        }

        LCD_Clear();
        LCD_SetCursor(0, 0);
        LCD_Print("Balance:");
        LCD_PrintNumber(balance);
        LCD_Print(" Tk");

        LCD_SetCursor(0, 1);
        LCD_Print("Price:");
        LCD_PrintNumber(selectedPrice);
        LCD_Print(" Tk");

        delay_ms(1500);

        if (balance < selectedPrice)
        {
            LCD_Clear();
            LCD_Print("BALANCE LOW");
            LCD_SetCursor(0, 1);
            LCD_Print("Have:");
            LCD_PrintNumber(balance);
            LCD_Print(" Tk");

            delay_ms(2000);
            RFID_Halt();

            LCD_Clear();
            LCD_Print("Remove card");
            LCD_SetCursor(0, 1);
            LCD_Print("Low balance");

            waitForCardRemoval();
            resetAndShowReady();
            continue;
        }

        LCD_Clear();
        LCD_SetCursor(0, 0);
        LCD_Print("Price:");
        LCD_PrintNumber(selectedPrice);
        LCD_Print(" Tk");

        LCD_SetCursor(0, 1);
        if (selectedSlot == SLOT_1) LCD_Print("Touch S1 to BUY");
        else                        LCD_Print("Touch S2 to BUY");

        if (!waitForPurchaseTouch(selectedSlot))
        {
            LCD_Clear();
            LCD_Print("CANCELLED");

            delay_ms(1200);
            RFID_Halt();

            LCD_Clear();
            LCD_Print("Remove card");
            LCD_SetCursor(0, 1);
            LCD_Print("Cancelled");

            waitForCardRemoval();
            resetAndShowReady();
            continue;
        }

        LCD_Clear();
        LCD_Print("Processing...");
        LCD_SetCursor(0, 1);
        LCD_Print("Keep card here");

        paymentStatus = processPayment(selectedPrice, &newBalance);

        if (paymentStatus != STATUS_OK)
        {
            LCD_Clear();

            if (paymentStatus == PAY_ERR_LOW_BAL)
                LCD_Print("BALANCE LOW");
            else
                LCD_Print("PAYMENT FAILED");

            LCD_SetCursor(0, 1);
            LCD_Print("ERR:");
            LCD_PrintNumber(paymentStatus);

            delay_ms(2500);

            MIFARE_StopCrypto1();
            RC522_PrepareNewCard();

            LCD_Clear();
            LCD_Print("Remove card");
            LCD_SetCursor(0, 1);
            LCD_Print("Then rescan");

            waitForCardRemoval();
            resetAndShowReady();
            continue;
        }

        /*
           PAYMENT HAS SUCCEEDED.
           Always show the NEW balance first so the customer can see
           exactly how much was deducted before dispensing begins.
        */
        LCD_Clear();
        LCD_Print("PAYMENT SUCCESS");
        LCD_SetCursor(0, 1);
        LCD_Print("Balance:");
        LCD_PrintNumber(newBalance);

        delay_ms(1500);

        /*
           Start dispensing only after the updated balance has been shown.
           processPayment() has already committed and verified this balance.
        */
        LCD_Clear();
        if (selectedSlot == SLOT_1) LCD_Print("DISPENSING S1");
        else                        LCD_Print("DISPENSING S2");
        LCD_SetCursor(0, 1);
        LCD_Print("Please wait");

        dispenseStatus = Dispense_Product(selectedSlot);

        if (dispenseStatus == DISPENSE_OK)
        {
            LCD_Clear();
            LCD_Print("ITEM DISPENSED");
            LCD_SetCursor(0, 1);
            LCD_Print("Balance:");
            LCD_PrintNumber(newBalance);

            delay_ms(1800);

            RC522_PrepareNewCard();

            LCD_Clear();
            LCD_Print("Remove card");
            LCD_SetCursor(0, 1);
            LCD_Print("Thank you");

            waitForCardRemoval();
            resetAndShowReady();
        }
        else
        {
            /*
               No product/drop was detected within six seconds.
               Payment already succeeded, so refund is mandatory.
            */
            LCD_Clear();
            LCD_Print("DISPENSE FAILED");
            LCD_SetCursor(0, 1);
            if (selectedSlot == SLOT_1) LCD_Print("SLOT 1 NO ITEM");
            else                        LCD_Print("SLOT 2 NO ITEM");

            delay_ms(1200);

            LCD_Clear();
            LCD_Print("MONEY REFUND");
            LCD_SetCursor(0, 1);
            LCD_Print("Use paid card");

            delay_ms(1000);

            /*
               If the payer card is still on the reader, it is detected
               and refunded immediately after the fresh reader reset.
               If it was removed, wait until that SAME UID comes back.
               Every different card is rejected.
            */
            Refund_Payment(
                payerUid,
                newBalance,
                balance,
                &refundedBalance
            );

            LCD_Clear();
            LCD_Print("REFUND SUCCESS");
            LCD_SetCursor(0, 1);
            LCD_Print("Balance:");
            LCD_PrintNumber(refundedBalance);

            delay_ms(2200);

            RC522_PrepareNewCard();

            LCD_Clear();
            LCD_Print("Remove card");
            LCD_SetCursor(0, 1);
            LCD_Print("Money returned");

            waitForCardRemoval();
            resetAndShowReady();
        }
    }

    return 0;
}