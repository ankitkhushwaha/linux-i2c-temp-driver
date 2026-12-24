// SPDX-License-Identifier: GPL-2.0-only
/*
 * charlcd driver for jhd162a character lcd
 */

#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/platform_device.h>
#include <linux/gpio/consumer.h>
#include <linux/property.h>
#include <linux/version.h>
#include <linux/mod_devicetable.h>
#include <linux/delay.h>

#include "charlcd.h"
#include "jhd162a.h"

#define NUM_GPIO_PINS 5

static void jhd162a_strobe_gpio(struct jhd162a *jhd)
{
	udelay(20);
	gpiod_set_value_cansleep(jhd->pins[PIN_CTRL_E], 1);

	udelay(40);
	gpiod_set_value_cansleep(jhd->pins[PIN_CTRL_E], 0);
}

static void jhd162a_write_gpio(struct jhd162a *jhd, u8 val, unsigned int rs)
{
	DECLARE_BITMAP(values, 6);

	/* higher nibble */
	values[0] = val >> 4;
	__assign_bit(4, values, rs);

	gpiod_set_array_value_cansleep(NUM_GPIO_PINS, &jhd->pins[PIN_DATA4],
				       NULL, values);

	jhd162a_strobe_gpio(jhd);

	/* lower nibble */
	values[0] &= ~0x0fUL;
	values[0] |= (val & 0x0f);

	gpiod_set_array_value_cansleep(NUM_GPIO_PINS, &jhd->pins[PIN_DATA4],
				       NULL, values);
	jhd162a_strobe_gpio(jhd);
}

static void jhd162a_write_data_gpio4(struct charlcd *lcd, int data)
{
	struct jhd162a *jhd = lcd->drvdata;
	jhd162a_write_gpio(jhd, data, 1);
}

static void jhd162a_write_cmd_gpio4(struct charlcd *lcd, int cmd)
{
	struct jhd162a *jhd = lcd->drvdata;
	jhd162a_write_gpio(jhd, cmd, 0);
}

static void jhd162a_write_cmd_raw_gpio4(struct charlcd *lcd, int cmd)
{
	struct jhd162a *jhd = lcd->drvdata;
	DECLARE_BITMAP(values, 6);

	values[0] = cmd & 0xf;

	gpiod_set_array_value_cansleep(NUM_GPIO_PINS, &jhd->pins[PIN_DATA4],
				       NULL, values);
	jhd162a_strobe_gpio(jhd);
}

int jhd162a_hw_init(struct device *dev)
{
	struct jhd162a *jhd;
	struct charlcd *lcd;
	int datawidth, i, ret;

	datawidth = gpiod_count(dev, "data");
	if (datawidth != 4)
		return datawidth < 0 ? datawidth : -EINVAL;

	lcd = charlcd_alloc();
	if (!lcd)
		return -ENOMEM;

	jhd = devm_kzalloc(dev, sizeof(*jhd), GFP_KERNEL);
	if (!jhd)
		goto fail;

	lcd->drvdata = jhd;

	for (i = 0; i < datawidth; i++) {
		jhd->pins[i] =
			devm_gpiod_get_index(dev, "data", i, GPIOD_OUT_LOW);
		if (IS_ERR(jhd->pins[i])) {
			ret = PTR_ERR(jhd->pins[i]);
			goto fail;
		}
	}

	jhd->pins[PIN_CTRL_RS] = devm_gpiod_get(dev, "rs", GPIOD_OUT_LOW);
	if (IS_ERR(jhd->pins[PIN_CTRL_RS])) {
		ret = PTR_ERR(jhd->pins[PIN_CTRL_RS]);
		goto fail;
	}

	jhd->pins[PIN_CTRL_E] = devm_gpiod_get(dev, "enable", GPIOD_OUT_LOW);
	if (IS_ERR(jhd->pins[PIN_CTRL_E])) {
		ret = PTR_ERR(jhd->pins[PIN_CTRL_E]);
		goto fail;
	}

	ret = device_property_read_u32(dev, "display-height-chars",
				       &lcd->height);
	if (ret < 0)
		goto fail;

	ret = device_property_read_u32(dev, "display-width-chars", &lcd->width);
	if (ret < 0)
		goto fail;

	ret = device_property_read_u32(dev, "display-width-chars", &lcd->width);
	if (ret < 0)
		goto fail;

	jhd->write_data = jhd162a_write_data_gpio4;
	jhd->write_cmd = jhd162a_write_cmd_gpio4;
	jhd->write_cmd_raw = jhd162a_write_cmd_raw_gpio4;

	ret = jhd162a_register(lcd);
	if (ret < 0)
		goto fail;

	dev_set_drvdata(dev, lcd);

	return 0;
fail:
	charlcd_free(lcd);
	return ret;
}

void jhd162a_hw_deinit(struct device *dev)
{
	struct charlcd *lcd = dev_get_drvdata(dev);
	jhd162a_unregister(lcd);
}

#if !IS_ENABLED(CONFIG_JHD162A_LCD_TEMP)
static int jhd162a_probe(struct platform_device *pdev)
{
	int ret;
	struct device *dev = &pdev->dev;

	ret = jhd162a_hw_init(dev);
	if (ret) {
		dev_err(dev, "jhd162a lcd driver failed to probe\n");
		return ret;
	}
	dev_info(dev, "jhd162a lcd driver probed\n");
	return 0;
}

static void jhd162a_remove(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;

	jhd162a_hw_deinit(dev);
	dev_info(dev, "lcd driver removed\n");
}

static const struct of_device_id of_match_table[] = {
	{ .compatible = "jhd,jhd162A" },
	{},
};
MODULE_DEVICE_TABLE(of, of_match_table);

static struct platform_driver jhd162a_driver = {
    .probe = jhd162a_probe,
    .remove_new = jhd162a_remove,
    .driver = {
        .name = "jhd162A",
        .of_match_table = of_match_table,
    },
};

module_platform_driver(jhd162a_driver);
#endif

MODULE_AUTHOR("Ankit khushwaha <ankitkhushwaha.dev@gmail.com>");
MODULE_DESCRIPTION("driver for JHD162A character LCD");
MODULE_LICENSE("GPL v2");
