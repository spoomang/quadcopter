#ifndef ESP8266_H_
#define ESP8266_H_

#include <stdint.h>

/*Result codes for the timed commands below (join failures return the +CWJAP code 1-4)*/
#define ESP_OK					0
#define ESP_ERR					(-1)
#define ESP_TIMEOUT				(-2)

/*AT+CWMODE values*/
#define ESP_MODE_STA			1
#define ESP_MODE_AP				2
#define ESP_MODE_STA_AP			3

#define ESP_CMD_LEN				256
#define ESP_CMD_TIMEOUT_MS		5000U
#define ESP_JOIN_TIMEOUT_MS		20000U

void esp8266_init(void);
void esp8266_write(char ch);
void esp8266_send_string(const char *str);
uint8_t esp8266_check_ready(void);
uint8_t esp8266_send_cmd(const char *cmd);
uint8_t esp8266_start_server(uint16_t port);
uint8_t esp8266_query_ip(char *ap_ip, char *sta_ip, uint16_t maxlen);
uint8_t esp8266_query_ap_config(char *dest, uint16_t maxlen);

/*Wi-Fi setup - these block and need SysTick running (millis())*/
int esp8266_send_cmd_timeout(const char *cmd, uint32_t timeout_ms);
int esp8266_set_mode(uint8_t mode);
int esp8266_config_softap(const char *ssid, const char *password, uint8_t channel);
int esp8266_set_softap_ip(const char *ip);
int esp8266_join_ap(const char *ssid, const char *password);
int esp8266_setup_sta_ap(const char *sta_ssid, const char *sta_password,
						 const char *ap_ssid, const char *ap_password,
						 uint8_t ap_channel, const char *ap_ip,
						 int *join_result);

void esp8266_rx_isr(void);
uint8_t esp8266_data_ready(void);
void esp8266_get_data(char *dest, uint16_t maxlen);

uint8_t esp8266_payload_ready(void);
void esp8266_get_payload(char *dest, uint16_t maxlen);

uint8_t esp8266_payload_link_id(void);
uint8_t esp8266_send_data(uint8_t link_id, const char *data, uint16_t len);

#endif /* ESP8266_H_ */
