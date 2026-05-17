# Wiring

## Overview

```text
P360W24 PSU +24V
├─ MP1584EN IN+
└─ TSR 1-2450 IN+

P360W24 PSU GND
├─ MP1584EN IN-
├─ TSR 1-2450 IN-
└─ Common GND
```

---

## MP1584EN — 12V fan supply

The MP1584EN is used **only** for the fan's 12V supply.

| MP1584EN | Connects to |
|---|---|
| IN+ | PSU +24V |
| IN- | PSU GND |
| OUT+ | Fan +12V |
| OUT- | Common GND |

⚠️ Adjust the MP1584EN output to approximately **12.0V** before connecting the fan.

---

## TSR 1-2450 — 5V LPC1768 supply

The TSR 1-2450 is used **only** to power the LPC1768.

| TSR 1-2450 | Connects to |
|---|---|
| IN+ | PSU +24V |
| IN- | PSU GND |
| +5V OUT | LPC1768 VIN / 5V input |
| GND | Common GND |

⚠️ TSR 1-2450 +5V must not be connected to the fan PWM line, transistor base or directly to GND.

---

## Fan pinout

Standard 4-pin PWM fan:

| Pin | Function | Connects to |
|---:|---|---|
| 1 | GND | Common GND |
| 2 | +12V | MP1584EN OUT+ |
| 3 | Tach/RPM | Not used in V1 |
| 4 | PWM | P2N2222AG collector |

If all wires are black, use the connector pin position — not the wire color.

---

## P2N2222AG PWM driver

| P2N2222AG | Connects to |
|---|---|
| Base | LPC1768 p21 via 1.2kΩ |
| Base | 100kΩ to GND |
| Collector | Fan PWM |
| Emitter | Common GND |

The PWM signal is inverted:

| Fan target | p21 duty |
|---:|---:|
| 35% | 65% |
| 50% | 50% |
| 75% | 25% |
| 100% | 0% |

---

## DS18B20

| DS18B20 | Connects to |
|---|---|
| VCC | LPC1768 3.3V |
| DATA | LPC1768 p15 |
| GND | Common GND |
| Pull-up | 4.7kΩ between DATA and 3.3V |

---

## Common GND

All low-voltage grounds must be connected together:

- PSU GND
- MP1584EN GND
- TSR 1-2450 GND
- LPC1768 GND
- DS18B20 GND
- P2N2222AG emitter
- Fan GND
