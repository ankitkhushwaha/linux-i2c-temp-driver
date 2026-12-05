# linux-i2c-temp-driver

Linux hwmon driver for the **LM75** I²C temperature sensor.
[Datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/lm75.pdf) · GPL-2.0 · work in progress

![lm75](assets/lm75.png)

## Features

- Temperature reading in millidegrees Celsius
- Read/write over-temperature (TOS) and hysteresis (THYST) limits
- Shutdown control through `temp1_enable`
- Registers with the thermal subsystem (`HWMON_C_REGISTER_TZ`)
- regmap for the 16-bit registers; I2C SMBus byte calls for the 8-bit Configuration register

## sysfs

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

## Hardware

Connect VCC (3.3 V), GND, SDA and SCL. SDA and SCL need pull-ups, which most breakout boards include. The I²C address is `0x48` to `0x4F`.

Breakout headers are often unlabeled and differ between sellers, so check the pin order with a multimeter first.

## Build and load

```bash
make                       # builds lm75_drv.ko against the running kernel
sudo insmod lm75_drv.ko
echo lm75 0x48 | sudo tee /sys/bus/i2c/devices/i2c-2/new_device   # use your bus number
```

Or with a device tree node (`compatible = "analog,lm75"`):

```dts
&i2c2 {
	temperature-sensor@48 {
		compatible = "analog,lm75";
		reg = <0x48>;
	};
};
```

`make qemu` cross-compiles; edit `QEMUDIR` and `QEMU_CC` in the `Makefile` for your setup.

## References

- [LM75 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/lm75.pdf)
- [Linux hwmon kernel API](https://docs.kernel.org/hwmon/hwmon-kernel-api.html)

## Author
[Ankit Khushwaha](https://github.com/ankitkhushwaha)

## License
Licensed under the GNU General Public License v2.0 only. See [License](LICENSE).
