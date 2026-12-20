#include "esp8266.h"
#include "systick.h"
#include "stm32f411xe.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

/*
 * ESP8266 wiring (AT-command firmware):
 *   ESP TX  -> PA10 (USART1 RX)
 *   ESP RX  -> PA9  (USART1 TX)
 *   ESP VCC -> dedicated 3.3V supply (Nucleo 3V3 pin can't source the
 *              current spikes ESP8266 draws during TX/Wi-Fi association)
 *   ESP GND -> common GND
 *   CH_PD/EN and RST -> pulled to 3.3V (module must be out of reset)
 */

#define GPIOAEN			(1U<<0)
#define USART1EN		(1U<<4)

#define CR1_TE			(1U<<3)
#define CR1_RE			(1U<<2)
#define CR1_UE			(1U<<13)
#define CR1_RXNEIE		(1U<<5)

#define SR_TXE			(1U<<7)
#define SR_RXNE			(1U<<5)

#define SYS_FREQ		16000000
#define APB2_CLK		SYS_FREQ

#define ESP_BAUDRATE	115200

#define ESP_RXBUF_LEN	128

/*
 * ESP8266 AT firmware wraps incoming Wi-Fi data as:
 *   +IPD,<len>:<data>          (single connection, CIPMUX=0)
 *   +IPD,<id>,<len>:<data>     (multi connection,  CIPMUX=1)
 * <data> is raw and NOT newline-terminated, so it can't be parsed by
 * the normal line reader below - it has to be read as exactly <len>
 * bytes once the ':' is seen.
 */
#define IPD_PREFIX		"+IPD,"
#define IPD_PREFIX_LEN	5

static void esp8266_set_baudrate(uint32_t PeriphClk, uint32_t BaudRate);
static uint16_t esp8266_compute_bd(uint32_t PeriphClk, uint32_t BaudRate);

/*Filled by esp8266_rx_isr(), one line (terminated by '\n') at a time*/
static char esp_rx_buf[ESP_RXBUF_LEN];
static volatile uint16_t esp_rx_idx = 0;
static volatile uint8_t esp_line_ready = 0;

/*+IPD payload parsing state*/
static enum { ESP_STATE_LINE, ESP_STATE_IPD_PAYLOAD } esp_state = ESP_STATE_LINE;
static uint16_t esp_ipd_remaining = 0;
static char esp_payload_buf[ESP_RXBUF_LEN];
static uint16_t esp_payload_idx = 0;
static volatile uint8_t esp_payload_ready = 0;

/*Link id of the client that sent the last +IPD payload (CIPMUX=1)*/
static volatile uint8_t esp_payload_link_id = 0;

/*Set when the "> " prompt that follows AT+CIPSEND arrives (it has no '\n')*/
static volatile uint8_t esp_prompt_ready = 0;

void esp8266_init(void)
{
	/****************Configure uart gpio pins***************/
	RCC->AHB1ENR |= GPIOAEN;

	/*Set PA9 (TX) and PA10 (RX) to alternate function mode*/
	GPIOA->MODER &= ~(1U<<18);
	GPIOA->MODER |=  (1U<<19);

	GPIOA->MODER &= ~(1U<<20);
	GPIOA->MODER |=  (1U<<21);

	/*Set PA9 alternate function to AF07 (USART1_TX)*/
	GPIOA->AFR[1] |=  (1U<<4);
	GPIOA->AFR[1] |=  (1U<<5);
	GPIOA->AFR[1] |=  (1U<<6);
	GPIOA->AFR[1] &= ~(1U<<7);

	/*Set PA10 alternate function to AF07 (USART1_RX)*/
	GPIOA->AFR[1] |=  (1U<<8);
	GPIOA->AFR[1] |=  (1U<<9);
	GPIOA->AFR[1] |=  (1U<<10);
	GPIOA->AFR[1] &= ~(1U<<11);

	/****************Configure uart module ***************/
	RCC->APB2ENR |= USART1EN;

	esp8266_set_baudrate(APB2_CLK, ESP_BAUDRATE);

	USART1->CR1 = (CR1_TE | CR1_RE);
	USART1->CR1 |= CR1_RXNEIE;

	NVIC_EnableIRQ(USART1_IRQn);

	USART1->CR1 |= CR1_UE;
}

void esp8266_write(char ch)
{
	while (!(USART1->SR & SR_TXE)) {}
	USART1->DR = (ch & 0xFF);
}

void esp8266_send_string(const char *str)
{
	while (*str)
	{
		esp8266_write(*str++);
	}
}

