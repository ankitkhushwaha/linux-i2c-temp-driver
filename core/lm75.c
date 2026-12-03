// SPDX-License-Identifier: GPL-2.0-only
/*
 * regmap i2c Driver for LM75 temp sensor
 */

#include <linux/i2c.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/regmap.h>
#include <linux/hwmon.h>

#include "lm75.h"

#define LM75_REG_TEMP 0x00
#define LM75_REG_CONF 0x01
#define LM75_REG_HYST 0x02
#define LM75_REG_OS 0x03

static const struct regmap_config lm75_regmap_config = {
	.reg_bits = 8,
	.val_bits = 16,
};

static int lm75_probe(struct i2c_client *client)
{
	struct lm75_priv *lm75_priv;

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_SMBUS_BYTE))
		return -EOPNOTSUPP;

	lm75_priv = devm_kmalloc(&client->dev, sizeof(*lm75_priv), GFP_KERNEL);
	if (!lm75_priv)
		return -ENOMEM;

	lm75_priv->regmap = devm_regmap_init_i2c(client, &lm75_regmap_config);
	if (IS_ERR(lm75_priv->regmap))
		return PTR_ERR(lm75_priv->regmap);

	i2c_set_clientdata(client, lm75_priv);

	pr_info("lm75 sensor probed\n");
	return 0;
}

static void lm75_remove(struct i2c_client *client)
{
	pr_info("lm75 sensor removed\n");
}

static inline long lm75_reg_to_mc(int temp)
{
	return (((temp >> 7) * 1000) >> 1);
}

static ssize_t temp_show(struct device *dev, struct device_attribute *attr,
			 char *buf)
{
	struct lm75_priv *data = dev_get_drvdata(dev);
	unsigned int regval, temp;
	int ret;

	ret = regmap_read(data->regmap, LM75_REG_TEMP, &regval);
	if (ret) {
		dev_err(dev, "failed to read temperature\n");
		return ret;
	}

	temp = lm75_reg_to_mc(regval);

	dev_info(dev, "temperature: %d\n", temp);
	return sysfs_emit(buf, "%d\n", temp);
}

DEVICE_ATTR_RO(temp);

static struct attribute *lm75_attrs[] = {
	&dev_attr_temp.attr,
	NULL,
};

ATTRIBUTE_GROUPS(lm75);

static const struct i2c_device_id lm75_idtable[] = {
	{ "lm75" },
	{},
};
MODULE_DEVICE_TABLE(i2c, lm75_idtable);

static const struct of_device_id lm75_of_device_table[] = {
	{ .compatible = "analog,lm75" },
	{},
};
MODULE_DEVICE_TABLE(of, lm75_of_device_table);

static struct i2c_driver lm75_driver = {
    .probe = lm75_probe,
    .remove = lm75_remove,
    .driver =
        {
            .name = MODULE_NAME,
            .of_match_table = lm75_of_device_table,
            .dev_groups = lm75_groups,
        },
    .id_table = lm75_idtable,
};

module_i2c_driver(lm75_driver);

MODULE_AUTHOR("Ankit khushwaha <ankitkhushwaha.dev@gmail.com>");
MODULE_DESCRIPTION("driver for LM75 temp sensor");
MODULE_LICENSE("GPL v2");
