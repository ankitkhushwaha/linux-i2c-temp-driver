# SPDX-License-Identifier: GPL-2.0
obj-m += lm75_drv.o
obj-m += lcd_drv.o

CONFIG_JHD162A ?= n

lm75_drv-y := core/lm75.o
lcd_drv-$(CONFIG_JHD162A) += core/jhd162a.o core/jhd162a_lcd.o

ccflags-y += -DDEBUG -I$(src)/include
ccflags-$(CONFIG_JHD162A) += -I$(srctree)/drivers/auxdisplay -DCONFIG_JHD162A=1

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
