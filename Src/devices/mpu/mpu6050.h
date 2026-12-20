#ifndef MPU6050_H_
#define MPU6050_H_

#include <stdint.h>

/*
 * MPU6050 (GY-521 module) on I2C1:
 *   VCC -> 3V3 (or 5V; GY-521 has its own regulator)
 *   GND -> GND
 *   SCL -> PB8 (Arduino D15)
 *   SDA -> PB9 (Arduino D14)
 *   AD0 -> GND (address 0x68) - leave unconnected on most GY-521 boards
 */

#define MPU6050_ADDR		0x68

/*Configured full-scale ranges (see mpu6050_init)*/
#define MPU6050_ACCEL_LSB_PER_G		8192	/* +-4 g */
#define MPU6050_GYRO_LSB_PER_10DPS	655		/* +-500 deg/s (65.5 LSB per deg/s) */

typedef struct
{
	int16_t accel_x;
	int16_t accel_y;
	int16_t accel_z;
	int16_t temp;
	int16_t gyro_x;
	int16_t gyro_y;
	int16_t gyro_z;
} mpu6050_raw_t;

/*Requires systick_init() first. Returns 0 on success, -1 if the sensor isn't found.*/
int mpu6050_init(void);
int mpu6050_read_raw(mpu6050_raw_t *raw);
uint8_t mpu6050_who_am_i(void);

#endif /* MPU6050_H_ */
