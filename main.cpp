#include "mbed.h"
#include <cstdio>

/*
    TuxCore PSU Fan Controller
    Board: mbed LPC1768
    Framework: mbed-os / Keil Studio Cloud

    Hardware:
    - 80mm 4-pin PWM fan
    - P2N2222AG NPN transistor as open-collector PWM pull-down
    - 1.2k resistor from LPC1768 p21 to P2N2222AG base
    - 100k pulldown from P2N2222AG base to GND
    - DS18B20 temperature sensor on p15
    - MP1584EN buck: 24V -> 12V fan power
    - TSR 1-2450: 24V -> 5V LPC1768 power

    Wiring:
    Fan GND        -> Common GND
    Fan +12V       -> MP1584EN OUT+
    Fan Tach/RPM   -> Not used in V1
    Fan PWM        -> P2N2222AG collector

    P2N2222AG:
    LPC p21        -> 1.2k -> Base
    Base           -> 100k -> GND
    Emitter        -> Common GND
    Collector      -> Fan PWM blue wire

    DS18B20:
    VCC            -> LPC1768 3.3V OUT
    GND            -> Common GND
    DATA           -> LPC1768 p15
    4.7k pull-up   -> DATA to 3.3V

    Important:
    This code avoids printf float formatting.
    Some mbed builds print "%.0f" / "%.2f" literally unless float printf is enabled.
*/

// ------------------------------------------------------------
// Debug config
// ------------------------------------------------------------

#define DEBUG_SERIAL            1

/*
    Set to 1 if you want very noisy DS18B20 debug:
    - reset status
    - scratchpad dump
    - raw temperature
    Leave at 0 for normal use.
*/
#define DEBUG_VERBOSE_DALLAS    0

/*
    Set to 1 to test p21 PWM without using DS18B20.

    Because P2N2222AG inverts the PWM:
    Fan 25%  -> p21 duty 75% -> approx 2475 mV average
    Fan 50%  -> p21 duty 50% -> approx 1650 mV average
    Fan 75%  -> p21 duty 25% -> approx 825 mV average
    Fan 100% -> p21 duty 0%  -> approx 0 mV average
*/
#define FAN_PWM_TEST_MODE       0

// ------------------------------------------------------------
// Pin config
// ------------------------------------------------------------

#define FAN_PWM_PIN             p21
#define DS18B20_PIN             p15

// ------------------------------------------------------------
// Fan/temp config
// ------------------------------------------------------------

/*
    For an 80mm Arctic/Noctua-style PWM fan, 25% can be a bit low.
    35% is usually more stable and less start/stop-ish.
*/
static constexpr int FAN_MIN_PERCENT = 35;
static constexpr int FAN_MAX_PERCENT = 100;

/*
    Fan curve:
    - below 30C: minimum fan
    - 42C: medium fan
    - 55C: full fan
    - 65C: critical, force full fan
*/
static constexpr int TEMP_LOW_X10      = 300;  // 30.0C
static constexpr int TEMP_MID_X10      = 420;  // 42.0C
static constexpr int TEMP_HIGH_X10     = 550;  // 55.0C
static constexpr int TEMP_CRITICAL_X10 = 650;  // 65.0C

/*
    DS18B20 is set to 10-bit resolution.
    Conversion time is about 188ms.
    We use 200ms to be safe.
*/
static constexpr int DS18B20_CONVERSION_MS  = 200;

/*
    Extra delay after each completed measurement.
    Total loop time is roughly:
    DS18B20_CONVERSION_MS + TEMP_READ_INTERVAL_MS
    = ca. 350ms
*/
static constexpr int TEMP_READ_INTERVAL_MS = 150;

/*
    Fan ramp:
    - Ramp up faster for safety
    - Ramp down slower so it does not audibly step down
*/
static constexpr int FAN_RAMP_UP_STEP_PERCENT   = 2;
static constexpr int FAN_RAMP_DOWN_STEP_PERCENT = 1;

static constexpr int STARTUP_FULL_FAN_MS = 5000;

// ------------------------------------------------------------
// Hardware objects
// ------------------------------------------------------------

PwmOut fan_pwm(FAN_PWM_PIN);
DigitalInOut one_wire(DS18B20_PIN);
DigitalOut status_led(LED1);

// Current fan state
static int current_fan_percent = 100;
static int current_p21_duty_percent = 0;
static int current_p21_avg_mv = 0;

// Temperature filter state
static bool filtered_temp_valid = false;
static int filtered_temp_x10 = 0;

// ------------------------------------------------------------
// Helpers
// ------------------------------------------------------------

static int iabs_int(int value)
{
    return (value < 0) ? -value : value;
}

