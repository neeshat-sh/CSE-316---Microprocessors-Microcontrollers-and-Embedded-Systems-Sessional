#define F_CPU 16000000UL

#include <avr/io.h>
#include <util/delay.h>
#include <stdio.h>
#include <string.h>

// --- SPI Pin Setup ---
#define SS_PIN   PB4
#define RST_PIN  PB3

// --- I2C / TWI Setup ---
#define SCL_CLOCK 100000L
#define PCF8574_ADDR 0x4E // (0x27 << 1)

void TWI_Init(void) {
	TWSR = 0x00;
	TWBR = ((F_CPU / SCL_CLOCK) - 16) / 2;
	TWCR = (1 << TWEN);
}

void TWI_Start(void) {
	TWCR = (1 << TWINT) | (1 << TWSTA) | (1 << TWEN);
	while (!(TWCR & (1 << TWINT)));
}

void TWI_Stop(void) {
	TWCR = (1 << TWINT) | (1 << TWSTO) | (1 << TWEN);
}

void TWI_Write(uint8_t data) {
	TWDR = data;
	TWCR = (1 << TWINT) | (1 << TWEN);
	while (!(TWCR & (1 << TWINT)));
}

// --- I2C LCD Driver ---
void LCD_SendNibble(uint8_t nibble, uint8_t rs) {
	uint8_t data = nibble | rs | 0x08; // Backlight ON
	TWI_Start();
	TWI_Write(PCF8574_ADDR);
	TWI_Write(data | 0x04); // EN High
	_delay_us(1);
	TWI_Write(data & ~0x04); // EN Low
	TWI_Stop();
	_delay_us(50);
}

void LCD_Cmd(uint8_t cmd) {
	LCD_SendNibble(cmd & 0xF0, 0x00);
	LCD_SendNibble((cmd << 4) & 0xF0, 0x00);
	_delay_ms(2);
}

void LCD_Char(uint8_t data) {
	LCD_SendNibble(data & 0xF0, 0x01);
	LCD_SendNibble((data << 4) & 0xF0, 0x01);
	_delay_us(50);
}

void LCD_Init(void) {
	_delay_ms(50);
	LCD_SendNibble(0x30, 0x00); _delay_ms(5);
	LCD_SendNibble(0x30, 0x00); _delay_us(150);
	LCD_SendNibble(0x30, 0x00);
	LCD_SendNibble(0x20, 0x00);
	
	LCD_Cmd(0x28); // 2 lines, 5x7 matrix
	LCD_Cmd(0x0C); // Display ON
	LCD_Cmd(0x01); // Clear Screen
	_delay_ms(2);
}

void LCD_SetCursor(uint8_t col, uint8_t row) {
	uint8_t addr = (row == 0) ? (0x80 + col) : (0xC0 + col);
	LCD_Cmd(addr);
}

void LCD_Print(const char *str) {
	while (*str) LCD_Char(*str++);
}

// --- SPI Driver ---
void SPI_Init(void) {
	DDRB |= (1 << PB5) | (1 << PB7) | (1 << SS_PIN) | (1 << RST_PIN);
	DDRB &= ~(1 << PB6); // MISO Input
	PORTB |= (1 << SS_PIN); // SS HIGH

	SPCR = (1 << SPE) | (1 << MSTR) | (1 << SPR1); // Master, Mode 0, fosc/32
	SPSR |= (1 << SPI2X);
}

uint8_t SPI_Transfer(uint8_t data) {
	SPDR = data;
	while (!(SPSR & (1 << SPIF)));
	return SPDR;
}

void RC522_WriteReg(uint8_t reg, uint8_t val) {
	PORTB &= ~(1 << SS_PIN);
	SPI_Transfer((reg << 1) & 0x7E);
	SPI_Transfer(val);
	PORTB |= (1 << SS_PIN);
}

uint8_t RC522_ReadReg(uint8_t reg) {
	uint8_t val;
	PORTB &= ~(1 << SS_PIN);
	SPI_Transfer(((reg << 1) & 0x7E) | 0x80);
	val = SPI_Transfer(0x00);
	PORTB |= (1 << SS_PIN);
	return val;
}

void RC522_Init(void) {
	PORTB &= ~(1 << RST_PIN); _delay_ms(10);
	PORTB |= (1 << RST_PIN);  _delay_ms(50);

	RC522_WriteReg(0x01, 0x0F); // Soft Reset
	_delay_ms(50);

	RC522_WriteReg(0x2A, 0x8D);
	RC522_WriteReg(0x2B, 0x3E);
	RC522_WriteReg(0x2D, 30);
	RC522_WriteReg(0x2C, 0);

	RC522_WriteReg(0x15, 0x40);
	RC522_WriteReg(0x11, 0x3D);
	RC522_WriteReg(0x26, 0x70); // Max Gain (48dB)

	uint8_t temp = RC522_ReadReg(0x14);
	if (!(temp & 0x03)) {
		RC522_WriteReg(0x14, temp | 0x03); // Enable Antenna
	}
}

