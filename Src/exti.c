#include <stdio.h>
#include "stm32f411xe.h"
#include "exti.h"
#include "led.h"
#include "wifi.h"


#define GPIOCEN		    (1U<<2)
#define SYSCFGEN		(1U<<14)

void pc13_exti_init(void)
{
	/*Disable global interrupts*/
	__disable_irq();

	/*Enable clock access for GPIOC*/
	RCC->AHB1ENR |=GPIOCEN;

	/*Set PC13 as input*/
	GPIOC->MODER &=~(1U<<26);
	GPIOC->MODER &=~(1U<<27);


	/*Enable clock access to SYSCFG*/
	RCC->APB2ENR |=SYSCFGEN;

	/*Select PORTC for EXTI13*/
	SYSCFG->EXTICR[3] |=(1U<<5);

	/*Unmask EXTI13*/
	EXTI->IMR |=(1U<<13);

	/*Select falling edge trigger*/
	EXTI->FTSR |=(1U<<13);

	/*Enable EXTI13 line in NVIC*/
	NVIC_EnableIRQ(EXTI15_10_IRQn);

	/*Enable global interrupts*/
	__enable_irq();


}


/*User button (PC13): toggle the LED and ask the main loop to (re)run Wi-Fi setup*/
void EXTI15_10_IRQHandler(void)
{
	if ((EXTI->PR & LINE13) != 0)
	{
		/*Clear PR flag*/
		EXTI->PR |= LINE13;

		printf("BTN Pressed...\n\r");
		led_toggle();
		wifi_request_setup();
	}
}
