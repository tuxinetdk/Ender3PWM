# KiCad

This project can be documented in KiCad with:

- LPC1768 module symbol + footprint
- MP1584EN module
- TSR 1-2450
- DS18B20
- P2N2222AG
- 4-pin fan connector
- resistors

## Recommended KiCad structure

```text
hardware/
└─ kicad/
   ├─ psu-fan-controller.kicad_pro
   ├─ psu-fan-controller.kicad_sch
   ├─ psu-fan-controller.kicad_pcb
   └─ libs/
      ├─ symbols/
      └─ footprints/
```

## Recommended net names

Use clear net names:

```text
+24V
+12V_FAN
+5V_LPC
+3V3
GND
FAN_PWM
DS18B20_DATA
```

## Important

Keep the low-voltage section isolated from the mains side.  
This project should only connect to the PSU 24V DC output, not the AC side.
