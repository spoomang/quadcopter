#include "i2c.h"
#include "stm32f411xe.h"


#define GPIOBEN			(1U<<1)
#define I2C1EN			(1U<<21)

#define CR1_PE			(1U<<0)
#define CR1_START		(1U<<8)
#define CR1_STOP		(1U<<9)
#define CR1_ACK			(1U<<10)
#define CR1_POS			(1U<<11)
#define CR1_SWRST		(1U<<15)

#define SR1_SB			(1U<<0)
#define SR1_ADDR		(1U<<1)
#define SR1_BTF			(1U<<2)
#define SR1_RXNE		(1U<<6)
#define SR1_TXE			(1U<<7)
#define SR1_AF			(1U<<10)
#define SR2_BUSY		(1U<<1)

#define CCR_FS			(1U<<15)

#define SYS_FREQ		16000000
#define APB1_CLK		SYS_FREQ

/*
 * Fast mode, DUTY=0: Tscl = 3 * CCR * Tpclk
 * CCR = 16MHz / (3 * 400kHz) = 13.3 -> 14  (~381 kHz)
 */
#define I2C_CCR_VAL		14
/*TRISE = (300ns max rise time / 62.5ns) + 1*/
#define I2C_TRISE_VAL	5

/*Busy-wait limit; at 16 MHz this is a few ms, far longer than any byte at 400 kHz*/
#define I2C_TIMEOUT		20000

static int i2c1_wait_sr1(uint32_t flag);
static int i2c1_wait_idle(void);
static int i2c1_start(uint8_t addr_rw);
static void i2c1_abort(void);


void i2c1_init(void)
{
	/*Enable clock access to GPIOB*/
	RCC->AHB1ENR |= GPIOBEN;

	/*Set PB8 and PB9 to alternate function mode*/
	GPIOB->MODER &= ~(1U<<16);
	GPIOB->MODER |=  (1U<<17);
	GPIOB->MODER &= ~(1U<<18);
	GPIOB->MODER |=  (1U<<19);

	/*Set PB8 and PB9 output type to open drain*/
	GPIOB->OTYPER |= (1U<<8);
	GPIOB->OTYPER |= (1U<<9);

	/*Enable pull-ups on PB8 and PB9 (module usually has its own too)*/
	GPIOB->PUPDR |=  (1U<<16);
	GPIOB->PUPDR &= ~(1U<<17);
	GPIOB->PUPDR |=  (1U<<18);
	GPIOB->PUPDR &= ~(1U<<19);

	/*Set PB8 and PB9 alternate function type to I2C1 (AF04)*/
	GPIOB->AFR[1] &= ~(0xFU<<0);
	GPIOB->AFR[1] |=  (4U<<0);
	GPIOB->AFR[1] &= ~(0xFU<<4);
	GPIOB->AFR[1] |=  (4U<<4);

	/*Enable clock access to I2C1*/
	RCC->APB1ENR |= I2C1EN;

	/*Reset the peripheral*/
	I2C1->CR1 |= CR1_SWRST;
	I2C1->CR1 &= ~CR1_SWRST;

	/*Peripheral clock frequency in MHz*/
	I2C1->CR2 = (APB1_CLK / 1000000U);

	/*Fast mode 400 kHz*/
	I2C1->CCR = CCR_FS | I2C_CCR_VAL;
	I2C1->TRISE = I2C_TRISE_VAL;

	/*Enable I2C1*/
	I2C1->CR1 |= CR1_PE;
}

int i2c1_write_reg(uint8_t addr, uint8_t reg, uint8_t value)
{
	if (i2c1_wait_idle() != 0 || i2c1_start((uint8_t)(addr << 1)) != 0)
	{
		return -1;
	}

	/*Clear ADDR by reading SR1 then SR2*/
	(void)I2C1->SR2;

	if (i2c1_wait_sr1(SR1_TXE) != 0)
	{
		i2c1_abort();
		return -1;
	}
	I2C1->DR = reg;

	if (i2c1_wait_sr1(SR1_TXE) != 0)
	{
		i2c1_abort();
		return -1;
	}
	I2C1->DR = value;

	/*Wait until the last byte has actually been shifted out*/
	if (i2c1_wait_sr1(SR1_BTF) != 0)
	{
		i2c1_abort();
		return -1;
	}

	I2C1->CR1 |= CR1_STOP;
	return 0;
}

