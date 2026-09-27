
#ifndef SYSTICK_H_
#define SYSTICK_H_

#include <stdint.h>

void systickDelayMs(int delay);

void systick_init(void);
uint32_t millis(void);

#endif /* SYSTICK_H_ */
