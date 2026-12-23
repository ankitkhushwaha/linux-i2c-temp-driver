/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * lm75.h - defination for lm75 regmap driver
 */

#ifndef __LM75_H__
#define __LM75_H__

struct regmap;

struct lm75_priv {
    struct i2c_client *client;
    struct device *hwmon_dev;
    struct regmap *regmap;
    struct mutex lock;
    u8 conf;
    unsigned long ready_at;
};

#define MODULE_NAME "lm75"

#define LM75_TEMP_MIN (-55000)
#define LM75_TEMP_MAX 125000
#define LM75_SHUTDOWN 0x1

int lm75_hw_init(struct i2c_client *client);
void lm75_hw_deinit(struct i2c_client *client);

int lm75_temp_raw_read(struct device *dev, long *val);

#endif  /* __LM75_H__ */
