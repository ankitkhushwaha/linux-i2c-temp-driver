/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef __JHD162A_H__
#define __JHD162A_H__

struct charlcd;
struct device;

enum jhd162a_pins {
	PIN_DATA4,
	PIN_DATA5,
	PIN_DATA6,
	PIN_DATA7,
	PIN_CTRL_RS,
	PIN_CTRL_RW,
	PIN_CTRL_E,
	PIN_NUM,
};

struct jhd162a {
	struct gpio_desc *pins[PIN_NUM];
	int bwidth;
	int hwidth;
	int datawidth;
	unsigned int flags;
	bool reinit;
	void (*write_data)(struct charlcd *lcd, int data);
	void (*write_cmd)(struct charlcd *lcd, int cmd);
	void (*write_cmd_raw)(struct charlcd *lcd, int cmd);
};

int jhd162a_register(struct charlcd *lcd);
void jhd162a_unregister(struct charlcd *lcd);

int jhd162a_hw_init(struct device *dev, struct charlcd **lcd);
void jhd162a_hw_deinit(struct charlcd *lcd);

#endif  /* __JHD162A_H__ */
