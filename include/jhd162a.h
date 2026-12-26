/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef __JHD162A_H__
#define __JHD162A_H__

struct charlcd;
struct device;

/* LCD flags */
#define LCD_FLAG_B		0x0004	/* Blink on */
#define LCD_FLAG_C		0x0008	/* Cursor on */
#define LCD_FLAG_D		0x0010	/* Display on */
#define LCD_FLAG_F		0x0020	/* Large font mode */
#define LCD_FLAG_N		0x0040	/* 2-rows mode */
#define LCD_FLAG_L		0x0080	/* Backlight enabled */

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

struct jhd162a {
	int bwidth;
	int hwidth;
	int datawidth;
	int display_width;
	int display_height;
	unsigned int flags;
	bool reinit;
	void (*write_data)(struct jhd162a *jhd, int data);
	void (*write_cmd)(struct jhd162a *jhd, int cmd);
	void (*write_cmd_raw)(struct jhd162a *jhd, int cmd);
	void *data;
};

int jhd162a_register(struct charlcd *lcd);
void jhd162a_unregister(struct charlcd *lcd);
int jhd162a_hw_init(struct device *dev, struct jhd162a **jhd);
void jhd162a_hw_deinit(struct jhd162a *jhd);


void jhd162a_set_function(struct jhd162a *jhd);
void jhd162a_display_mode(struct jhd162a *jhd);
void jhd162a_lcd_raw_print(struct jhd162a *jhd, int c);
void jhd162a_lcd_raw_string_print(struct jhd162a *jhd, char *msg, int len);
void jhd162a_lcd_raw_gotoxy(struct jhd162a *jhd, unsigned int x, unsigned int y);
void jhd162a_lcd_raw_clear_display(struct jhd162a *jhd);
void jhd162a_raw_init_display(struct jhd162a *jhd);

#endif  /* __JHD162A_H__ */
