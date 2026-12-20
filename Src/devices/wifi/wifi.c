#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include "stm32f411xe.h"
#include "esp8266.h"
#include "led.h"
#include "wifi.h"

#if __has_include("wifi_config.h")
#include "wifi_config.h"
#else
#error "Missing Inc/wifi_config.h - copy Inc/wifi_config.example.h to Inc/wifi_config.h and set your Wi-Fi credentials"
#endif

#ifndef WIFI_AP_IP
#define WIFI_AP_IP				NULL	/*keep the module's default 192.168.4.1*/
#endif

#define SR_RXNE					(1U<<5)

#define WIFI_SERVER_PORT		8080

#define BLINK_CMD_PREFIX		"light blink "
#define BLINK_CMD_PREFIX_LEN	12

#define ESP_REPLY				"OK!!\r\n"
#define ESP_REPLY_LEN			6

static void wifi_setup(void);
static void wifi_handle_payload(void);
static void wifi_print_line(void);
static const char *wifi_join_error(int result);

static volatile uint8_t setup_requested = 0;

/*CIPMUX can't be changed while the server runs, so only start it once*/
static uint8_t wifi_server_running = 0;

void wifi_init(void)
{
	esp8266_init();
}

void wifi_request_setup(void)
{
	setup_requested = 1;
}

void wifi_poll(void)
{
	if (setup_requested)
	{
		setup_requested = 0;

		wifi_setup();
	}

	/*Actual data sent by a remote Wi-Fi client, unwrapped from "+IPD,<len>:"*/
	if (esp8266_payload_ready())
	{
		wifi_handle_payload();
	}

	/*Everything else the ESP8266 sends (AT echoes, CONNECT/CLOSED, etc.)*/
	if (esp8266_data_ready())
	{
		wifi_print_line();
	}
}

static void wifi_handle_payload(void)
{
	char payload[128];

	esp8266_get_payload(payload, sizeof(payload));
	printf("WiFi Data: %s\r\n", payload);

	/*Acknowledge every message back to the client that sent it*/
	if (!esp8266_send_data(esp8266_payload_link_id(), ESP_REPLY, ESP_REPLY_LEN))
	{
		printf("Failed to send reply\r\n");
	}

	if (strcmp(payload, "on") == 0)
	{
		led_on();
	}
	else if (strcmp(payload, "off") == 0)
	{
		led_off();
	}
	else if (strncmp(payload, BLINK_CMD_PREFIX, BLINK_CMD_PREFIX_LEN) == 0)
	{
		led_blink_start(atoi(payload + BLINK_CMD_PREFIX_LEN));
	}
}

static void wifi_print_line(void)
{
	char line[128];

	esp8266_get_data(line, sizeof(line));
	printf("WiFi RX: %s\r\n", line);
}

/*
 * Station + SoftAP (AT+CWMODE=3): the module joins WIFI_STA_SSID and keeps
 * its own WIFI_AP_SSID network, with one TCP server on port 8080 reachable
 * on both IPs. Blocks for up to ~20 s while joining the router.
 * Safe to call again (button press) to retry a failed join.
 */
static void wifi_setup(void)
{
	int join_result;
	char ap_ip[20];
	char sta_ip[20];
	char ap_info[96];

	if (!esp8266_check_ready())
	{
		printf("ESP8266 not responding - check power/wiring\n\r");
		return;
	}
	printf("ESP8266 is ON and responding\n\r");

	printf("Wi-Fi: mode 3, SoftAP \"%s\", joining \"%s\"...\n\r", WIFI_AP_SSID, WIFI_STA_SSID);

	if (esp8266_setup_sta_ap(WIFI_STA_SSID, WIFI_STA_PASSWORD,
							 WIFI_AP_SSID, WIFI_AP_PASSWORD,
							 WIFI_AP_CHANNEL, WIFI_AP_IP,
							 &join_result) != ESP_OK)
	{
		printf("Failed to set mode 3 / configure SoftAP\n\r");
		return;
	}

	if (join_result == ESP_OK)
	{
		printf("Joined \"%s\"\n\r", WIFI_STA_SSID);
	}
	else
	{
		printf("Could not join \"%s\": %s - SoftAP only\n\r", WIFI_STA_SSID, wifi_join_error(join_result));
	}

	if (!wifi_server_running)
	{
		if (esp8266_start_server(WIFI_SERVER_PORT))
		{
			wifi_server_running = 1;
		}
		else
		{
			printf("Failed to start TCP server on port %d\n\r", WIFI_SERVER_PORT);
			return;
		}
	}

	if (esp8266_query_ip(ap_ip, sta_ip, sizeof(ap_ip)))
	{
		if (ap_ip[0] != '\0')
		{
			printf("Listening on %s:%d (via \"%s\")\n\r", ap_ip, WIFI_SERVER_PORT, WIFI_AP_SSID);
		}

		if (sta_ip[0] != '\0' && strcmp(sta_ip, "0.0.0.0") != 0)
		{
			printf("Listening on %s:%d (via \"%s\")\n\r", sta_ip, WIFI_SERVER_PORT, WIFI_STA_SSID);
		}
	}
	else
	{
		printf("Could not read ESP8266 IP addresses\n\r");
	}

	if (esp8266_query_ap_config(ap_info, sizeof(ap_info)))
	{
		printf("%s\n\r", ap_info);
	}
}

static const char *wifi_join_error(int result)
{
	switch (result)
	{
	case 1:				return "connection timeout";
	case 2:				return "wrong password";
	case 3:				return "network not found (2.4 GHz?)";
	case 4:				return "connection failed";
	case ESP_TIMEOUT:	return "no reply from module";
	default:			return "error";
	}
}

/*Every byte from the ESP8266 goes into the driver's line / +IPD parser*/
void USART1_IRQHandler(void)
{
	if (USART1->SR & SR_RXNE)
	{
		esp8266_rx_isr();
	}
}