/*
 * Called from USART1_IRQHandler. In ESP_STATE_LINE, buffers bytes and
 * marks a line ready on '\n' (or a full buffer) - same as before. If
 * that line turns out to be an "+IPD,...:" header, its length field is
 * parsed and the state machine switches to ESP_STATE_IPD_PAYLOAD to
 * read exactly that many raw bytes before returning to line mode.
 */
void esp8266_rx_isr(void)
{
	char c = (char)(USART1->DR & 0xFF);

	if (esp_state == ESP_STATE_IPD_PAYLOAD)
	{
		if (esp_payload_idx < ESP_RXBUF_LEN - 1)
		{
			esp_payload_buf[esp_payload_idx++] = c;
		}

		if (--esp_ipd_remaining == 0 || esp_payload_idx >= ESP_RXBUF_LEN - 1)
		{
			esp_payload_buf[esp_payload_idx] = '\0';
			esp_payload_ready = 1;
			esp_state = ESP_STATE_LINE;
		}

		return;
	}

	if (c == '>' && esp_rx_idx == 0)
	{
		esp_prompt_ready = 1;
		return;
	}

	if (esp_rx_idx < ESP_RXBUF_LEN - 1)
	{
		esp_rx_buf[esp_rx_idx++] = c;
	}

	if (c == ':' && esp_rx_idx >= IPD_PREFIX_LEN
			&& strncmp(esp_rx_buf, IPD_PREFIX, IPD_PREFIX_LEN) == 0)
	{
		char *last_comma;

		esp_rx_buf[esp_rx_idx - 1] = '\0';
		last_comma = strrchr(esp_rx_buf, ',');
		esp_rx_idx = 0;

		/*"+IPD,<id>,<len>" has a second comma - remember which client sent it*/
		if (last_comma != NULL && last_comma != &esp_rx_buf[IPD_PREFIX_LEN - 1])
		{
			esp_payload_link_id = (uint8_t)atoi(esp_rx_buf + IPD_PREFIX_LEN);
		}

		if (last_comma != NULL)
		{
			uint16_t len = (uint16_t)atoi(last_comma + 1);

			if (len > 0)
			{
				esp_ipd_remaining = len;
				esp_payload_idx = 0;
				esp_state = ESP_STATE_IPD_PAYLOAD;
			}
		}

		return;
	}

	if (c == '\n' || esp_rx_idx >= ESP_RXBUF_LEN - 1)
	{
		esp_rx_buf[esp_rx_idx] = '\0';
		esp_line_ready = 1;
		esp_rx_idx = 0;
	}
}

uint8_t esp8266_data_ready(void)
{
	return esp_line_ready;
}

uint8_t esp8266_payload_ready(void)
{
	return esp_payload_ready;
}

/*Copies the last completed +IPD payload into dest (trailing CR/LF stripped) and clears the ready flag*/
void esp8266_get_payload(char *dest, uint16_t maxlen)
{
	uint16_t len;

	strncpy(dest, esp_payload_buf, maxlen - 1);
	dest[maxlen - 1] = '\0';

	len = strlen(dest);
	while (len > 0 && (dest[len-1] == '\r' || dest[len-1] == '\n'))
	{
		dest[--len] = '\0';
	}

	esp_payload_ready = 0;
}

/*Copies the last completed line into dest (trailing CR/LF stripped) and clears the ready flag*/
void esp8266_get_data(char *dest, uint16_t maxlen)
{
	uint16_t len;

	strncpy(dest, esp_rx_buf, maxlen - 1);
	dest[maxlen - 1] = '\0';

	len = strlen(dest);
	while (len > 0 && (dest[len-1] == '\r' || dest[len-1] == '\n'))
	{
		dest[--len] = '\0';
	}

	esp_line_ready = 0;
}

/*Polls for a reply line containing "OK" (success) or "ERROR" (failure)*/
static uint8_t esp8266_wait_ok(void)
{
	char line[ESP_RXBUF_LEN];
	uint32_t timeout;

	for (timeout = 0; timeout < 500000U; timeout++)
	{
		if (esp8266_data_ready())
		{
			esp8266_get_data(line, sizeof(line));

			if (strstr(line, "OK") != NULL)
			{
				return 1;
			}

			if (strstr(line, "ERROR") != NULL)
			{
				return 0;
			}
		}
	}

	return 0;
}

/*Sends an AT command (without \r\n) and waits for its OK/ERROR reply*/
uint8_t esp8266_send_cmd(const char *cmd)
{
	esp8266_send_string(cmd);
	esp8266_send_string("\r\n");

	return esp8266_wait_ok();
}

