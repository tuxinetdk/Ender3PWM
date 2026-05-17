# Build and Flash

## Requirements

Install:

- Python
- Git
- CMake
- Ninja
- ARM GNU Embedded Toolchain
- mbed-tools

Windows example:

```powershell
winget install Ninja-build.Ninja
winget install Kitware.CMake
winget install -e --id Arm.GnuArmEmbeddedToolchain
py -m pip install --upgrade pip
py -m pip install mbed-tools
```

Close PowerShell and open it again after installation.

---

## Test tools

```powershell
ninja --version
cmake --version
arm-none-eabi-gcc --version
mbed-tools --version
```

---

## Build

Run from the repository folder:

```powershell
cd C:\Users\thoma\Downloads\Ender3PWM
mbed-tools compile -m LPC1768 -t GCC_ARM
```

---

## Find the `.bin` file

```powershell
Get-ChildItem -Recurse -Filter *.bin
```

Copy the `.bin` file to the MBED drive.

---

## Serial debug

If Windows creates a COM port:

```text
Tera Term
→ Serial
→ COMx
```

Start with:

```text
9600 baud
8 data bits
No parity
1 stop bit
No flow control
```

If you changed the code to another baud rate, use that instead.

---

## Typical debug output

```text
TuxCore PSU Fan Controller starting...
Startup safety: fan 100% for 5000 ms
DS18B20 configured to 10-bit resolution
STATUS | Raw: 24.8 C | Filtered: 24.8 C | Target: 35% | Fan: 35% | p21 duty: 65% | p21 avg: 2145 mV
```
