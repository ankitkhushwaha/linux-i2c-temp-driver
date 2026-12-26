# linux-temp-display-driver

Linux drivers for the **[LM75](assets/lm75.pdf)** I²C temperature sensor and the **[JHD162A](assets/HD44780.pdf)** 16x2 character LCD.

## Modules

| Build command | Module | What it does |
|---|---|---|
| `make` | `lm75_drv.ko` | LM75 hwmon driver |
| `make CONFIG_JHD162A_LCD=m` | `char_lcd_drv.ko` | JHD162A character LCD on `/dev/lcd` |
| `make CONFIG_JHD162A_LCD_TEMP=m` | `temp_display.ko` | Shows the LM75 temperature on the LCD, updated every second |

Enable only one option at a time.

## Driver Features

- Temperature reading in millidegrees Celsius
- Read/write over-temperature (TOS) and hysteresis (THYST) limits
- Shutdown control through `temp1_enable`
- Registers with the thermal subsystem (`HWMON_C_REGISTER_TZ`)
- regmap for the 16-bit registers; I2C SMBus byte calls for the 8-bit Configuration register
- JHD162A in 4-bit GPIO mode, through the kernel `charlcd` interface

## Hardware

The example device tree targets the BeagleBone Black, [linux-6.6.20-ti-rt-arm32-r3](https://github.com/beagleboard/linux/tree/v6.6.20-ti-arm32-r3).

### pin connection

![pins](assets/wiring.png)

### LM75

Connect VCC (3.3 V), GND, SDA (P9_20) and SCL (P9_19). SDA and SCL need pull-ups, which most breakout boards include. The I²C address is `0x48` to `0x4F`.

![lm75](assets/lm75.png)

```bash
make
sudo insmod lm75_drv.ko
echo lm75 0x48 | sudo tee /sys/bus/i2c/devices/i2c-2/new_device   # use your bus number
```

The `new_device` step is not needed if the sensor is in the device tree (`compatible = "maxim,lm75"`).

#### sysfs

Files appear under `/sys/class/hwmon/hwmonX/`:

| File | Access | Meaning |
|---|---|---|
| `temp1_input` | ro | Temperature (m°C) |
| `temp1_max` | rw | TOS limit (m°C), clamped to -55000..125000 |
| `temp1_max_hyst` | rw | THYST limit (m°C) |
| `temp1_enable` | rw | `1` = measuring, `0` = shutdown |

```bash
cat /sys/class/hwmon/hwmon0/temp1_input
echo 80000 | sudo tee /sys/class/hwmon/hwmon0/temp1_max
echo 0 | sudo tee /sys/class/hwmon/hwmon0/temp1_enable
```

### JHD162A Character LCD

![jhd162a](assets/jhd162a.jpeg)

| LCD pin | BeagleBone Black | GPIO |
|---|---|---|
| D4 | P8_45 | `gpio2_6` |
| D5 | P8_46 | `gpio2_7` |
| D6 | P8_43 | `gpio2_8` |
| D7 | P8_44 | `gpio2_9` |
| RS | P8_41 | `gpio2_10` |
| E | P8_42 | `gpio2_11` |
| RW | GND | the driver only writes |

Power the LCD as its datasheet says, and set contrast with a potentiometer on V0.

These P8 pins are shared with HDMI, so disable HDMI. They are also boot configuration pins: if the board does not boot, disconnect the LCD while powering on.

The kernel needs `CONFIG_CHARLCD` (selected by `CONFIG_HD44780`).

```bash
make CONFIG_JHD162A_LCD=m
sudo modprobe charlcd        # skip if built in
sudo insmod char_lcd_drv.ko
echo "Hello" | sudo tee /dev/lcd
```

### Temperature display

Needs the device tree nodes as [dtsi file](dts/am335x-boneblack.dtsi).

![temp-display](assets/lcd-temp-display.gif)

```bash
make CONFIG_JHD162A_LCD_TEMP=m
sudo insmod temp_display.ko
```

## Device tree

[`dts/am335x-boneblack.dtsi`](dts/am335x-boneblack.dtsi) describes the sensor, the LCD and the `temp-lcd` node that links them. Include it at the end of your board's `.dts`:

```dts
#include "am335x-boneblack.dtsi"
```

## Build and load

`make` builds against the running kernel. The LCD modules also include `charlcd.h` from `drivers/auxdisplay`, so they need the full kernel source, not only the headers package. Developed against Linux 6.6.

If the kernel's own `lm75` driver is loaded, remove it first (`sudo rmmod lm75`).

### Cross-compile

`make qemu` cross-compiles for ARM; edit `QEMUDIR` and `QEMU_CC` in the `Makefile` for your setup. To build a display module this way, add the option, for example `make qemu CONFIG_JHD162A_LCD_TEMP=m`.

## References

- [LM75 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/lm75.pdf)
- [Linux hwmon kernel API](https://docs.kernel.org/hwmon/hwmon-kernel-api.html)
- [auxdisplay](https://elixir.bootlin.com/linux/v7.4/source/drivers/auxdisplay)
- [HD44780 datasheet](assets/HD44780.pdf)

## Author
[Ankit Khushwaha](https://github.com/ankitkhushwaha)

## License
Licensed under the GNU General Public License v2.0 only. See [License](LICENSE).
