# SPDX-License-Identifier: GPL-2.0
ifneq ($(KERNELRELEASE),)

CONFIG_JHD162A_LCD := n
CONFIG_JHD162A_LCD_TEMP := n

ccflags-y += -DDEBUG -I$(src)/include

ifeq ($(filter y m,$(CONFIG_JHD162A_LCD) $(CONFIG_JHD162A_LCD_TEMP)),)
	obj-m += lm75_drv.o
	lm75_drv-y := src/lm75.o
endif

obj-$(subst y,m,$(CONFIG_JHD162A_LCD)) += char_lcd_drv.o
char_lcd_drv-$(CONFIG_JHD162A_LCD) := src/jhd162a.o src/jhd162a_charlcd.o src/jhd162a_core.o
ccflags-$(subst m,y,$(CONFIG_JHD162A_LCD)) += -DCONFIG_JHD162A_LCD=1 -I$(srctree)/drivers/auxdisplay

obj-$(subst y,m,$(CONFIG_JHD162A_LCD_TEMP)) += temp_display.o
temp_display-$(CONFIG_JHD162A_LCD_TEMP) := src/temp_display.o src/lm75.o src/jhd162a.o src/jhd162a_core.o
ccflags-$(subst m,y,$(CONFIG_JHD162A_LCD_TEMP)) += -DCONFIG_JHD162A_LCD_TEMP=1 -I$(srctree)/drivers/auxdisplay

else
HOSTDIR := /lib/modules/$(shell uname -r)/build

QEMUDIR := /home/ankit/dev/linux-src/linux-6.6.20-ti-rt-arm32-r3/build-nov
QEMU_CC := /home/ankit/dev/qemu/arm-gnu-toolchain/bin/arm-none-linux-gnueabihf-
QEMU_ARCH := arm

modules:
	make -C $(HOSTDIR) M=$(PWD) modules

qemu:
	make ARCH=$(QEMU_ARCH) CROSS_COMPILE=$(QEMU_CC) -C $(QEMUDIR) M=$(PWD) modules

clean:
	make -C /lib/modules/$(shell uname -r)/build M=$(PWD) clean

endif