static void print_temp_x10(int temp_x10)
{
    printf("%d.%d", temp_x10 / 10, iabs_int(temp_x10 % 10));
}

static void debug_print_startup()
{
#if DEBUG_SERIAL
    printf("\r\n");
    printf("========================================\r\n");
    printf("TuxCore PSU Fan Controller starting...\r\n");
    printf("Board: mbed LPC1768\r\n");
    printf("Fan PWM pin: p21\r\n");
    printf("DS18B20 pin: p15\r\n");
    printf("PWM frequency: 25 kHz\r\n");
    printf("Transistor: P2N2222AG open-collector pull-down\r\n");
    printf("Base resistor: 1.2k\r\n");
    printf("Base pulldown: 100k\r\n");
    printf("DS18B20 resolution: 10-bit / fast mode\r\n");
    printf("Fan min: %d%%\r\n", FAN_MIN_PERCENT);
    printf("Ramp up step: %d%%\r\n", FAN_RAMP_UP_STEP_PERCENT);
    printf("Ramp down step: %d%%\r\n", FAN_RAMP_DOWN_STEP_PERCENT);
    printf("Debug print: integer only, no float printf\r\n");
    printf("========================================\r\n");
#endif
}

// ------------------------------------------------------------
// OneWire / DS18B20 low-level
// ------------------------------------------------------------

static void ow_drive_low()
{
    one_wire.output();
    one_wire = 0;
}

static void ow_release()
{
    one_wire.input();
    one_wire.mode(PullNone); // External 4.7k pull-up required
}

static int ow_read_pin()
{
    return one_wire.read();
}

static bool ow_reset()
{
    bool presence;

    ow_drive_low();
    wait_us(480);

    ow_release();
    wait_us(70);

    presence = (ow_read_pin() == 0);

    wait_us(410);

    return presence;
}

static void ow_write_bit(int bit)
{
    if (bit) {
        ow_drive_low();
        wait_us(6);
        ow_release();
        wait_us(64);
    } else {
        ow_drive_low();
        wait_us(60);
        ow_release();
        wait_us(10);
    }
}

static int ow_read_bit()
{
    int bit;

    ow_drive_low();
    wait_us(6);

    ow_release();
    wait_us(9);

    bit = ow_read_pin();

    wait_us(55);

    return bit;
}

static void ow_write_byte(uint8_t data)
{
    for (int i = 0; i < 8; i++) {
        ow_write_bit(data & 0x01);
        data >>= 1;
    }
}

static uint8_t ow_read_byte()
{
    uint8_t data = 0;

    for (int i = 0; i < 8; i++) {
        if (ow_read_bit()) {
            data |= (1U << i);
        }
    }

    return data;
}

static uint8_t ds18b20_crc8(const uint8_t *data, int len)
{
    uint8_t crc = 0;

    for (int i = 0; i < len; i++) {
        uint8_t inbyte = data[i];

        for (int j = 0; j < 8; j++) {
            uint8_t mix = (crc ^ inbyte) & 0x01;
            crc >>= 1;

            if (mix) {
                crc ^= 0x8C;
            }

            inbyte >>= 1;
        }
    }

    return crc;
}

/*
    Configure DS18B20 to 10-bit resolution.

    DS18B20 config register:
    9-bit  = 0x1F
    10-bit = 0x3F
    11-bit = 0x5F
    12-bit = 0x7F

    10-bit is plenty for fan control and much faster than 12-bit.
*/
static bool ds18b20_configure_10bit()
{
#if DEBUG_VERBOSE_DALLAS
    printf("DS18B20: configuring 10-bit resolution... ");
#endif

    if (!ow_reset()) {
#if DEBUG_VERBOSE_DALLAS
        printf("NO PRESENCE\r\n");
#endif
        return false;
    }

    // Skip ROM
    ow_write_byte(0xCC);

    // Write Scratchpad
    ow_write_byte(0x4E);

    // TH register
    ow_write_byte(75);

    // TL register
    ow_write_byte(70);

    // Config register: 10-bit
    ow_write_byte(0x3F);

#if DEBUG_VERBOSE_DALLAS
    printf("OK\r\n");
#endif

    return true;
}