/*
 * Like esp8266_wait_ok() but bounded by real time (needs SysTick running)
 * and also treats "FAIL" as a failure - AT+CWJAP ends with FAIL, not ERROR.
 * If a "+CWJAP:<n>" line arrives, n is stored in *cwjap_code (when non-NULL).
 * Returns ESP_OK, ESP_ERR (ERROR/FAIL) or ESP_TIMEOUT.
 */
static int esp8266_wait_result(uint32_t timeout_ms, int *cwjap_code)
{
	char line[ESP_RXBUF_LEN];
	uint32_t start = millis();

	while ((uint32_t)(millis() - start) < timeout_ms)
	{
		if (esp8266_data_ready())
		{
			esp8266_get_data(line, sizeof(line));

			if (cwjap_code != NULL && strncmp(line, "+CWJAP:", 7) == 0)
			{
				*cwjap_code = atoi(line + 7);
			}

			if (strcmp(line, "OK") == 0)
			{
				return ESP_OK;
			}

			if (strstr(line, "ERROR") != NULL || strcmp(line, "FAIL") == 0)
			{
				return ESP_ERR;
			}
		}
	}

	return ESP_TIMEOUT;
}

/*Sends an AT command (without \r\n) and waits up to timeout_ms for OK/ERROR/FAIL*/
int esp8266_send_cmd_timeout(const char *cmd, uint32_t timeout_ms)
{
	esp8266_send_string(cmd);
	esp8266_send_string("\r\n");

	return esp8266_wait_result(timeout_ms, NULL);
}

/*
 * Copies src into dest, backslash-escaping the characters the AT parser
 * treats specially inside quoted strings: " , and backslash.
 * Returns 0 on success, -1 if dest is too small.
 */
static int esp8266_escape(char *dest, uint16_t maxlen, const char *src)
{
	uint16_t i = 0;

	while (*src)
	{
		if (*src == '"' || *src == ',' || *src == '\\')
		{
			if (i + 1 >= maxlen)
			{
				return -1;
			}
			dest[i++] = '\\';
		}

		if (i + 1 >= maxlen)
		{
			return -1;
		}
		dest[i++] = *src++;
	}

	dest[i] = '\0';
	return 0;
}

/*
 * Runs "<base>_CUR<args>" (applies until power-off, no flash write). Old AT
 * firmware (< 1.1) has no _CUR variants, so on ERROR it retries "<base><args>".
 */
static int esp8266_send_cur_cmd(const char *base, const char *args, uint32_t timeout_ms, int *cwjap_code)
{
	char cmd[ESP_CMD_LEN];
	int res;

	if (snprintf(cmd, sizeof(cmd), "%s_CUR%s\r\n", base, args) >= (int)sizeof(cmd))
	{
		return ESP_ERR;
	}
	esp8266_send_string(cmd);
	res = esp8266_wait_result(timeout_ms, cwjap_code);

	if (res != ESP_ERR || (cwjap_code != NULL && *cwjap_code != 0))
	{
		/*Success, timeout, or a real join failure - don't retry*/
		return res;
	}

	snprintf(cmd, sizeof(cmd), "%s%s\r\n", base, args);
	esp8266_send_string(cmd);
	return esp8266_wait_result(timeout_ms, cwjap_code);
}

/*AT+CWMODE: ESP_MODE_STA (1), ESP_MODE_AP (2) or ESP_MODE_STA_AP (3)*/
int esp8266_set_mode(uint8_t mode)
{
	char args[8];

	snprintf(args, sizeof(args), "=%u", mode);
	return esp8266_send_cur_cmd("AT+CWMODE", args, ESP_CMD_TIMEOUT_MS, NULL);
}

/*
 * AT+CWSAP: configures the module's own network. Requires mode 2 or 3.
 * Password must be 8-64 chars (WPA2); pass "" for an open network.
 */
int esp8266_config_softap(const char *ssid, const char *password, uint8_t channel)
{
	char ssid_esc[72];
	char pwd_esc[136];
	char args[ESP_CMD_LEN];
	uint8_t ecn = (password[0] == '\0') ? 0 : 3;	/*0 = open, 3 = WPA2_PSK*/

	if (esp8266_escape(ssid_esc, sizeof(ssid_esc), ssid) != 0 ||
		esp8266_escape(pwd_esc, sizeof(pwd_esc), password) != 0)
	{
		return ESP_ERR;
	}

	if (snprintf(args, sizeof(args), "=\"%s\",\"%s\",%u,%u", ssid_esc, pwd_esc, channel, ecn) >= (int)sizeof(args))
	{
		return ESP_ERR;
	}

	/*The AP restarts to apply this, which can take a moment*/
	return esp8266_send_cur_cmd("AT+CWSAP", args, ESP_CMD_TIMEOUT_MS, NULL);
}

