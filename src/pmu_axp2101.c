#include "pmu_axp2101.h"
#include <stdint.h>
#include <stdio.h>
#include "esp_log.h"
#include "i2c_bus.h"

#define AXP_ADDR 0x34
#define AXP_CHIP_ID 0x4A

// Registers (AXP2101 datasheet)
#define REG_STATUS1 0x00     // bit5 VBUS good, bit3 battery present
#define REG_STATUS2 0x01     // bits 6:5 battery current direction, 2:0 charger state
#define REG_CHIP_ID 0x03
#define REG_ADC_EN 0x30      // bit0 battery voltage measurement
#define REG_VBAT_H 0x34      // 14-bit battery voltage in mV
#define REG_DCDC_EN 0x80     // bits 0..4: DC1..DC5
#define REG_DC1_V 0x82       // 1500 mV + 100 mV per step
#define REG_LDO_EN0 0x90     // ALDO1..4, BLDO1..2, CPUSLDO, DLDO1
#define REG_LDO_EN1 0x91     // bit0 DLDO2
#define REG_ALDO1_V 0x92     // ALDO1..4 then BLDO1..2: 500 mV + 100 mV per step
#define REG_BAT_PCT 0xA4     // fuel gauge, 0..100 %

static const char *TAG = "axp2101";

static int reg(uint8_t r)
{
    uint8_t v;
    return i2c_reg_read(AXP_ADDR, r, &v, 1) ? v : -1;
}

bool pmu_log_status(void)
{
    int id = reg(REG_CHIP_ID);
    if (id < 0) {
        ESP_LOGE(TAG, "not answering at 0x%02X", AXP_ADDR);
        return false;
    }
    if (id != AXP_CHIP_ID) ESP_LOGW(TAG, "unexpected chip id 0x%02X", id);

    int s1 = reg(REG_STATUS1), s2 = reg(REG_STATUS2);
    static const char *const charger[] = {"trickle", "pre-charge", "constant current", "constant voltage",
                                          "done", "not charging", "?", "?"};
    ESP_LOGI(TAG, "USB %s, battery %s, charger: %s", (s1 >> 5) & 1 ? "yes" : "no",
             (s1 >> 3) & 1 ? "present" : "absent", charger[s2 & 7]);
    if ((s1 >> 3) & 1) {
        uint8_t v[2];
        if ((reg(REG_ADC_EN) & 1) && i2c_reg_read(AXP_ADDR, REG_VBAT_H, v, 2))
            ESP_LOGI(TAG, "battery %d mV, %d %%", ((v[0] & 0x3F) << 8) | v[1], reg(REG_BAT_PCT));
        else
            ESP_LOGI(TAG, "battery %d %% (voltage ADC off)", reg(REG_BAT_PCT));
    }

    int dc = reg(REG_DCDC_EN), ldo = reg(REG_LDO_EN0), ldo1 = reg(REG_LDO_EN1);
    ESP_LOGI(TAG, "DC1 %s %d mV, DC2..5 enabled mask 0x%X", dc & 1 ? "on" : "off",
             1500 + (reg(REG_DC1_V) & 0x1F) * 100, (dc >> 1) & 0xF);
    static const char *const ldos[] = {"ALDO1", "ALDO2", "ALDO3", "ALDO4", "BLDO1", "BLDO2"};
    for (int i = 0; i < 6; i++)
        ESP_LOGI(TAG, "%s %s %d mV", ldos[i], (ldo >> i) & 1 ? "on " : "off",
                 500 + (reg(REG_ALDO1_V + i) & 0x1F) * 100);
    ESP_LOGI(TAG, "CPUSLDO %s, DLDO1 %s, DLDO2 %s", (ldo >> 6) & 1 ? "on" : "off", (ldo >> 7) & 1 ? "on" : "off",
             ldo1 & 1 ? "on" : "off");
    return true;
}

// Constant charge current, REG 62h bits 4:0: 0x08 = 200 mA. The board comes charging at 400 mA, about
// 2C for its battery (a full charge counted about 200 mAh on 26/11/2026): 1C heats and wears it less
#define CHARGE_ICC 0x08

void pmu_charger_init(void)
{
    // REG 18h bit 1: battery charger on. The AXP2101 keeps its registers while it has the battery, so
    // a measurement that stops the charger ("battest") and is cut short by a reset or a flash would
    // leave the watch unable to charge until the battery is unplugged. Nothing else turns it off
    int v = reg(0x18);
    if (v >= 0 && !(v & 0x02)) {
        ESP_LOGW(TAG, "charger was off (18h = 0x%02X): turning it on", v);
        i2c_reg_write(AXP_ADDR, 0x18, (uint8_t)(v | 0x02));
    }
    int icc = reg(0x62);
    if (icc >= 0 && (icc & 0x1F) != CHARGE_ICC) i2c_reg_write(AXP_ADDR, 0x62, (uint8_t)((icc & ~0x1F) | CHARGE_ICC));
}

int pmu_power_on_source(void) { return reg(0x20); }

