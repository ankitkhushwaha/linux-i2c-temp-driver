// SPDX-License-Identifier: GPL-2.0-only
/*
 * charlcd driver ops for jhd162a character lcd
 */

#include <linux/delay.h>

#include "charlcd.h"
#include "jhd162a.h"

#define DEFAULT_LCD_BWIDTH 40
#define DEFAULT_LCD_HWIDTH 64

/* LCD commands */
#define LCD_CMD_DISPLAY_CLEAR 0x01 /* Clear entire display */

#define LCD_CMD_ENTRY_MODE 0x04 /* Set entry mode */
#define LCD_CMD_CURSOR_INC 0x02 /* Increment cursor */

#define LCD_CMD_DISPLAY_CTRL 0x08 /* Display control */
#define LCD_CMD_DISPLAY_ON 0x04 /* Set display on */
#define LCD_CMD_CURSOR_ON 0x02 /* Set cursor on */
#define LCD_CMD_BLINK_ON 0x01 /* Set blink on */

#define LCD_CMD_SHIFT 0x10 /* Shift cursor/display */
#define LCD_CMD_DISPLAY_SHIFT 0x08 /* Shift display instead of cursor */
#define LCD_CMD_SHIFT_RIGHT 0x04 /* Shift display/cursor to the right */

#define LCD_CMD_FUNCTION_SET 0x20 /* Set function */
#define LCD_CMD_DATA_LEN_8BITS 0x10 /* Set data length to 8 bits */
#define LCD_CMD_TWO_LINES 0x08 /* Set to two display lines */
#define LCD_CMD_FONT_5X10_DOTS 0x04 /* Set char font to 5x10 dots */

#define LCD_CMD_SET_CGRAM_ADDR 0x40 /* Set char generator RAM address */

#define LCD_CMD_SET_DDRAM_ADDR 0x80 /* Set display data RAM address */

int jhd162a_print(struct charlcd *lcd, int c)
{
	struct jhd162a *jhd = lcd->drvdata;

	if (lcd->addr.x < jhd->bwidth) {
		jhd->write_data(lcd, c);
		return 0;
	}
	return 1;
}

static void jhd162a_display_mode(struct charlcd *lcd)
{
	struct jhd162a *jhd = lcd->drvdata;
	unsigned int flags;

	flags = LCD_CMD_DISPLAY_CTRL |
		((jhd->flags & LCD_FLAG_D) ? LCD_CMD_DISPLAY_ON : 0) |
		((jhd->flags & LCD_FLAG_C) ? LCD_CMD_CURSOR_ON : 0) |
		((jhd->flags & LCD_FLAG_B) ? LCD_CMD_BLINK_ON : 0);

	pr_info("display-mode: flags: 0x%x\n", flags);
	jhd->write_cmd(lcd, flags);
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

	jhd162a_display_mode(lcd);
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

	jhd162a_display_mode(lcd);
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

	jhd162a_display_mode(lcd);
	msleep_interruptible(1);

	return 0;
}

static void jhd162a_set_function(struct charlcd *lcd)
{
	struct jhd162a *jhd = lcd->drvdata;
	unsigned int flags;

	flags = LCD_CMD_FUNCTION_SET |
		((jhd->flags & LCD_FLAG_F) ? LCD_CMD_FONT_5X10_DOTS : 0) |
		((jhd->flags & LCD_FLAG_N) ? LCD_CMD_TWO_LINES : 0);

	pr_info("function-set: flags: 0x%x\n", flags);
	jhd->write_cmd(lcd, flags);
}

int jhd162a_redefine_char(struct charlcd *lcd, char *esc)
{
	return 0;
}
int jhd162a_cursor(struct charlcd *lcd, enum charlcd_onoff on)
{
	return 0;
}
int jhd162a_gotoxy(struct charlcd *lcd, unsigned int x, unsigned int y)
{
	struct jhd162a *jhd = lcd->drvdata;
	unsigned int addr;

	addr = x < 40 ? x : jhd->bwidth - 1;
	if (y & 1)
		addr += jhd->hwidth;

	jhd->write_cmd(lcd, LCD_CMD_SET_DDRAM_ADDR | addr);
	msleep_interruptible(1);

	return 0;
}

int jhd162a_home(struct charlcd *lcd)
{
	return jhd162a_gotoxy(lcd, 0, 0);
}

int jhd162a_clear_display(struct charlcd *lcd)
{
	struct jhd162a *jhd = lcd->drvdata;

	jhd->write_cmd(lcd, LCD_CMD_DISPLAY_CLEAR);
	msleep_interruptible(2);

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
	jhd->write_cmd(lcd, flags);
	return 0;
}

static int jhd162a_init_display(struct charlcd *lcd)
{
	struct jhd162a *jhd = lcd->drvdata;
	unsigned int init;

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

	msleep_interruptible(20); /* wait after power up */

	/* 8 bit mode */
	init = (LCD_CMD_FUNCTION_SET | LCD_CMD_DATA_LEN_8BITS) >> 4;

	jhd->write_cmd_raw(lcd, init);
	msleep_interruptible(10);

	jhd->write_cmd_raw(lcd, init);
	msleep_interruptible(1);

	jhd->write_cmd_raw(lcd, init);
	msleep_interruptible(1);

	/* function set - 4 bit mode */
	jhd->write_cmd_raw(lcd, LCD_CMD_FUNCTION_SET >> 4);
	msleep_interruptible(1);

	/* set font and lines */
	jhd162a_set_function(lcd);
	msleep_interruptible(1);

	jhd162a_display_mode(lcd);
	msleep_interruptible(1);

	/* entry mode set : increment, cursor shifting */
	jhd->write_cmd(lcd, LCD_CMD_ENTRY_MODE | LCD_CMD_CURSOR_INC);
	msleep_interruptible(1);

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
	charlcd_free(lcd);
}