/*AT+CIPAP: sets the SoftAP's IP (gateway = ip, netmask 255.255.255.0)*/
int esp8266_set_softap_ip(const char *ip)
{
	char args[64];

	snprintf(args, sizeof(args), "=\"%s\",\"%s\",\"255.255.255.0\"", ip, ip);
	return esp8266_send_cur_cmd("AT+CIPAP", args, ESP_CMD_TIMEOUT_MS, NULL);
}

/*
 * AT+CWJAP: joins a router. Blocks for up to ESP_JOIN_TIMEOUT_MS because
 * association + DHCP usually take 3-10 s. Requires mode 1 or 3.
 * Returns ESP_OK, ESP_TIMEOUT, or a positive +CWJAP code on failure:
 *   1 = timeout, 2 = wrong password, 3 = network not found, 4 = other.
 * Returns ESP_ERR for a failure without a code (e.g. bad mode).
 */
int esp8266_join_ap(const char *ssid, const char *password)
{
	char ssid_esc[72];
	char pwd_esc[136];
	char args[ESP_CMD_LEN];
	int code = 0;
	int res;

	if (esp8266_escape(ssid_esc, sizeof(ssid_esc), ssid) != 0 ||
		esp8266_escape(pwd_esc, sizeof(pwd_esc), password) != 0)
	{
		return ESP_ERR;
	}

	if (snprintf(args, sizeof(args), "=\"%s\",\"%s\"", ssid_esc, pwd_esc) >= (int)sizeof(args))
	{
		return ESP_ERR;
	}

	res = esp8266_send_cur_cmd("AT+CWJAP", args, ESP_JOIN_TIMEOUT_MS, &code);

	if (res == ESP_ERR && code > 0)
	{
		return code;
	}

	return res;
}

/*
 * Brings the module up in Station + SoftAP mode (AT+CWMODE=3):
 *   1. mode 3
 *   2. SoftAP name/password/channel (+ optional IP, pass NULL to keep default)
 *   3. join the router
 * The SoftAP keeps working even if step 3 fails, so the result of the join
 * is reported separately in *join_result (ESP_OK / ESP_TIMEOUT / ESP_ERR /
 * +CWJAP code - see esp8266_join_ap()).
 * Returns ESP_OK if steps 1-2 succeeded (SoftAP usable), ESP_ERR otherwise.
 */
int esp8266_setup_sta_ap(const char *sta_ssid, const char *sta_password,
						 const char *ap_ssid, const char *ap_password,
						 uint8_t ap_channel, const char *ap_ip,
						 int *join_result)
{
	*join_result = ESP_ERR;

	if (esp8266_set_mode(ESP_MODE_STA_AP) != ESP_OK)
	{
		return ESP_ERR;
	}

	if (esp8266_config_softap(ap_ssid, ap_password, ap_channel) != ESP_OK)
	{
		return ESP_ERR;
	}

	if (ap_ip != NULL && esp8266_set_softap_ip(ap_ip) != ESP_OK)
	{
		return ESP_ERR;
	}

	*join_result = esp8266_join_ap(sta_ssid, sta_password);

	return ESP_OK;
}

/*Copies the text between the first pair of double quotes in line into dest*/
static void esp8266_extract_quoted(const char *line, char *dest, uint16_t maxlen)
{
	const char *start = strchr(line, '"');
	const char *end;
	uint16_t len;

	dest[0] = '\0';

	if (start == NULL)
	{
		return;
	}
	start++;

	end = strchr(start, '"');
	len = (end != NULL) ? (uint16_t)(end - start) : (uint16_t)strlen(start);

	if (len > maxlen - 1)
	{
		len = maxlen - 1;
	}

	memcpy(dest, start, len);
	dest[len] = '\0';
}

/*
 * Sends "AT+CIFSR" and extracts both addresses:
 *   +CIFSR:APIP,"192.168.4.1"   -> ap_ip   (SoftAP, modes 2/3)
 *   +CIFSR:STAIP,"192.168.1.57" -> sta_ip  (station, modes 1/3)
 * Either buffer is left empty if that interface isn't active; sta_ip is
 * "0.0.0.0" when the station isn't joined to a router.
 * Returns 1 if at least one IP line was found before OK, 0 otherwise.
 */