/*
    Returns true if temperature is valid.
    temp_x10 is temperature in tenths of degrees C.
    Example:
    253 = 25.3C
*/
static bool ds18b20_read_temp_x10(int16_t *temp_x10)
{
    uint8_t scratchpad[9];

#if DEBUG_VERBOSE_DALLAS
    printf("DS18B20: reset before convert... ");
#endif

    if (!ow_reset()) {
#if DEBUG_VERBOSE_DALLAS
        printf("NO PRESENCE\r\n");
#endif
        return false;
    }

#if DEBUG_VERBOSE_DALLAS
    printf("OK\r\n");
#endif

    // Skip ROM
    ow_write_byte(0xCC);

    // Convert T
    ow_write_byte(0x44);

    // 10-bit conversion time is around 188ms
    ThisThread::sleep_for(DS18B20_CONVERSION_MS);

#if DEBUG_VERBOSE_DALLAS
    printf("DS18B20: reset before scratchpad read... ");
#endif

    if (!ow_reset()) {
#if DEBUG_VERBOSE_DALLAS
        printf("NO PRESENCE\r\n");
#endif
        return false;
    }

#if DEBUG_VERBOSE_DALLAS
    printf("OK\r\n");
#endif

    // Skip ROM
    ow_write_byte(0xCC);

    // Read scratchpad
    ow_write_byte(0xBE);

    for (int i = 0; i < 9; i++) {
        scratchpad[i] = ow_read_byte();
    }

#if DEBUG_VERBOSE_DALLAS
    printf("Scratchpad:");
    for (int i = 0; i < 9; i++) {
        printf(" %02X", scratchpad[i]);
    }
    printf("\r\n");
#endif

    uint8_t calculated_crc = ds18b20_crc8(scratchpad, 8);

    if (calculated_crc != scratchpad[8]) {
#if DEBUG_SERIAL
        printf("DS18B20 CRC ERROR | read CRC: %02X | calculated CRC: %02X\r\n",
               scratchpad[8],
               calculated_crc);
#endif
        return false;
    }

    int16_t raw = (int16_t)((scratchpad[1] << 8) | scratchpad[0]);

    // DS18B20 raw = temp * 16
    *temp_x10 = (int16_t)((raw * 10) / 16);

#if DEBUG_VERBOSE_DALLAS
    printf("DS18B20 RAW: %d | TEMP: ", raw);
    print_temp_x10(*temp_x10);
    printf(" C\r\n");
#endif

    return true;
}

// ------------------------------------------------------------
// Fan control
// ------------------------------------------------------------

static void fan_set_percent(int percent)
{
    if (percent < 0) {
        percent = 0;
    }

    if (percent > 100) {
        percent = 100;
    }

    /*
        P2N2222AG inverts the PWM signal.

        LPC p21 HIGH -> P2N2222 ON  -> fan PWM pulled LOW
        LPC p21 LOW  -> P2N2222 OFF -> fan PWM released HIGH by fan internal pull-up

        Therefore:
        Fan 100% = p21 duty 0%
        Fan 35%  = p21 duty 65%
    */

    int p21_duty_percent = 100 - percent;

    fan_pwm.write(p21_duty_percent / 100.0f);

    current_fan_percent = percent;
    current_p21_duty_percent = p21_duty_percent;
    current_p21_avg_mv = (p21_duty_percent * 3300) / 100;
}

static int interpolate_int(int x, int x0, int x1, int y0, int y1)
{
    if (x <= x0) {
        return y0;
    }

    if (x >= x1) {
        return y1;
    }

    return y0 + ((x - x0) * (y1 - y0)) / (x1 - x0);
}

static int fan_curve_from_temp_x10(int temp_x10)
{
    if (temp_x10 >= TEMP_CRITICAL_X10) {
        return FAN_MAX_PERCENT;
    }

    if (temp_x10 <= TEMP_LOW_X10) {
        return FAN_MIN_PERCENT;
    }

    if (temp_x10 <= TEMP_MID_X10) {
        // 30C -> 35%, 42C -> 60%
        return interpolate_int(
            temp_x10,
            TEMP_LOW_X10,
            TEMP_MID_X10,
            FAN_MIN_PERCENT,
            60
        );
    }

    if (temp_x10 <= TEMP_HIGH_X10) {
        // 42C -> 60%, 55C -> 100%
        return interpolate_int(
            temp_x10,
            TEMP_MID_X10,
            TEMP_HIGH_X10,
            60,
            FAN_MAX_PERCENT
        );
    }

    return FAN_MAX_PERCENT;
}

static int filter_temperature_x10(int new_temp_x10)
{
    if (!filtered_temp_valid) {
        filtered_temp_valid = true;
        filtered_temp_x10 = new_temp_x10;
        return filtered_temp_x10;
    }

    /*
        Light smoothing:
        75% old value, 25% new value.

        This reduces fan hunting from tiny DS18B20 jumps,
        but still reacts fast enough for PSU cooling.
    */
    filtered_temp_x10 = ((filtered_temp_x10 * 3) + new_temp_x10) / 4;

    return filtered_temp_x10;
}