/*
 * Write the register address, repeated-START, then read `len` bytes.
 * The tail of the read follows the RM0383 sequences for N=1, N=2 and N>2
 * so the NACK/STOP lands on the right byte even if an interrupt delays us.
 */
int i2c1_read_regs(uint8_t addr, uint8_t reg, uint8_t *data, uint16_t len)
{
	if (len == 0)
	{
		return 0;
	}

	/*Write phase: register address*/
	if (i2c1_wait_idle() != 0 || i2c1_start((uint8_t)(addr << 1)) != 0)
	{
		return -1;
	}
	(void)I2C1->SR2;

	if (i2c1_wait_sr1(SR1_TXE) != 0)
	{
		i2c1_abort();
		return -1;
	}
	I2C1->DR = reg;

	if (i2c1_wait_sr1(SR1_BTF) != 0)
	{
		i2c1_abort();
		return -1;
	}

	/*Read phase: repeated START with read bit*/
	if (i2c1_start((uint8_t)((addr << 1) | 1U)) != 0)
	{
		return -1;
	}

	if (len == 1)
	{
		I2C1->CR1 &= ~CR1_ACK;
		(void)I2C1->SR2;
		I2C1->CR1 |= CR1_STOP;

		if (i2c1_wait_sr1(SR1_RXNE) != 0)
		{
			return -1;
		}
		data[0] = (uint8_t)I2C1->DR;
		return 0;
	}

	if (len == 2)
	{
		I2C1->CR1 |= CR1_POS | CR1_ACK;
		(void)I2C1->SR2;
		I2C1->CR1 &= ~CR1_ACK;

		if (i2c1_wait_sr1(SR1_BTF) != 0)
		{
			I2C1->CR1 &= ~CR1_POS;
			i2c1_abort();
			return -1;
		}
		I2C1->CR1 |= CR1_STOP;
		data[0] = (uint8_t)I2C1->DR;
		data[1] = (uint8_t)I2C1->DR;
		I2C1->CR1 &= ~CR1_POS;
		return 0;
	}

	/*len > 2*/
	I2C1->CR1 |= CR1_ACK;
	(void)I2C1->SR2;

	while (len > 3)
	{
		if (i2c1_wait_sr1(SR1_RXNE) != 0)
		{
			i2c1_abort();
			return -1;
		}
		*data++ = (uint8_t)I2C1->DR;
		len--;
	}

	/*3 bytes left: byte N-2 in DR, N-1 in shift register*/
	if (i2c1_wait_sr1(SR1_BTF) != 0)
	{
		i2c1_abort();
		return -1;
	}
	I2C1->CR1 &= ~CR1_ACK;
	*data++ = (uint8_t)I2C1->DR;

	if (i2c1_wait_sr1(SR1_BTF) != 0)
	{
		i2c1_abort();
		return -1;
	}
	I2C1->CR1 |= CR1_STOP;
	*data++ = (uint8_t)I2C1->DR;

	if (i2c1_wait_sr1(SR1_RXNE) != 0)
	{
		return -1;
	}
	*data = (uint8_t)I2C1->DR;

	return 0;
}


/*Generate (repeated) START and send the address byte; leaves ADDR set*/
static int i2c1_start(uint8_t addr_rw)
{
	I2C1->CR1 |= CR1_START;
	if (i2c1_wait_sr1(SR1_SB) != 0)
	{
		i2c1_abort();
		return -1;
	}

	I2C1->DR = addr_rw;
	if (i2c1_wait_sr1(SR1_ADDR) != 0)
	{
		i2c1_abort();
		return -1;
	}

	return 0;
}

/*Wait for the previous transaction's STOP to finish before a fresh START*/
static int i2c1_wait_idle(void)
{
	uint32_t timeout = I2C_TIMEOUT;

	while (I2C1->SR2 & SR2_BUSY)
	{
		if (--timeout == 0)
		{
			return -1;
		}
	}

	return 0;
}

static int i2c1_wait_sr1(uint32_t flag)
{
	uint32_t timeout = I2C_TIMEOUT;

	while (!(I2C1->SR1 & flag))
	{
		/*Slave did not acknowledge address or data*/
		if (I2C1->SR1 & SR1_AF)
		{
			I2C1->SR1 &= ~SR1_AF;
			return -1;
		}

		if (--timeout == 0)
		{
			return -1;
		}
	}

	return 0;
}

static void i2c1_abort(void)
{
	I2C1->CR1 |= CR1_STOP;
	I2C1->CR1 &= ~CR1_ACK;
}
