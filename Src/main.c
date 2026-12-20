#include "systick.h"
#include "uart.h"
#include "exti.h"
#include "led.h"
#include "mpu.h"
#include "wifi.h"

int main(void)
{
	led_init();						/*User LED on PA5*/
	pc13_exti_init();				/*User button on PC13 -> retries Wi-Fi setup*/
	uart2_rxtx_interupt_init();		/*USART2 console (printf + key commands)*/
	wifi_init();					/*USART1 link to the ESP8266*/
	systick_init();					/*1 ms tick for millis() and delays*/
	mpu_init();						/*MPU6050 on I2C1 (needs SysTick)*/

	while (1)
	{
		led_blink_poll();			/*Advance a "light blink" sequence*/
		mpu_poll();					/*Print accel/gyro/temp every 500 ms*/
		wifi_poll();				/*Button-requested setup, client commands, ESP output*/
	}
}
