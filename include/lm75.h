/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * lm75.h - defination for lm75 regmap driver
 */

#ifndef __LM75_H__
#define __LM75_H__

struct regmap;

struct lm75_priv {
    struct device *hwmon_dev;
    struct regmap *regmap;
};

#define MODULE_NAME "lm75"

#endif  /* __LM75_H__ */