uint8_t RC522_ToCard(uint8_t command, uint8_t *sendData, uint8_t sendLen, uint8_t *backData, uint16_t *backLen) {
	uint8_t status = 0;
	uint8_t irqEn = 0x77;
	uint8_t waitIRq = 0x30;
	uint8_t lastBits, n;
	uint16_t i;

	RC522_WriteReg(0x02, irqEn | 0x80);
	RC522_WriteReg(0x04, 0x7F);
	RC522_WriteReg(0x01, 0x00);
	RC522_WriteReg(0x09, 0x80);

	for (i = 0; i < sendLen; i++) {
		RC522_WriteReg(0x09, sendData[i]);
	}

	RC522_WriteReg(0x01, command);
	if (command == 0x0C) {
		RC522_WriteReg(0x0D, RC522_ReadReg(0x0D) | 0x80);
	}

	i = 2000;
	do {
		n = RC522_ReadReg(0x04);
		i--;
	} while ((i != 0) && !(n & 0x01) && !(n & waitIRq));

	RC522_WriteReg(0x0D, RC522_ReadReg(0x0D) & ~0x80);

	if (i != 0) {
		if (!(RC522_ReadReg(0x06) & 0x1B)) {
			status = 1;
			if (command == 0x0C) {
				n = RC522_ReadReg(0x0A);
				lastBits = RC522_ReadReg(0x0C) & 0x07;
				if (lastBits) *backLen = (n - 1) * 8 + lastBits;
				else *backLen = n * 8;

				if (n == 0) n = 1;
				if (n > 16) n = 16;

				for (i = 0; i < n; i++) {
					backData[i] = RC522_ReadReg(0x09);
				}
			}
		}
	}
	return status;
}

uint8_t RC522_Request(uint8_t reqMode, uint8_t *TagType) {
	uint16_t backBits;
	RC522_WriteReg(0x0D, 0x07);
	TagType[0] = reqMode;
	return RC522_ToCard(0x0C, TagType, 1, TagType, &backBits);
}

uint8_t RC522_Anticoll(uint8_t *serNum) {
	uint16_t unLen;
	uint8_t serNumCheck = 0;

	RC522_WriteReg(0x0D, 0x00);
	serNum[0] = 0x93;
	serNum[1] = 0x20;

	if (RC522_ToCard(0x0C, serNum, 2, serNum, &unLen) == 1) {
		for (uint8_t i = 0; i < 4; i++) serNumCheck ^= serNum[i];
		if (serNumCheck != serNum[4]) return 0;
		return 1;
	}
	return 0;
}

// --- High-Level RFID R/W Logic ---

void RC522_StopCrypto(void) {
	// Clear Crypto1On bit in Status2Reg (0x08)
	RC522_WriteReg(0x08, RC522_ReadReg(0x08) & ~0x08);
}

void RC522_Halt(void) {
	uint16_t unLen;
	uint8_t buff[4];
	buff[0] = 0x50; // PICC_HALT
	buff[1] = 0x00;
	RC522_ToCard(0x0C, buff, 2, buff, &unLen);
	RC522_StopCrypto();
}

uint8_t RC522_Auth(uint8_t authMode, uint8_t BlockAddr, uint8_t *SectKey, uint8_t *serNum) {
	uint8_t buff[12];
	buff[0] = authMode;
	buff[1] = BlockAddr;
	for (uint8_t i = 0; i < 6; i++) buff[2 + i] = SectKey[i];
	for (uint8_t i = 0; i < 4; i++) buff[8 + i] = serNum[i];

	uint16_t unLen;
	return RC522_ToCard(0x0E, buff, 12, buff, &unLen); // PCD_MFAuthent command
}

uint8_t RC522_ReadBlock(uint8_t blockAddr, uint8_t *recvData) {
	uint8_t buff[2];
	uint16_t unLen;
	buff[0] = 0x30; // PICC_READ
	buff[1] = blockAddr;

	if (RC522_ToCard(0x0C, buff, 2, recvData, &unLen) == 1) {
		return 1;
	}
	return 0;
}

uint32_t ExtractNumber(uint8_t *readData) {
	uint32_t num = 0;
	for (int8_t i = 7; i >= 0; i--) {
		num = (num << 8) | readData[i];
	}
	return num;
}

int main(void) {
	TWI_Init();
	LCD_Init();
	SPI_Init();
	RC522_Init();

	LCD_SetCursor(0, 0);
	LCD_Print(" Tap Card to");
	LCD_SetCursor(0, 1);
	LCD_Print(" Read Balance ");

	uint8_t uid[5];
	uint8_t readData[18];
	uint8_t keyA[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
	char lcd_buf[17];

	while (1) {
		if (RC522_Request(0x52, uid) == 1) {
			if (RC522_Anticoll(uid) == 1) {
				// Calculate trailer block for Block 2 (Trailer is Block 3)
				uint8_t blockNum = 2;
				uint8_t trailerBlock = (blockNum / 4 * 4) + 3;

				// Authenticate Sector
				if (RC522_Auth(0x60, trailerBlock, keyA, uid) == 1) {
					if (RC522_ReadBlock(blockNum, readData) == 1) {
						uint32_t balance = ExtractNumber(readData);

						snprintf(lcd_buf, sizeof(lcd_buf), "Bal: %lu BDT", balance);
						LCD_SetCursor(0, 0);
						LCD_Print("Read Success!   ");
						LCD_SetCursor(0, 1);
						LCD_Print(lcd_buf);
						} else {
						LCD_SetCursor(0, 1);
						LCD_Print("Read Failed!    ");
					}
					} else {
					LCD_SetCursor(0, 1);
					LCD_Print("Auth Failed!    ");
				}

				RC522_Halt();
				_delay_ms(2000);

				LCD_SetCursor(0, 0);
				LCD_Print(" Tap Card to    ");
				LCD_SetCursor(0, 1);
				LCD_Print(" Read Balance   ");
			}
		}
		_delay_ms(100);
	}
}