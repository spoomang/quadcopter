#ifndef ESP8266_H_
#define ESP8266_H_

#include <stdint.h>

void esp8266_init(void);
void esp8266_write(char ch);
void esp8266_send_string(const char *str);
uint8_t esp8266_check_ready(void);
uint8_t esp8266_send_cmd(const char *cmd);
uint8_t esp8266_start_server(uint16_t port);
uint8_t esp8266_query_ip(char *dest, uint16_t maxlen);
uint8_t esp8266_query_ap_config(char *dest, uint16_t maxlen);

void esp8266_rx_isr(void);
uint8_t esp8266_data_ready(void);
void esp8266_get_data(char *dest, uint16_t maxlen);

uint8_t esp8266_payload_ready(void);
void esp8266_get_payload(char *dest, uint16_t maxlen);

#endif /* ESP8266_H_ */
