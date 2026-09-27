#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "stm32f411xe.h"
#include "uart.h"
#include "adc.h"
#include "systick.h"
#include "tim.h"
#include "exti.h"
#include "esp8266.h"




#define GPIOAEN				   (1U<<0)
#define PIN5				   (1U<<5)

#define LED				   		PIN5
#define SR_RXNE			(1U<<5)

#define BLINK_CMD_PREFIX		"light blink "
#define BLINK_CMD_PREFIX_LEN	12
#define BLINK_DELAY_MS			2000


static void exti_callback(void);
static void blink_start(int count);
static void blink_poll(void);


char key;
static volatile uint8_t check_esp_flag = 0;

static volatile uint8_t blink_active = 0;
static uint16_t blink_toggles_left = 0;
static uint32_t blink_next_toggle_ms = 0;

int main(void)
{


	/*1.Enable clock access to GPIOA*/
	RCC->AHB1ENR |= GPIOAEN;

	/*2.Set PA5 as output pin*/
	GPIOA->MODER |= (1U<<10);
	GPIOA->MODER &=~(1U<<11);



	pc13_exti_init();
	uart2_rxtx_interupt_init();
	esp8266_init();
	systick_init();

	while(1)
	{
		blink_poll();

		if (check_esp_flag)
		{
			check_esp_flag = 0;

			if (esp8266_check_ready())
			{
				printf("ESP8266 is ON and responding\n\r");

				if (esp8266_start_server(8080))
				{
					char ip_info[64];

					printf("ESP8266 listening on port 8080\n\r");

					if (esp8266_query_ip(ip_info, sizeof(ip_info)))
					{
						printf("%s\n\r", ip_info);
					}
					else
					{
						printf("Could not read ESP8266 IP - is it joined to a network?\n\r");
					}

					{
						char ap_info[96];

						if (esp8266_query_ap_config(ap_info, sizeof(ap_info)))
						{
							printf("%s\n\r", ap_info);
						}
						else
						{
							printf("Could not read ESP8266 AP config\n\r");
						}
					}
				}
				else
				{
					printf("Failed to start TCP server on port 8080\n\r");
				}
			}
			else
			{
				printf("ESP8266 not responding - check power/wiring\n\r");
			}
		}

		/*Actual data sent by a remote Wi-Fi client, unwrapped from "+IPD,<len>:"*/
		if (esp8266_payload_ready())
		{
			char payload[128];
			esp8266_get_payload(payload, sizeof(payload));
			printf("WiFi Data: %s\r\n", payload);

			if (strcmp(payload, "on") == 0)
			{
				GPIOA->ODR |= LED;
			}
			else if (strcmp(payload, "off") == 0)
			{
				GPIOA->ODR &= ~LED;
			}
			else if (strncmp(payload, BLINK_CMD_PREFIX, BLINK_CMD_PREFIX_LEN) == 0)
			{
				blink_start(atoi(payload + BLINK_CMD_PREFIX_LEN));
			}
		}

		/*Everything else the ESP8266 sends (AT echoes, CONNECT/CLOSED, etc.)*/
		if (esp8266_data_ready())
		{
			char line[128];
			esp8266_get_data(line, sizeof(line));
			printf("WiFi RX: %s\r\n", line);
		}
	}

}


/*Kicks off a non-blocking blink sequence: `count` on/off cycles, LED starts ON now*/
static void blink_start(int count)
{
	if (count > 0)
	{
		GPIOA->ODR |= LED;
		blink_toggles_left = (uint16_t)(count * 2 - 1);
		blink_next_toggle_ms = millis() + BLINK_DELAY_MS;
		blink_active = 1;
	}
}

/*Call every main-loop iteration; toggles the LED on schedule without blocking*/
static void blink_poll(void)
{
	if (!blink_active)
	{
		return;
	}

	if ((int32_t)(millis() - blink_next_toggle_ms) < 0)
	{
		return;
	}

	GPIOA->ODR ^= LED;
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

static void exti_callback(void)
{
	printf("BTN Pressed...\n\r");
	GPIOA->ODR ^=LED;

	check_esp_flag = 1;
}


void EXTI15_10_IRQHandler(void) {
	if((EXTI->PR & LINE13)!=0)
	{
		/*Clear PR flag*/
		EXTI->PR |=LINE13;
		//Do something...
		exti_callback();
	}

}

void USART1_IRQHandler(void) {

	if (USART1->SR & SR_RXNE) {
		esp8266_rx_isr();
	}
}

void USART2_IRQHandler(void) {

	if (USART2->SR & SR_RXNE) {
		key = USART2->DR;
		if (key == '1') {
			GPIOA->ODR |= LED;
		} else {
			GPIOA->ODR &= ~LED;
		}
	}
}




