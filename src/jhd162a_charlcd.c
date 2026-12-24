// SPDX-License-Identifier: GPL-2.0-only
/*
 * charlcd driver ops for jhd162a character lcd
 */

#include <linux/delay.h>
#include <linux/kernel.h>

#include "charlcd.h"
#include "jhd162a.h"

#define DEFAULT_LCD_BWIDTH 40
#define DEFAULT_LCD_HWIDTH 64

static int jhd162a_print(struct charlcd *lcd, int c)
{
	struct jhd162a *jhd = lcd->drvdata;

	if (lcd->addr.x < jhd->bwidth) {
		jhd162a_lcd_raw_print(jhd, c);
		return 0;
	}
	return 1;
}

static int jhd162a_display(struct charlcd *lcd, enum charlcd_onoff on)
{
	struct jhd162a *jhd = lcd->drvdata;

	switch (on) {
	case CHARLCD_ON:
		jhd->flags |= LCD_FLAG_D;
		break;
	case CHARLCD_OFF:
		jhd->flags &= ~LCD_FLAG_D;
		break;
	default:
		return -EINVAL;
	}

	jhd162a_display_mode(jhd);
	msleep_interruptible(1);

	return 0;
}

static int jhd162a_blink(struct charlcd *lcd, enum charlcd_onoff on)
{
	struct jhd162a *jhd = lcd->drvdata;

	pr_debug("blink: %d\n", on);
	switch (on) {
	case CHARLCD_ON:
		jhd->flags |= LCD_FLAG_B;
		break;
	case CHARLCD_OFF:
		jhd->flags &= ~LCD_FLAG_B;
		break;
	default:
		return -EINVAL;
	}

	jhd162a_display_mode(jhd);
	msleep_interruptible(1);

	return 0;
}

static int jhd162a_cursor(struct charlcd *lcd, enum charlcd_onoff on)
{
	struct jhd162a *jhd = lcd->drvdata;

	pr_debug("cursor: %d\n", on);
	switch (on) {
	case CHARLCD_ON:
		jhd->flags |= LCD_FLAG_C;
		break;
	case CHARLCD_OFF:
		jhd->flags &= ~LCD_FLAG_C;
		break;
	default:
		return -EINVAL;
	}

	jhd162a_display_mode(jhd);
	msleep_interruptible(1);

	return 0;
}

int jhd162a_redefine_char(struct charlcd *lcd, char *esc)
{
	return 0;
}

static int jhd162a_gotoxy(struct charlcd *lcd, unsigned int x, unsigned int y)
{
	struct jhd162a *jhd = lcd->drvdata;

	jhd162a_lcd_raw_gotoxy(jhd, x, y);
	return 0;
}

static int jhd162a_home(struct charlcd *lcd)
{
	return jhd162a_gotoxy(lcd, 0, 0);
}

static int jhd162a_clear_display(struct charlcd *lcd)
{
	struct jhd162a *jhd = lcd->drvdata;

	jhd162a_lcd_raw_clear_display(jhd);
	return jhd162a_home(lcd);
}

static int jhd162a_shift_cursor(struct charlcd *lcd, enum charlcd_shift_dir dir)
{
	struct jhd162a *jhd = lcd->drvdata;

	pr_debug("shift-cursor: dir:%s\n",
		 dir == CHARLCD_SHIFT_LEFT ? "left" : "right");

	switch (dir) {
	case CHARLCD_SHIFT_LEFT:
		if (lcd->addr.x < jhd->bwidth)
			return jhd162a_gotoxy(lcd, lcd->addr.x - 1,
					      lcd->addr.y);
		break;
	case CHARLCD_SHIFT_RIGHT:
		if (lcd->addr.x < (jhd->bwidth - 1))
			return jhd162a_gotoxy(lcd, lcd->addr.x + 1,
					      lcd->addr.y);
		break;
	}

	return -EINVAL;
}

