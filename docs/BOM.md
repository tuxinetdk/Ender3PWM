# BOM — Bill of Materials

## Controller and sensors

| Qty | Part | Note |
|---:|---|---|
| 1 | mbed LPC1768 | Main controller |
| 1 | DS18B20 | Temperature sensor |
| 1 | 4.7kΩ resistor | Pull-up between DS18B20 DATA and 3.3V |

## Fan and power

| Qty | Part | Note |
|---:|---|---|
| 1 | 80 mm 4-pin PWM fan | Arctic / Noctua / similar |
| 1 | MP1584EN 3A buck converter | 24V → 12V fan supply |
| 1 | TSR 1-2450 | 24V → 5V controller supply |
| 1 | P2N2222AG | NPN transistor for PWM pull-down |
| 1 | 1.2kΩ resistor | LPC p21 → transistor base |
| 1 | 100kΩ resistor | Base pulldown to GND |

## 3D print / mounting

| Qty | Part | Note |
|---:|---|---|
| 1 | PSU cover with 80 mm fan mount | See `3D/` |
| 1 | 80 mm fan guard | See `3D/` |
| 4 | M3 screws | For fan mounting |
| 4 | M3 nuts / threaded inserts | Depends on the printed part |
| 1 | Heat shrink / insulation | For wiring |

## Recommended extras

| Part | Why |
|---|---|
| Multimeter | Adjust MP1584EN output to 12V |
| 0.5A–1A fuse | Optional fan/buck branch protection |
| Kapton tape | Mounting the DS18B20 |
| Thermal tape | Sensor contact to PSU heatsink/case |
