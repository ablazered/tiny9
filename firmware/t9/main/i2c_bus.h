#ifndef T9_I2C_BUS_H
#define T9_I2C_BUS_H
#include "driver/i2c_master.h"
i2c_master_bus_handle_t t9_i2c_bus(void);       /* NULL when the board has no hardware.i2c or bus creation fails in the driver */
#endif