int jhd162a_shift_display(struct charlcd *lcd, enum charlcd_shift_dir dir)
{
	struct jhd162a *jhd = lcd->drvdata;
	unsigned int flags = LCD_CMD_SHIFT | LCD_CMD_DISPLAY_SHIFT;

	switch (dir) {
	case CHARLCD_SHIFT_LEFT:
		break;
	case CHARLCD_SHIFT_RIGHT:
		flags |= LCD_CMD_SHIFT_RIGHT;
		break;
	default:
		return -EINVAL;
	}

	pr_debug("shift-display: dir:%s flags:0x%x\n",
		 dir == CHARLCD_SHIFT_LEFT ? "left" : "right", flags);
	jhd->write_cmd(jhd, flags);
	return 0;
}

static int jhd162a_init_display(struct charlcd *lcd)
{
	struct jhd162a *jhd = lcd->drvdata;

	if (!jhd->reinit) {
		/*
    	 * default settings
    	 * 4 bit mode
    	 * display on, cursor off, blink off
    	 * Backlight on, 2 lines, small font
    	 */
		jhd->flags = ((lcd->height > 1) ? LCD_FLAG_N : 0) | LCD_FLAG_D |
			     LCD_FLAG_C | LCD_FLAG_B;
	}
	jhd->reinit = false;

	jhd162a_raw_init_display(jhd);

	/* display clear */
	jhd162a_clear_display(lcd);

	return 0;
}

static int jhd162a_mode_apply(struct charlcd *lcd)
{
	struct jhd162a *jhd = lcd->drvdata;

	pr_warn("mode: lines:%d , font:%s ; display re-initialized and cleared\n",
		(jhd->flags & LCD_FLAG_N) ? 2 : 1,
		(jhd->flags & LCD_FLAG_F) ? "large" : "small");

	jhd->reinit = true;
	lcd->addr.x = 0;
	lcd->addr.y = 0;
	return jhd162a_init_display(lcd);
}

static int jhd162a_fontsize(struct charlcd *lcd, enum charlcd_fontsize size)
{
	struct jhd162a *jhd = lcd->drvdata;

	switch (size) {
	case CHARLCD_FONTSIZE_LARGE:
		jhd->flags |= LCD_FLAG_F;

		/*
		 * according to datasheet,
		 * Large font can't be used with LINES_2
		 */
		jhd->flags &= ~LCD_FLAG_N;
		break;
	case CHARLCD_FONTSIZE_SMALL:
		jhd->flags &= ~LCD_FLAG_F;
		jhd->flags |= LCD_FLAG_N;
		break;
	default:
		return -EINVAL;
	}

	lcd->height = (size == CHARLCD_FONTSIZE_LARGE) ? 1 : 2;
	return jhd162a_mode_apply(lcd);
}

static int jhd162a_lines(struct charlcd *lcd, enum charlcd_lines lines)
{
	struct jhd162a *jhd = lcd->drvdata;

	switch (lines) {
	case CHARLCD_LINES_2:
		jhd->flags |= LCD_FLAG_N;
		/*
		 * according to datasheet,
		 * Large font can't be used with LINES_2
		 */
		jhd->flags &= ~LCD_FLAG_F;
		break;
	case CHARLCD_LINES_1:
		jhd->flags &= ~LCD_FLAG_N;
		break;
	default:
		return -EINVAL;
	}

	lcd->height = (lines == CHARLCD_LINES_2) ? 2 : 1;
	return jhd162a_mode_apply(lcd);
}

static const struct charlcd_ops jhd162a_ops = {
	.init_display = jhd162a_init_display,
	.print = jhd162a_print,
	.gotoxy = jhd162a_gotoxy,
	.home = jhd162a_home,
	.clear_display = jhd162a_clear_display,
	.shift_cursor = jhd162a_shift_cursor,
	.shift_display = jhd162a_shift_display,
	.display = jhd162a_display,
	.cursor = jhd162a_cursor,
	.blink = jhd162a_blink,
	.fontsize = jhd162a_fontsize,
	.lines = jhd162a_lines,
	.redefine_char = jhd162a_redefine_char,
};

int jhd162a_register(struct charlcd *lcd)
{
	struct jhd162a *jhd = lcd->drvdata;
	jhd->bwidth = DEFAULT_LCD_BWIDTH;
	jhd->hwidth = DEFAULT_LCD_HWIDTH;

	jhd->reinit = false;
	lcd->ops = &jhd162a_ops;
	return charlcd_register(lcd);
}

void jhd162a_unregister(struct charlcd *lcd)
{
	charlcd_unregister(lcd);
}
