#ifndef I2C_H_
#define I2C_H_

#include <stdint.h>

/*
 * I2C1 master, 400 kHz fast mode, polled.
 *   SCL -> PB8 (Arduino D15)
 *   SDA -> PB9 (Arduino D14)
 *
 * All transfer functions return 0 on success, -1 on timeout / NACK.
 */

void i2c1_init(void);
int i2c1_write_reg(uint8_t addr, uint8_t reg, uint8_t value);
int i2c1_read_regs(uint8_t addr, uint8_t reg, uint8_t *data, uint16_t len);

#endif /* I2C_H_ */
