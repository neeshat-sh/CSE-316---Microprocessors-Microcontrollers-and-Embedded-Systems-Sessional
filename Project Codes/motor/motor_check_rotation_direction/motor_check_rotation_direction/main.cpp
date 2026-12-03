/*
 * motor_check_rotation_direction.cpp
 *
 * Created: 8/21/2026 7:47:44 PM
 * Author : HP
 */ 

#define F_CPU 16000000UL // 16 MHz Crystal

#include <avr/io.h>
#include <util/delay.h>

// Pulse widths for Timer1 (ICR1 = 39999 for 20ms period at 16MHz)
#define PULSE_CW    2000  // 1.0 ms pulse (Full Speed Clockwise)
#define PULSE_STOP  3000  // 1.5 ms pulse (Neutral / Stop)
#define PULSE_CCW   4000  // 2.0 ms pulse (Full Speed Counter-Clockwise)

void PWM_Init(void)
{
	// Set PD5 (OC1A) as Output
	DDRD |= (1 << PD5);

	// Fast PWM Mode 14: TOP = ICR1, Non-inverting Mode on OC1A
	TCCR1A = (1 << COM1A1) | (1 << WGM11);
	TCCR1B = (1 << WGM13) | (1 << WGM12) | (1 << CS11); // Prescaler = 8

	// Set 50Hz Period (20ms): (16MHz / (8 * 50Hz)) - 1 = 39999
	ICR1 = 39999;
}

int main(void)
{
	PWM_Init();

	while (1)
	{
		// 1. Full Speed Clockwise
		OCR1A = PULSE_CW;
		_delay_ms(3000);

		// 2. Stop
		OCR1A = PULSE_STOP;
		_delay_ms(3000);

		// 3. Full Speed Counter-Clockwise
		OCR1A = PULSE_CCW;
		_delay_ms(3000);

		// 4. Stop
		OCR1A = PULSE_STOP;
		_delay_ms(3000);
	}
}