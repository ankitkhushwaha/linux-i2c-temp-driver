// SPDX-License-Identifier: GPL-2.0-only
/*
 * jhd162a character lcd driver core function
 */
#include <linux/delay.h>
#include <linux/kernel.h>

#include "charlcd.h"
#include "jhd162a.h"

void jhd162a_set_function(struct jhd162a *jhd)
{
	unsigned int flags;

	flags = LCD_CMD_FUNCTION_SET |
		((jhd->flags & LCD_FLAG_F) ? LCD_CMD_FONT_5X10_DOTS : 0) |
		((jhd->flags & LCD_FLAG_N) ? LCD_CMD_TWO_LINES : 0);

	pr_info("function-set: flags: 0x%x\n", flags);
	jhd->write_cmd(jhd, flags);
}

void jhd162a_display_mode(struct jhd162a *jhd)
{
	unsigned int flags;

	flags = LCD_CMD_DISPLAY_CTRL |
		((jhd->flags & LCD_FLAG_D) ? LCD_CMD_DISPLAY_ON : 0) |
		((jhd->flags & LCD_FLAG_C) ? LCD_CMD_CURSOR_ON : 0) |
		((jhd->flags & LCD_FLAG_B) ? LCD_CMD_BLINK_ON : 0);

	pr_info("display-mode: flags: 0x%x\n", flags);
	jhd->write_cmd(jhd, flags);
}

void jhd162a_lcd_raw_string_print(struct jhd162a *jhd, char *msg, int len)
{
	int i;

	for (i = 0; i < len; i++)
		jhd162a_lcd_raw_print(jhd, msg[i]);
}

void jhd162a_lcd_raw_print(struct jhd162a *jhd, int c)
{
	jhd->write_data(jhd, c);
}

void jhd162a_lcd_raw_gotoxy(struct jhd162a *jhd, unsigned int x, unsigned int y)
{
	unsigned int addr;

	pr_debug("goto: x:%d y:%d\n", x, y);

	addr = x < 40 ? x : jhd->bwidth - 1;
	if (y & 1)
		addr += jhd->hwidth;

	jhd->write_cmd(jhd, LCD_CMD_SET_DDRAM_ADDR | addr);
	msleep_interruptible(1);
}

void jhd162a_lcd_raw_clear_display(struct jhd162a *jhd)
{
	jhd->write_cmd(jhd, LCD_CMD_DISPLAY_CLEAR);
	msleep_interruptible(2);
}

void jhd162a_raw_init_display(struct jhd162a *jhd)
{
	unsigned int init;

	msleep_interruptible(20); /* wait after power up */

	/* 8 bit mode */
	init = (LCD_CMD_FUNCTION_SET | LCD_CMD_DATA_LEN_8BITS) >> 4;

	jhd->write_cmd_raw(jhd, init);
	msleep_interruptible(10);

	jhd->write_cmd_raw(jhd, init);
	msleep_interruptible(1);

	jhd->write_cmd_raw(jhd, init);
	msleep_interruptible(1);

	/* function set - 4 bit mode */
	jhd->write_cmd_raw(jhd, LCD_CMD_FUNCTION_SET >> 4);
	msleep_interruptible(1);

	/* set font and lines */
	jhd162a_set_function(jhd);
	msleep_interruptible(1);

	jhd162a_display_mode(jhd);
	msleep_interruptible(1);

	/* entry mode set : increment, cursor shifting */
	jhd->write_cmd(jhd, LCD_CMD_ENTRY_MODE | LCD_CMD_CURSOR_INC);
	msleep_interruptible(1);
}
