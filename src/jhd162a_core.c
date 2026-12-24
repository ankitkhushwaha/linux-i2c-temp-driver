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
#include <linux/slab.h>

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

int jhd162a_hw_init(struct device *dev, struct charlcd **out)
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

	jhd = kzalloc(sizeof(*jhd), GFP_KERNEL);
	if (!jhd) {
		ret = -ENOMEM;
		goto charlcd_free;
	}

	lcd->drvdata = jhd;
	jhd->datawidth = datawidth;

	for (i = 0; i < datawidth; i++) {
		jhd->pins[i] = gpiod_get_index(dev, "data", i, GPIOD_OUT_LOW);
		if (IS_ERR(jhd->pins[i])) {
			ret = PTR_ERR(jhd->pins[i]);
			goto put_data_gpio;
		}
	}

	jhd->pins[PIN_CTRL_RS] = gpiod_get(dev, "rs", GPIOD_OUT_LOW);
	if (IS_ERR(jhd->pins[PIN_CTRL_RS])) {
		ret = PTR_ERR(jhd->pins[PIN_CTRL_RS]);
		goto put_data_gpio;
	}

	jhd->pins[PIN_CTRL_E] = gpiod_get(dev, "enable", GPIOD_OUT_LOW);
	if (IS_ERR(jhd->pins[PIN_CTRL_E])) {
		ret = PTR_ERR(jhd->pins[PIN_CTRL_E]);
		goto put_rs_gpio;
	}

	ret = device_property_read_u32(dev, "display-height-chars",
				       &lcd->height);
	if (ret < 0)
		goto put_enable_gpio;

	ret = device_property_read_u32(dev, "display-width-chars", &lcd->width);
	if (ret < 0)
		goto put_enable_gpio;

	jhd->write_data = jhd162a_write_data_gpio4;
	jhd->write_cmd = jhd162a_write_cmd_gpio4;
	jhd->write_cmd_raw = jhd162a_write_cmd_raw_gpio4;

	ret = jhd162a_register(lcd);
	if (ret < 0)
		goto put_enable_gpio;

	*out = lcd;

	return 0;

put_enable_gpio:
	gpiod_put(jhd->pins[PIN_CTRL_E]);
put_rs_gpio:
	gpiod_put(jhd->pins[PIN_CTRL_RS]);
put_data_gpio:
	kfree(jhd);
	while (--i >= 0)
		gpiod_put(jhd->pins[i]);
charlcd_free:
	charlcd_free(lcd);
	return ret;
}

void jhd162a_hw_deinit(struct charlcd *lcd)
{
	struct jhd162a *jhd = lcd->drvdata;
	int i;

	jhd162a_unregister(lcd);
	gpiod_put(jhd->pins[PIN_CTRL_E]);
	gpiod_put(jhd->pins[PIN_CTRL_RS]);
	for (i = 0; i < jhd->datawidth; i++)
		gpiod_put(jhd->pins[i]);

	kfree(jhd);
	charlcd_free(lcd);
}

#if !IS_ENABLED(CONFIG_JHD162A_LCD_TEMP)
static int jhd162a_probe(struct platform_device *pdev)
{
	int ret;
	struct device *dev = &pdev->dev;
	struct charlcd *lcd;

	ret = jhd162a_hw_init(dev, &lcd);
	if (ret) {
		dev_err(dev, "jhd162a lcd driver failed to probe\n");
		return ret;
	}

	dev_set_drvdata(dev, lcd);
	dev_info(dev, "jhd162a lcd driver probed\n");
	return 0;
}

static void jhd162a_remove(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct charlcd *lcd = dev_get_drvdata(dev);

	jhd162a_hw_deinit(lcd);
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