void pmu_power_off(void)
{
    // REG 10h "PMU common configuration", bit 0: software power off. Everything but the RTC loses
    // power; the PWR key (or plugging in) starts the watch again
    int v = reg(0x10);
    if (v < 0) v = 0;
    i2c_reg_write(AXP_ADDR, 0x10, (uint8_t)(v | 0x01));
}

// The PWR key. The AXP2101 latches its edges in IRQ status 2 (49h) when they are enabled in 41h:
// bit0 positive edge (released), bit1 negative edge (pressed), bit2 long press, bit3 short press.
// Writing 1 clears a bit. Its IRQ line is not used: the main loop polls (pmu_pwrkey_poll), after
// the touch read, because an AXP2101 read just before it made nearly every touch read fail.
#define REG_PKEY_TIME 0x27   // bits 3:2 hold-to-cut-power time: 4, 6, 8 or 10 s
#define REG_IRQ_EN2 0x41
#define REG_IRQ_ST2 0x49

void pmu_pwrkey_init(void)
{
    // The watch shuts down cleanly after holding the key 3 s (main.c); the PMU's own cut, which
    // loses whatever was not saved, moves to 10 s and stays only as a last resort for a frozen watch
    int t = reg(REG_PKEY_TIME);
    if (t >= 0) i2c_reg_write(AXP_ADDR, REG_PKEY_TIME, (uint8_t)(t | 0x0C));
    int en = reg(REG_IRQ_EN2);
    if (en >= 0) i2c_reg_write(AXP_ADDR, REG_IRQ_EN2, (uint8_t)(en | 0x8F));  // the key and USB plugged in
    i2c_reg_write(AXP_ADDR, REG_IRQ_ST2, 0x8F);  // forget what happened before
}

int pmu_pwrkey_poll(void)
{
    int st = reg(REG_IRQ_ST2);
    if (st <= 0) return 0;
    st &= 0x8F;
    if (st) i2c_reg_write(AXP_ADDR, REG_IRQ_ST2, (uint8_t)st);
    return st;
}

int pmu_reg(int r) { return reg((uint8_t)r); }

bool pmu_reg_write(int r, int v) { return i2c_reg_write(AXP_ADDR, (uint8_t)r, (uint8_t)v); }

int pmu_vbat_raw(void)
{
    uint8_t v[2];
    return i2c_reg_read(AXP_ADDR, REG_VBAT_H, v, 2) ? ((v[0] & 0x3F) << 8) | v[1] : -1;
}

void pmu_diag(void)
{
    // AXP2101 datasheet: 0x15 input voltage limit (3.88 V + 80 mV/step), 0x16 input current limit
    // (100/500/900/1000/1500/2000 mA), 0x24 system power-off voltage (2.6 V + 100 mV/step),
    // 0x61 pre-charge current (25 mA/step), 0x62 constant charge current (25 mA/step up to 200 mA,
    // then 100 mA/step from 300 mA), 0x63 termination (25 mA/step), 0x64 charge voltage
    static const int IIN[] = {100, 500, 900, 1000, 1500, 2000, -1, -1};
    static const char *const CV[] = {"?", "4.0 V", "4.1 V", "4.2 V", "4.35 V", "4.4 V", "?", "?"};
    int r15 = reg(0x15), r16 = reg(0x16), r24 = reg(0x24), r61 = reg(0x61), r62 = reg(0x62), r63 = reg(0x63),
        r64 = reg(0x64), s1 = reg(REG_STATUS1), s2 = reg(REG_STATUS2), r18 = reg(0x18);
    int icc = r62 & 0x1F;
    int icc_ma = icc <= 8 ? icc * 25 : icc <= 16 ? 200 + (icc - 8) * 100 : -1;
    printf("pmudiag in_v_limit=%d mV in_i_limit=%d mA poweroff=%d mV precharge=%d mA charge=%d mA (0x%02X) term=%d mA cv=%s "
           "charger_en=%d status1=0x%02X status2=0x%02X\n",
           3880 + (r15 & 0x0F) * 80, IIN[r16 & 7], 2600 + (r24 & 7) * 100, (r61 & 0x0F) * 25, icc_ma, r62, (r63 & 0x0F) * 25,
           CV[r64 & 7], (r18 >> 1) & 1, s1, s2);
}

bool pmu_battery(pmu_battery_t *b)
{
    int s1 = reg(REG_STATUS1), s2 = reg(REG_STATUS2);
    if (s1 < 0 || s2 < 0) return false;
    b->usb = (s1 >> 5) & 1;
    b->present = (s1 >> 3) & 1;
    b->charging = ((s2 >> 5) & 3) == 1;  // battery current direction: 01 = charging
    b->percent = b->mv = -1;
    if (b->present) {
        int pct = reg(REG_BAT_PCT);
        if (pct >= 0 && pct <= 100) b->percent = pct;
        uint8_t v[2];
        if ((reg(REG_ADC_EN) & 1) && i2c_reg_read(AXP_ADDR, REG_VBAT_H, v, 2)) b->mv = ((v[0] & 0x3F) << 8) | v[1];
    }
    return true;
}
