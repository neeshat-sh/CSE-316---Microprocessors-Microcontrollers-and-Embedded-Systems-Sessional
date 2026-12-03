/*
 * motor_trial_1.cpp
 *
 * Created: 8/21/2026 7:24:32 PM
 * Author : HP
 */ 

#define F_CPU 16000000UL // 16 MHz Crystal

#include <avr/io.h>
#include <util/delay.h>

#define SERVO_PIN PD5

// Send a custom pulse width in microseconds (50Hz / 20ms period)
void send_servo_pulse(uint16_t pulse_us)
{
	PORTD |= (1 << SERVO_PIN);   // Set PD5 HIGH
	
	// Delay for pulse duration
	for (uint16_t i = 0; i < pulse_us; i++) {
		_delay_us(1);
	}
	
	PORTD &= ~(1 << SERVO_PIN);  // Set PD5 LOW
	
	// Remaining time in 20ms period (20000us - pulse_us)
	for (uint16_t i = 0; i < (20000 - pulse_us); i++) {
		_delay_us(1);
	}
}

int main(void)
{
	// Set PD5 as Output Pin
	DDRD |= (1 << SERVO_PIN);

	while (1)
	{
		// 1. Rotate Clockwise for 3 seconds (~1.0ms pulse)
		for (int i = 0; i < 150; i++) { // 150 pulses * 20ms = 3 seconds
			send_servo_pulse(1000);
		}

		// 2. Stop for 2 seconds (~1.5ms pulse)
		for (int i = 0; i < 100; i++) { // 100 pulses * 20ms = 2 seconds
			send_servo_pulse(1500);
		}

		// 3. Rotate Counter-Clockwise for 3 seconds (~2.0ms pulse)
		for (int i = 0; i < 150; i++) { // 150 pulses * 20ms = 3 seconds
			send_servo_pulse(2000);
		}

		// 4. Stop for 2 seconds (~1.5ms pulse)
		for (int i = 0; i < 100; i++) {
			send_servo_pulse(1500);
		}
	}
}

