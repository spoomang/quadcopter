#ifndef MPU_H_
#define MPU_H_

/*Detects the MPU6050 and reports it on the console. Needs SysTick running.*/
void mpu_init(void);

/*Call every main-loop iteration; prints accel/gyro/temp every 500 ms*/
void mpu_poll(void);

#endif /* MPU_H_ */
