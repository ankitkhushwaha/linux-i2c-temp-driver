// SPDX-License-Identifier: GPL-2.0-only
/*
 * driver for temperature display with character lcd
 */

#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/workqueue.h>
#include <linux/platform_device.h>
#include <linux/i2c.h>
#include <linux/of_platform.h>

#include "charlcd.h"
#include "lm75.h"
#include "jhd162a.h"

#define TEMP_NOT_AVAIL "Error"
#define OVER_TEMP "Over Temperature"

struct temp_display_priv {
	struct delayed_work work;
	struct i2c_client *client;
	struct device *lcd_dev;
	struct jhd162a *jhd;
	unsigned long update;
};

static void lcd_temp_display(struct work_struct *work)
{
	struct temp_display_priv *data =
		container_of(work, struct temp_display_priv, work.work);
	int buf_len, ret;
	char buf[32];
	long temp;

	ret = lm75_temp_raw_read(&data->client->dev, &temp);
	if (ret)
		buf_len = snprintf(buf, sizeof(buf), TEMP_NOT_AVAIL ":%d", ret);
	else
		buf_len = snprintf(buf, sizeof(buf), "%ld.%ld\xDF", temp / 1000,
				   abs(temp % 1000) / 100);

	jhd162a_lcd_raw_clear_display(data->jhd);
	jhd162a_lcd_raw_gotoxy(data->jhd, 5, 0);
	jhd162a_lcd_raw_string_print(data->jhd, buf, buf_len);
	if (!ret)
		jhd162a_lcd_raw_string_print(data->jhd, "C", 1);
	schedule_delayed_work(&data->work, data->update);
}

static void lcd_temp_display_init(struct jhd162a *jhd)
{
	jhd->flags = LCD_FLAG_N | LCD_FLAG_D;

	jhd162a_raw_init_display(jhd);
}

static int lm75_lcd_probe(struct platform_device *pdev)
{
	struct temp_display_priv *priv_data;
	struct device *dev = &pdev->dev;
	struct platform_device *lcd_pdev;
	struct device_node *np;
	int ret;

	priv_data = devm_kzalloc(dev, sizeof(*priv_data), GFP_KERNEL);
	if (!priv_data)
		return -ENOMEM;

	/* lm75 i2c temp sensor */
	np = of_parse_phandle(dev->of_node, "sensor", 0);
	if (!np || !of_device_is_available(np)) {
		of_node_put(np);
		return dev_err_probe(dev, -ENODEV,
				     "'sensor' node missing or disabled\n");
	}

	priv_data->client = of_find_i2c_device_by_node(np);
	of_node_put(np);
	if (!priv_data->client)
		return dev_err_probe(dev, -EPROBE_DEFER, "sensor not ready\n");

	/* jhd162a charlcd */
	np = of_parse_phandle(dev->of_node, "display", 0);
	if (!np || !of_device_is_available(np)) {
		of_node_put(np);
		ret = dev_err_probe(dev, -ENODEV,
				    "'display' node missing or disabled\n");
		goto put_client;
	}

	lcd_pdev = of_find_device_by_node(np);
	of_node_put(np);
	if (!lcd_pdev) {
		ret = dev_err_probe(dev, -EPROBE_DEFER,
				    "charlcd display device not ready\n");
		goto put_client;
	}

	priv_data->lcd_dev = &lcd_pdev->dev;

	ret = lm75_hw_init(priv_data->client);
	if (ret)
		goto put_device;

	ret = jhd162a_hw_init(priv_data->lcd_dev, &priv_data->jhd);
	if (ret)
		goto sensor_deinit;

	priv_data->update = msecs_to_jiffies(1000);
	lcd_temp_display_init(priv_data->jhd);

	INIT_DELAYED_WORK(&priv_data->work, lcd_temp_display);
	schedule_delayed_work(&priv_data->work, priv_data->update);

	platform_set_drvdata(pdev, priv_data);
	dev_info(&pdev->dev, "temp display driver probed\n");
	return 0;

sensor_deinit:
	lm75_hw_deinit(priv_data->client);
put_device:
	put_device(priv_data->lcd_dev);
put_client:
	put_device(&priv_data->client->dev);
	return ret;
}

static void lm75_lcd_remove(struct platform_device *pdev)
{
	struct temp_display_priv *priv_data = platform_get_drvdata(pdev);

	cancel_delayed_work_sync(&priv_data->work);
	jhd162a_lcd_raw_clear_display(priv_data->jhd);
	jhd162a_hw_deinit(priv_data->jhd);
	lm75_hw_deinit(priv_data->client);
	put_device(priv_data->lcd_dev);
	put_device(&priv_data->client->dev);
	dev_info(&pdev->dev, "temp display driver removed\n");
}

static const struct of_device_id temp_display_of_match_table[] = {
	{ .compatible = "beaglebone,temp-lcd" },
	{},
};
MODULE_DEVICE_TABLE(of, temp_display_of_match_table);

static struct platform_driver lm75_lcd_driver = {
    .probe = lm75_lcd_probe,
    .remove_new = lm75_lcd_remove,
    .driver = {
        .name = "temp_display",
        .of_match_table = temp_display_of_match_table,
    },
};

module_platform_driver(lm75_lcd_driver);
MODULE_AUTHOR("Ankit khushwaha <ankitkhushwaha.dev@gmail.com>");
MODULE_DESCRIPTION(
	"driver for lm75 sensor temperature display with character lcd JHD162A");
MODULE_LICENSE("GPL v2");