static int ramp_fan_towards_target(int current, int target)
{
    if (target > current) {
        int next = current + FAN_RAMP_UP_STEP_PERCENT;

        if (next > target) {
            next = target;
        }

        return next;
    }

    if (target < current) {
        int next = current - FAN_RAMP_DOWN_STEP_PERCENT;

        if (next < target) {
            next = target;
        }

        if (next < FAN_MIN_PERCENT) {
            next = FAN_MIN_PERCENT;
        }

        return next;
    }

    return current;
}

// ------------------------------------------------------------
// PWM test mode
// ------------------------------------------------------------

static void run_pwm_test_mode()
{
#if FAN_PWM_TEST_MODE
    printf("\r\n");
    printf("PWM TEST MODE ENABLED\r\n");
    printf("DS18B20 is ignored in this mode.\r\n");
    printf("Fan cycles: 35%% -> 50%% -> 75%% -> 100%%\r\n");
    printf("Measure p21 against GND with multimeter:\r\n");
    printf("35%% fan  = p21 approx 2145 mV\r\n");
    printf("50%% fan  = p21 approx 1650 mV\r\n");
    printf("75%% fan  = p21 approx 825 mV\r\n");
    printf("100%% fan = p21 approx 0 mV\r\n");
    printf("\r\n");

    while (true) {
        fan_set_percent(35);
        printf("TEST | Fan: %d%% | p21 duty: %d%% | p21 avg: %d mV\r\n",
               current_fan_percent,
               current_p21_duty_percent,
               current_p21_avg_mv);
        ThisThread::sleep_for(5000ms);

        fan_set_percent(50);
        printf("TEST | Fan: %d%% | p21 duty: %d%% | p21 avg: %d mV\r\n",
               current_fan_percent,
               current_p21_duty_percent,
               current_p21_avg_mv);
        ThisThread::sleep_for(5000ms);

        fan_set_percent(75);
        printf("TEST | Fan: %d%% | p21 duty: %d%% | p21 avg: %d mV\r\n",
               current_fan_percent,
               current_p21_duty_percent,
               current_p21_avg_mv);
        ThisThread::sleep_for(5000ms);

        fan_set_percent(100);
        printf("TEST | Fan: %d%% | p21 duty: %d%% | p21 avg: %d mV\r\n",
               current_fan_percent,
               current_p21_duty_percent,
               current_p21_avg_mv);
        ThisThread::sleep_for(5000ms);
    }
#endif
}

// ------------------------------------------------------------
// Main
// ------------------------------------------------------------

int main()
{
    debug_print_startup();

    // DS18B20 pin idle state
    ow_release();

    // 25 kHz PWM for 4-pin PC fan
    fan_pwm.period_us(40); // 1 / 25000Hz = 40us

    // Safety startup
    fan_set_percent(100);
    status_led = 1;

#if DEBUG_SERIAL
    printf("Startup safety: fan 100%% for %d ms\r\n", STARTUP_FULL_FAN_MS);
#endif

    ThisThread::sleep_for(STARTUP_FULL_FAN_MS);

    // Configure DS18B20 to fast 10-bit mode
    if (ds18b20_configure_10bit()) {
#if DEBUG_SERIAL
        printf("DS18B20 configured to 10-bit resolution\r\n");
#endif
    } else {
#if DEBUG_SERIAL
        printf("DS18B20 config failed - continuing anyway, fan safety still active\r\n");
#endif
    }

    run_pwm_test_mode();

    while (true) {
        int16_t temp_x10_raw = 0;
        bool ok = ds18b20_read_temp_x10(&temp_x10_raw);

        if (!ok) {
            fan_set_percent(100);
            status_led = !status_led;

#if DEBUG_SERIAL
            printf("DS18B20 ERROR | Sensor missing/bad CRC | Fan forced to 100%%\r\n");
            printf("Check: p15, 4.7k pull-up, 3.3V, GND, sensor pinout, common GND\r\n");
#endif

            ThisThread::sleep_for(TEMP_READ_INTERVAL_MS);
            continue;
        }

        int temp_x10_filtered = filter_temperature_x10(temp_x10_raw);
        int curve_target = fan_curve_from_temp_x10(temp_x10_filtered);
        int next_fan = ramp_fan_towards_target(current_fan_percent, curve_target);

        fan_set_percent(next_fan);

        status_led = !status_led;

#if DEBUG_SERIAL
        printf("STATUS | Raw: ");
        print_temp_x10(temp_x10_raw);
        printf(" C | Filtered: ");
        print_temp_x10(temp_x10_filtered);
        printf(" C | Target: %d%% | Fan: %d%% | p21 duty: %d%% | p21 avg: %d mV\r\n",
               curve_target,
               current_fan_percent,
               current_p21_duty_percent,
               current_p21_avg_mv);
#endif

        ThisThread::sleep_for(TEMP_READ_INTERVAL_MS);
    }
}