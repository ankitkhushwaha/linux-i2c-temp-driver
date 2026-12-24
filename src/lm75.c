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
#include <linux/mutex.h>
#include <linux/jiffies.h>
#include <linux/slab.h>

#include "lm75.h"

struct lm75_priv {
	struct i2c_client *client;
	struct device *hwmon_dev;
	struct regmap *regmap;
	struct mutex lock;
	u8 conf;
	unsigned long ready_at;
};

#define LM75_REG_TEMP 0x00
#define LM75_REG_CONF 0x01
#define LM75_REG_HYST 0x02
#define LM75_REG_OS 0x03

#define MAX_WAIT_MS 300

static const struct regmap_range lm75_read_ranges[] = {
	regmap_reg_range(LM75_REG_TEMP, LM75_REG_TEMP),
	regmap_reg_range(LM75_REG_HYST, LM75_REG_OS),
};

static const struct regmap_access_table lm75_rd_table = {
	.yes_ranges = lm75_read_ranges,
	.n_yes_ranges = ARRAY_SIZE(lm75_read_ranges),
};

static const struct regmap_range lm75_write_ranges[] = {
	regmap_reg_range(LM75_REG_HYST, LM75_REG_OS),
};

static const struct regmap_access_table lm75_wd_table = {
	.yes_ranges = lm75_write_ranges,
	.n_yes_ranges = ARRAY_SIZE(lm75_write_ranges),
};

static const struct regmap_range lm75_volatile_ranges[] = {
	regmap_reg_range(LM75_REG_TEMP, LM75_REG_TEMP),
};

static const struct regmap_access_table lm75_volatile_table = {
	.yes_ranges = lm75_volatile_ranges,
	.n_yes_ranges = ARRAY_SIZE(lm75_volatile_ranges),
};

static const struct regmap_config lm75_regmap_config = {
	.reg_bits = 8,
	.val_bits = 16,
	.max_register = LM75_REG_OS,
	.rd_table = &lm75_rd_table,
	.wr_table = &lm75_wd_table,
	.volatile_table = &lm75_volatile_table,
	.cache_type = REGCACHE_MAPLE,
	.val_format_endian = REGMAP_ENDIAN_BIG,
};

static const struct hwmon_channel_info *const lm75_info[] = {
	HWMON_CHANNEL_INFO(chip, HWMON_C_REGISTER_TZ),
	HWMON_CHANNEL_INFO(temp, HWMON_T_ENABLE | HWMON_T_INPUT | HWMON_T_MAX |
					 HWMON_T_MAX_HYST),
	NULL,
};

static inline long lm75_reg_to_mc(s16 temp)
{
	return (((temp >> 7) * 1000) >> 1);
}

static umode_t lm75_is_visible(const void *drvdata,
			       enum hwmon_sensor_types type, u32 attr,
			       int channel)
{
	switch (type) {
	case hwmon_temp:
		switch (attr) {
		case hwmon_temp_input:
			return 0444;
		case hwmon_temp_enable:
		case hwmon_temp_max:
		case hwmon_temp_max_hyst:
			return 0644;
		default:
			break;
		}
		break;
	default:
		break;
	}
	return 0;
}

static int temp_data_ready(struct lm75_priv *data)
{
	unsigned long wait;

	if (data->conf & LM75_SHUTDOWN)
		return -ENODATA;

	if (time_after(data->ready_at, jiffies)) {
		wait = jiffies_to_msecs(data->ready_at - jiffies);
		wait = min_t(unsigned long, wait, MAX_WAIT_MS);

		msleep_interruptible(wait);
		if (data->conf & LM75_SHUTDOWN)
			return -ENODATA;
	}
	return 0;
}

int lm75_temp_raw_read(struct device *dev, long *val)
{
	struct lm75_priv *data = dev_get_drvdata(dev);
	unsigned int regval;
	int ret;

	ret = temp_data_ready(data);
	if (ret)
		return ret;

	ret = regmap_read(data->regmap, LM75_REG_TEMP, &regval);
	if (ret)
		return ret;

	*val = lm75_reg_to_mc(regval);
	return 0;
}

static int lm75_read(struct device *dev, enum hwmon_sensor_types type, u32 attr,
		     int channel, long *val)
{
	struct lm75_priv *data = dev_get_drvdata(dev);
	unsigned int regval;
	int ret, reg;

	switch (type) {
	case hwmon_temp:
		switch (attr) {
		case hwmon_temp_enable:
			*val = (data->conf) ? 0 : 1;
			return 0;
		case hwmon_temp_input:
			ret = temp_data_ready(data);
			if (ret)
				return ret;

			reg = LM75_REG_TEMP;
			break;
		case hwmon_temp_max:
			reg = LM75_REG_OS;
			break;
		case hwmon_temp_max_hyst:
			reg = LM75_REG_HYST;
			break;
		default:
			return -EINVAL;
		}
		break;
	default:
		return -EINVAL;
	}

	ret = regmap_read(data->regmap, reg, &regval);
	if (ret)
		return ret;

	*val = lm75_reg_to_mc(regval);
	return 0;
}

