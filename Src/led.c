#include <stdint.h>
#include "stm32f411xe.h"
#include "systick.h"
#include "led.h"

#define GPIOAEN				(1U<<0)
#define LED					(1U<<5)

#define BLINK_DELAY_MS		2000

static uint8_t blink_active = 0;
static uint16_t blink_toggles_left = 0;
static uint32_t blink_next_toggle_ms = 0;

void led_init(void)
{
	/*Enable clock access to GPIOA*/
	RCC->AHB1ENR |= GPIOAEN;

	/*Set PA5 as output pin*/
	GPIOA->MODER |= (1U<<10);
	GPIOA->MODER &=~(1U<<11);
}

void led_on(void)
{
	GPIOA->ODR |= LED;
}

void led_off(void)
{
	GPIOA->ODR &= ~LED;
}

void led_toggle(void)
{
	GPIOA->ODR ^= LED;
}

void led_blink_start(int count)
{
	if (count > 0)
	{
		led_on();
		blink_toggles_left = (uint16_t)(count * 2 - 1);
		blink_next_toggle_ms = millis() + BLINK_DELAY_MS;
		blink_active = 1;
	}
}

void led_blink_poll(void)
{
	if (!blink_active)
	{
		return;
	}

	if ((int32_t)(millis() - blink_next_toggle_ms) < 0)
	{
		return;
	}

	led_toggle();
	blink_next_toggle_ms += BLINK_DELAY_MS;

	if (blink_toggles_left > 0)
	{
		blink_toggles_left--;
	}

	if (blink_toggles_left == 0)
	{
		blink_active = 0;
	}
}
