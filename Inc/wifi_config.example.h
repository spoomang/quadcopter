#ifndef WIFI_CONFIG_H_
#define WIFI_CONFIG_H_

/*
 * Wi-Fi settings for the ESP8266 (Station + SoftAP, AT+CWMODE=3).
 *
 * Copy this file to Inc/wifi_config.h and fill in your values.
 * Inc/wifi_config.h is git-ignored so passwords never get committed.
 */

/*Your router (station side). 2.4 GHz, WPA/WPA2 only*/
#define WIFI_STA_SSID			"YourHomeSSID"
#define WIFI_STA_PASSWORD		"YourHomePassword"

/*The module's own network (SoftAP side). Password must be 8-64 chars*/
#define WIFI_AP_SSID			"QuadAP"
#define WIFI_AP_PASSWORD		"quadpass123"

/*
 * SoftAP channel (1-13). Only used until the station joins the router -
 * after that the AP is forced onto the router's channel.
 */
#define WIFI_AP_CHANNEL			5

/*
 * Optional: SoftAP IP address. The default (192.168.4.1) only needs to be
 * changed if your router also hands out 192.168.4.x addresses.
 */
/* #define WIFI_AP_IP			"192.168.5.1" */

#endif /* WIFI_CONFIG_H_ */