uint8_t esp8266_query_ip(char *ap_ip, char *sta_ip, uint16_t maxlen)
{
	char line[ESP_RXBUF_LEN];
	uint32_t timeout;
	uint8_t found = 0;

	ap_ip[0] = '\0';
	sta_ip[0] = '\0';

	esp8266_send_string("AT+CIFSR\r\n");

	for (timeout = 0; timeout < 500000U; timeout++)
	{
		if (esp8266_data_ready())
		{
			esp8266_get_data(line, sizeof(line));

			if (strstr(line, "STAIP") != NULL)
			{
				esp8266_extract_quoted(line, sta_ip, maxlen);
				found = 1;
			}
			else if (strstr(line, "APIP") != NULL)
			{
				esp8266_extract_quoted(line, ap_ip, maxlen);
				found = 1;
			}

			if (strstr(line, "OK") != NULL)
			{
				return found;
			}

			if (strstr(line, "ERROR") != NULL)
			{
				return 0;
			}
		}
	}

	return 0;
}

/*
 * Sends "AT+CWSAP?" and captures the +CWSAP:"ssid","pwd",<chl>,<ecn>,...
 * line describing the module's own SoftAP (name/password/security).
 * Returns 1 and fills dest if that line was found before OK, 0 otherwise.
 */
uint8_t esp8266_query_ap_config(char *dest, uint16_t maxlen)
{
	char line[ESP_RXBUF_LEN];
	uint32_t timeout;
	uint8_t found = 0;

	dest[0] = '\0';

	esp8266_send_string("AT+CWSAP?\r\n");

	for (timeout = 0; timeout < 500000U; timeout++)
	{
		if (esp8266_data_ready())
		{
			esp8266_get_data(line, sizeof(line));

			if (strstr(line, "+CWSAP") != NULL)
			{
				strncpy(dest, line, maxlen - 1);
				dest[maxlen - 1] = '\0';
				found = 1;
			}

			if (strstr(line, "OK") != NULL)
			{
				return found;
			}

			if (strstr(line, "ERROR") != NULL)
			{
				return 0;
			}
		}
	}

	return 0;
}

/*
 * Sends "AT" and waits for a reply line containing "OK". Returns 1 if
 * the module answered in time, 0 if nothing came back (module off,
 * wrong wiring, wrong baud rate, or CH_PD/EN not pulled high).
 */
uint8_t esp8266_check_ready(void)
{
	return esp8266_send_cmd("AT");
}

/*
 * Puts the module in multi-connection mode and opens a TCP server on
 * the given port. Call this only after esp8266_check_ready() succeeds,
 * and only once the module already has a Wi-Fi/AP connection - CIPSERVER
 * has nothing to listen on otherwise.
 */
uint8_t esp8266_start_server(uint16_t port)
{
	char cmd[32];

	if (!esp8266_send_cmd("AT+CIPMUX=1"))
	{
		return 0;
	}

	snprintf(cmd, sizeof(cmd), "AT+CIPSERVER=1,%u", port);

	return esp8266_send_cmd(cmd);
}

/*Link id of the client that sent the last +IPD payload*/
uint8_t esp8266_payload_link_id(void)
{
	return esp_payload_link_id;
}

/*
 * Sends len bytes to TCP client link_id: AT+CIPSEND=<id>,<len>, wait for
 * the "> " prompt, write the raw bytes, then wait for "SEND OK".
 * Returns 1 on success, 0 on ERROR / timeout.
 */
uint8_t esp8266_send_data(uint8_t link_id, const char *data, uint16_t len)
{
	char cmd[32];
	char line[ESP_RXBUF_LEN];
	uint32_t timeout;
	uint16_t i;

	esp_prompt_ready = 0;

	snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%u,%u\r\n", link_id, len);
	esp8266_send_string(cmd);

	for (timeout = 0; timeout < 500000U && !esp_prompt_ready; timeout++)
	{
		if (esp8266_data_ready())
		{
			esp8266_get_data(line, sizeof(line));

			if (strstr(line, "ERROR") != NULL)
			{
				return 0;
			}
		}
	}

	if (!esp_prompt_ready)
	{
		return 0;
	}

	/*Drop the "OK" that precedes the prompt so it isn't mistaken for "SEND OK"*/
	esp_line_ready = 0;

	for (i = 0; i < len; i++)
	{
		esp8266_write(data[i]);
	}

	return esp8266_wait_ok();
}

static void esp8266_set_baudrate(uint32_t PeriphClk, uint32_t BaudRate)
{
	USART1->BRR = esp8266_compute_bd(PeriphClk, BaudRate);
}

static uint16_t esp8266_compute_bd(uint32_t PeriphClk, uint32_t BaudRate)
{
	return ((PeriphClk + (BaudRate/2U))/BaudRate);
}
