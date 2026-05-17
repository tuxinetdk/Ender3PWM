# Troubleshooting

## DS18B20 ERROR

If you see:

```text
DS18B20 ERROR | Sensor missing/bad CRC
```

Check:

- DATA is connected to `p15`
- DS18B20 is powered from LPC1768 3.3V
- GND is common
- 4.7kΩ pull-up between DATA and 3.3V
- Sensor pinout is correct

---

## Fan does not spin

Check:

- MP1584EN OUT+ is adjusted to approximately 12V
- Fan GND goes to common GND
- Fan pin 1 and pin 2 are correctly identified
- Fan receives constant 12V
- PWM wire is not connected to 12V

---

## Fan always runs at 100%

Possible causes:

- P2N2222AG collector/base/emitter are swapped
- p21 is not connected to the base through 1.2kΩ
- 100kΩ pulldown is missing
- Fan PWM pin is incorrectly identified
- Firmware is in sensor error fail-safe mode

---

## Debug prints `%.0f` or `%.2f`

Mbed minimal printf does not always print floats.  
Use integer debug instead:

```text
p21 duty: 65%
p21 avg: 2145 mV
```

---

## MBED appears but no COM port

This can happen with older mbed LPC1768 boards.

Options:

- Install the mbed Windows serial driver
- Try another USB cable
- Use a USB-TTL adapter on a UART for debug
- Continue without serial and use LED/multimeter testing

---

## Test p21 PWM with a multimeter

Set `FAN_PWM_TEST_MODE` to `1` in `main.cpp`.

Expected values:

| Fan target | p21 average |
|---:|---:|
| 35% | 2145 mV |
| 50% | 1650 mV |
| 75% | 825 mV |
| 100% | 0 mV |

Note: p21 is inverted by the P2N2222AG.
