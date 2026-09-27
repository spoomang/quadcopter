#include "stm32f411xe.h"



#define SYSTICK_LOAD_VAL			16000
#define	CTRL_ENABLE					(1U<<0)
#define CTRL_TICKINT				(1U<<1)
#define CTRL_CLKSRC					(1U<<2)
#define CTRL_COUNTFLAG				(1U<<16)

/*Free-running 1ms tick, kept separate from the blocking delay below*/
static volatile uint32_t ms_ticks = 0;

void systick_init(void)
{
	SysTick->LOAD = SYSTICK_LOAD_VAL - 1;
	SysTick->VAL = 0;
	SysTick->CTRL = CTRL_ENABLE | CTRL_CLKSRC | CTRL_TICKINT;
}

void SysTick_Handler(void)
{
	ms_ticks++;
}

uint32_t millis(void)
{
	return ms_ticks;
}


void systickDelayMs(int delay)
{
	/*Reload with number of clocks per millisecond*/
	SysTick->LOAD	= SYSTICK_LOAD_VAL;

	/*Clear systick current value register */
	SysTick->VAL = 0;

	/*Enable systick and select internal clk src*/
	SysTick->CTRL = CTRL_ENABLE | CTRL_CLKSRC;

	for(int i=0; i<delay ; i++){

		/*Wait until the COUNTFLAG is set*/

		while((SysTick->CTRL &  CTRL_COUNTFLAG) == 0){}

	}

	SysTick->CTRL = 0;

}
