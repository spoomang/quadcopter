

#ifndef UART_H_
#define UART_H_
#include <stdint.h>

#include "stm32f411xe.h"

void uart2_tx_init(void);
char uart2_read(void);
void uart2_rxtx_interupt_init(void);


#endif /* UART_H_ */
