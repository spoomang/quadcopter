#include <stdio.h>
#include <stdint.h>
#include "systick.h"
#include "mpu6050.h"
#include "mpu.h"

#define IMU_PRINT_PERIOD_MS		500

static uint8_t imu_ok = 0;
static uint32_t imu_next_print_ms = 0;

void mpu_init(void)
{
	/*Needs SysTick running for its power-up delays*/
	if (mpu6050_init() == 0)
	{
		imu_ok = 1;
		printf("MPU6050 found (WHO_AM_I=0x%02X)\n\r", mpu6050_who_am_i());
	}
	else
	{
		printf("MPU6050 not found - check wiring on PB8 (SCL) / PB9 (SDA)\n\r");
	}
}

/*Prints accel (mg), gyro (0.1 deg/s) and temperature (0.01 C) every IMU_PRINT_PERIOD_MS*/
void mpu_poll(void)
{
	mpu6050_raw_t raw;

	if (!imu_ok)
	{
		return;
	}

	if ((int32_t)(millis() - imu_next_print_ms) < 0)
	{
		return;
	}
	imu_next_print_ms = millis() + IMU_PRINT_PERIOD_MS;

	if (mpu6050_read_raw(&raw) != 0)
	{
		printf("MPU6050 read failed\n\r");
		return;
	}

	/*Integer maths only: newlib-nano printf has no %f*/
	printf("ACC mg: %5ld %5ld %5ld | GYRO 0.1dps: %5ld %5ld %5ld | T 0.01C: %ld\n\r",
		(int32_t)raw.accel_x * 1000 / MPU6050_ACCEL_LSB_PER_G,
		(int32_t)raw.accel_y * 1000 / MPU6050_ACCEL_LSB_PER_G,
		(int32_t)raw.accel_z * 1000 / MPU6050_ACCEL_LSB_PER_G,
		(int32_t)raw.gyro_x * 100 / MPU6050_GYRO_LSB_PER_10DPS,
		(int32_t)raw.gyro_y * 100 / MPU6050_GYRO_LSB_PER_10DPS,
		(int32_t)raw.gyro_z * 100 / MPU6050_GYRO_LSB_PER_10DPS,
		(int32_t)raw.temp * 100 / 340 + 3653);
}
