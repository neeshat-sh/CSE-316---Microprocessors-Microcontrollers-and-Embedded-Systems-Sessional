/*
 * led_counter.c
 *
 * Created: 8/21/2026 3:43:42 PM
 * Author : HP
 */ 

#define F_CPU 16000000UL

#include <avr/io.h>
#include <util/delay.h>
#include <stdint.h>

int main(void)
{
	// PD0 and PD1 are outputs
	DDRD |= (1 << PD0) | (1 << PD1);

	// Initially both LEDs off
	PORTD &= ~((1 << PD0) | (1 << PD1));

	while (1)
	{
		for (uint8_t count = 0; count < 4; count++)
		{
			// Put the two least significant bits of count
			// onto PD0 and PD1.
			PORTD = (PORTD & 0xFC) | count;

			_delay_ms(1000);
		}
	}
}