static int lm75_reset(struct lm75_priv *data, long val)
{
	int ret;
	mutex_lock(&data->lock);

	bool want_shutdown = val;
	bool is_shutdown = data->conf & LM75_SHUTDOWN;

	if (want_shutdown == is_shutdown) {
		pr_info("lm75 sensor already powered %s.\n",
			want_shutdown ? "off" : "on");
		goto skip;
	}

	ret = i2c_smbus_write_byte_data(data->client, LM75_REG_CONF, val);
	if (ret < 0) {
		pr_err("failed to reset\n");
		goto fail;
	}

	data->conf = val;
	if (!val) {
		data->ready_at = jiffies + msecs_to_jiffies(MAX_WAIT_MS);
		pr_debug("lm75: temp reading will be ready at : %lu\n",
			 data->ready_at);
	}
	pr_debug("lm75 sensor powered %s.\n", val ? "off" : "on");
	ret = 0;
fail:
skip:
	mutex_unlock(&data->lock);
	return ret;
}

static int lm75_write(struct device *dev, enum hwmon_sensor_types type,
		      u32 attr, int channel, long val)
{
	struct lm75_priv *data = dev_get_drvdata(dev);
	int temp, reg, ret;

	switch (type) {
	case hwmon_temp:
		switch (attr) {
		case hwmon_temp_enable:
			if (val != 0 && val != 1)
				return -EINVAL;
			ret = lm75_reset(data, !val);
			if (ret)
				return ret;
			return 0;
		case hwmon_temp_max:
			reg = LM75_REG_OS;
			break;
		case hwmon_temp_max_hyst:
			reg = LM75_REG_HYST;
			break;
		default:
			return -EINVAL;
		}
		break;
	default:
		return -EINVAL;
	}

	temp = clamp_val(val, LM75_TEMP_MIN, LM75_TEMP_MAX);
	temp = DIV_ROUND_CLOSEST(temp << 1, 1000) << 7;

	return regmap_write(data->regmap, reg, temp);
}

static const struct hwmon_ops lm75_hwmon_ops = {
	.is_visible = lm75_is_visible,
	.read = lm75_read,
	.write = lm75_write,
};

static const struct hwmon_chip_info lm75_chip_info = {
	.ops = &lm75_hwmon_ops,
	.info = lm75_info,
};

int lm75_hw_init(struct i2c_client *client)
{
	struct lm75_priv *lm75_priv;
	int ret;

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_SMBUS_BYTE))
		return -EOPNOTSUPP;

	lm75_priv = kmalloc(sizeof(*lm75_priv), GFP_KERNEL);
	if (!lm75_priv)
		return -ENOMEM;

	lm75_priv->regmap = regmap_init_i2c(client, &lm75_regmap_config);
	if (IS_ERR(lm75_priv->regmap)) {
		ret = PTR_ERR(lm75_priv->regmap);
		goto free_mem;
	}

	lm75_priv->hwmon_dev = hwmon_device_register_with_info(
		&client->dev, client->name, lm75_priv, &lm75_chip_info, NULL);
	if (IS_ERR(lm75_priv->hwmon_dev)) {
		ret = PTR_ERR(lm75_priv->hwmon_dev);
		goto regmap_release;
	}

	lm75_priv->conf = 0x0;
	lm75_priv->client = client;
	lm75_priv->ready_at = jiffies + msecs_to_jiffies(MAX_WAIT_MS);

	mutex_init(&lm75_priv->lock);
	i2c_set_clientdata(client, lm75_priv);

	return 0;
regmap_release:
	regmap_exit(lm75_priv->regmap);
free_mem:
	kfree(lm75_priv);
	return ret;
}

void lm75_hw_deinit(struct i2c_client *client)
{
	struct lm75_priv *lm75_priv = i2c_get_clientdata(client);

	mutex_destroy(&lm75_priv->lock);
	hwmon_device_unregister(lm75_priv->hwmon_dev);
	regmap_exit(lm75_priv->regmap);
	kfree(lm75_priv);
}

#if !IS_ENABLED(CONFIG_JHD162A_LCD_TEMP)
static int lm75_probe(struct i2c_client *client)
{
	int ret;

	ret = lm75_hw_init(client);
	if (ret) {
		dev_err(&client->dev, "lm75 sensor failed to probe\n");
		return ret;
	}
	pr_info("lm75 sensor probed\n");
	return 0;
}

static void lm75_remove(struct i2c_client *client)
{
	lm75_hw_deinit(client);
	pr_info("lm75 sensor removed\n");
}

static const struct i2c_device_id lm75_idtable[] = {
	{ "lm75" },
	{},
};
MODULE_DEVICE_TABLE(i2c, lm75_idtable);

static const struct of_device_id lm75_of_device_table[] = {
	{ .compatible = "maxim,lm75" },
	{},
};
MODULE_DEVICE_TABLE(of, lm75_of_device_table);

static struct i2c_driver lm75_driver = {
    .class = I2C_CLASS_HWMON,
    .probe = lm75_probe,
    .remove = lm75_remove,
    .driver =
        {
            .name = MODULE_NAME,
            .of_match_table = lm75_of_device_table,
        },
    .id_table = lm75_idtable,
};

module_i2c_driver(lm75_driver);
#endif

MODULE_AUTHOR("Ankit khushwaha <ankitkhushwaha.dev@gmail.com>");
MODULE_DESCRIPTION(
	"driver for LM75 temp sensor with optional character LCD support");
MODULE_LICENSE("GPL v2");
