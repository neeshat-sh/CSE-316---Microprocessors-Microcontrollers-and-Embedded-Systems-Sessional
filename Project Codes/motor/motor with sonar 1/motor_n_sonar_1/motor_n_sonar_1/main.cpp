#define F_CPU 16000000UL

#include <avr/io.h>
#include <util/delay.h>

// =========================================================================
// ADJUST YOUR DISTANCE THRESHOLD HERE (in Centimeters)
// =========================================================================
#define TARGET_DISTANCE_CM 22
// =========================================================================

#define TRIG_PIN PD0
#define ECHO_PIN PD1

#define SERVO_STOP 3000      // 1.5ms pulse (Stop)
#define SERVO_ROTATE_CW 2000 // 1.0ms pulse (Continuous CW)

void PWM_Timer1_Init(void)
{
	DDRD |= (1 << PD5); // Set PD5 (OC1A) as PWM Output

	// Fast PWM Mode 14 (ICR1 = TOP), Prescaler 8
	TCCR1A = (1 << COM1A1) | (1 << WGM11);
	TCCR1B = (1 << WGM13) | (1 << WGM12) | (1 << CS11);

	ICR1 = 39999;       // 20ms frame
	OCR1A = SERVO_STOP; // Stop by default
}

void Ultrasonic_Init(void)
{
	DDRD |= (1 << TRIG_PIN);   // Output
	DDRD &= ~(1 << ECHO_PIN);  // Input
	PORTD &= ~(1 << TRIG_PIN); // Low
}

uint16_t Get_Distance_CM(void)
{
	uint16_t width = 0;

	// Trigger 10us pulse
	PORTD |= (1 << TRIG_PIN);
	_delay_us(10);
	PORTD &= ~(1 << TRIG_PIN);

	// Wait for Echo HIGH
	while (!(PIND & (1 << ECHO_PIN)))
	{
		width++;
		_delay_us(1);
		if (width > 3000) return 999; // Timeout
	}

	// Measure pulse length
	width = 0;
	while (PIND & (1 << ECHO_PIN))
	{
		width++;
		_delay_us(1);
		if (width > 25000) break; // ~4 meters max
	}

	return (width / 58); // Convert to cm
}

int main(void)
{
	PWM_Timer1_Init();
	Ultrasonic_Init();

	while (1)
	{
		uint16_t distance = Get_Distance_CM();

		if (distance <= TARGET_DISTANCE_CM && distance > 0)
		{
			OCR1A = SERVO_STOP; // Object detected -> Stop
		}
		else
		{
			OCR1A = SERVO_ROTATE_CW; // Clear path -> Rotate
		}

		_delay_ms(60);
	}
}