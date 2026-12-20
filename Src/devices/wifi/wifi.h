#ifndef WIFI_H_
#define WIFI_H_

/*Sets up USART1 for the ESP8266 (PA9 TX / PA10 RX)*/
void wifi_init(void);

/*Asks wifi_poll() to (re)run the Wi-Fi setup. Safe to call from an ISR.*/
void wifi_request_setup(void);

/*
 * Call every main-loop iteration:
 *  - runs a requested setup (blocks up to ~20 s while joining the router)
 *  - handles data from Wi-Fi clients: prints it, replies "OK!!" and
 *    runs the LED commands "on", "off", "light blink <n>"
 *  - prints every other line from the ESP8266
 */
void wifi_poll(void);

#endif /* WIFI_H_ */
