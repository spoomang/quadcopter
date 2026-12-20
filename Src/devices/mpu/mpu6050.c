#include "mpu6050.h"
#include "i2c.h"
#include "systick.h"


#define REG_SMPLRT_DIV		0x19
#define REG_CONFIG			0x1A
#define REG_GYRO_CONFIG		0x1B
#define REG_ACCEL_CONFIG	0x1C
#define REG_ACCEL_XOUT_H	0x3B
#define REG_PWR_MGMT_1		0x6B
#define REG_WHO_AM_I		0x75

#define PWR1_DEVICE_RESET	(1U<<7)
#define PWR1_CLKSEL_PLL_X	0x01

#define WHO_AM_I_VAL		0x68

#define DLPF_44HZ			0x03
/*1 kHz internal rate (DLPF on) / (1 + 0) = 1 kHz output rate*/
#define SMPLRT_DIV_1KHZ		0x00
#define GYRO_FS_500DPS		(1U<<3)
#define ACCEL_FS_4G			(1U<<3)

static void mpu6050_delay_ms(uint32_t ms);


int mpu6050_init(void)
{
	i2c1_init();

	if (mpu6050_who_am_i() != WHO_AM_I_VAL)
	{
		return -1;
	}

	/*Reset all registers, then wait for the device to come back*/
	if (i2c1_write_reg(MPU6050_ADDR, REG_PWR_MGMT_1, PWR1_DEVICE_RESET) != 0)
	{
		return -1;
	}
	mpu6050_delay_ms(100);

	/*Wake up (clears SLEEP) and use the X gyro PLL - more stable than the internal 8 MHz RC*/
	if (i2c1_write_reg(MPU6050_ADDR, REG_PWR_MGMT_1, PWR1_CLKSEL_PLL_X) != 0)
	{
		return -1;
	}
	mpu6050_delay_ms(10);

	if (i2c1_write_reg(MPU6050_ADDR, REG_CONFIG, DLPF_44HZ) != 0 ||
		i2c1_write_reg(MPU6050_ADDR, REG_SMPLRT_DIV, SMPLRT_DIV_1KHZ) != 0 ||
		i2c1_write_reg(MPU6050_ADDR, REG_GYRO_CONFIG, GYRO_FS_500DPS) != 0 ||
		i2c1_write_reg(MPU6050_ADDR, REG_ACCEL_CONFIG, ACCEL_FS_4G) != 0)
	{
		return -1;
	}

	return 0;
}

/*Returns 0x68 for a genuine MPU6050, 0xFF if the read failed*/
uint8_t mpu6050_who_am_i(void)
{
	uint8_t id;

	if (i2c1_read_regs(MPU6050_ADDR, REG_WHO_AM_I, &id, 1) != 0)
	{
		return 0xFF;
	}

	return id;
}

/*Burst-read accel, temp and gyro in one transaction so all samples are from the same instant*/
int mpu6050_read_raw(mpu6050_raw_t *raw)
{
	uint8_t buf[14];

	if (i2c1_read_regs(MPU6050_ADDR, REG_ACCEL_XOUT_H, buf, sizeof(buf)) != 0)
	{
		return -1;
	}

	/*Registers are big-endian*/
	raw->accel_x = (int16_t)((buf[0]  << 8) | buf[1]);
	raw->accel_y = (int16_t)((buf[2]  << 8) | buf[3]);
	raw->accel_z = (int16_t)((buf[4]  << 8) | buf[5]);
	raw->temp    = (int16_t)((buf[6]  << 8) | buf[7]);
	raw->gyro_x  = (int16_t)((buf[8]  << 8) | buf[9]);
	raw->gyro_y  = (int16_t)((buf[10] << 8) | buf[11]);
	raw->gyro_z  = (int16_t)((buf[12] << 8) | buf[13]);

	return 0;
}


/*
 * Uses millis() rather than systickDelayMs(): the latter reprograms SysTick
 * and switches off its interrupt, which would stop millis() for good.
 */
static void mpu6050_delay_ms(uint32_t ms)
{
	uint32_t start = millis();

	while ((millis() - start) < ms) {}
}
