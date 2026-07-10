/**
 * @file io_ntc_demo.c
 * @brief io_ntc 最小演示（阻值按 Ω：fixed=100000、r0=100000）
 *
 * @details
 * 与 io_ntc.h 默认配置一致（IO_NTC_USE_DOUBLE=0，单精度），勿单独改精度宏。
 * 演示上拉分压接法，验证 25°C 和 41.286°C 两个采样点及错误码诊断。
 * @note Encoding for Chinese Comments :UTF8 (no BOM)
 *
 * @author linzhiwei(zevonlin)
 * @email  zevonlin@gmail.com
 * @date 2026-07-10
 * @version 1.7.0
 *
 * @copyright Copyright (c) 2026 linzhiwei(zevonlin)
 * @license   SPDX-License-Identifier: Apache-2.0
 *
 * @see https://github.com/zevonlin
 *
 * Change Logs:
 * Date           Author       Notes                            version
 * 2026-07-10     linzhiwei    阻值改为 Ω（100kΩ=100000），对齐库单位约定         v1.7.0
 * 2026-06-24     linzhiwei    适配 create 返回错误码，检查初始化结果             v1.6.0
 * 2026-06-24     linzhiwei    防御性初始化结构体（MISRA 9.1 / ISO 26262）     v1.4.0
 * 2026-06-24     linzhiwei    适配错误码返回模式，提取 io_ntc_demo_init_obj        v1.3.0
 * 2026-06-24     linzhiwei    适配 io_ntc_get_last_error 返回枚举类型               v1.2.1
 * 2026-06-24     linzhiwei    新增错误诊断码演示及故障验证用例               v1.2.0
 * 2026-06-24     linzhiwei    补全Doxygen、修复MISRA违规                 v1.1.0
 * 2026-06-24     linzhiwei    补齐 Doxygen 合规，修复变量命名            v1.0.0
 */

#include "io_ntc.h"

#include <math.h>
#include <stdio.h>

#define IO_NTC_DEMO_SUPPLY_MV     (3300U)
#define IO_NTC_DEMO_R_OHM         (100000U) /* 100 kΩ */
#define IO_NTC_DEMO_BETA          (3990U)
#define IO_NTC_DEMO_T0_C          (25)
#define IO_NTC_DEMO_EPS_C         (0.05f)

/** @brief 演示用的公用 NTC 配置模板 */
static const io_ntc_config_t demo_cfg = {
    .wire_mode         = IO_NTC_WIRE_MODE_PULLUP,
    .supply_voltage_mv = IO_NTC_DEMO_SUPPLY_MV,
    .fixed_resistor_ohm = IO_NTC_DEMO_R_OHM,
    .r0                = IO_NTC_DEMO_R_OHM,
    .b                 = IO_NTC_DEMO_BETA,
    .t0                = IO_NTC_DEMO_T0_C,
};

static io_ntc_real_t demo_adc_mv;

/**
 * @brief 注入 ADC 电压（mV）
 */
static io_ntc_real_t io_ntc_demo_adc_read(void *user_data)
{
    (void)user_data;
    return demo_adc_mv;
}

/**
 * @brief 单点采样并核对期望温度，通过返回 0
 * @param adc_mv 注入的模拟 ADC 电压值，单位 mV
 * @param expect_c 期望的 NTC 温度值，单位 °C
 * @return 0 表示测试通过（误差在允许范围内）；-1 表示测试失败
 */
static int io_ntc_demo_run_case(io_ntc_real_t adc_mv, io_ntc_real_t expect_c)
{
    io_ntc_t       obj = {0};
    io_ntc_real_t  temp_c;
    io_ntc_real_t  diff;
    io_ntc_error_t err;

    demo_adc_mv = adc_mv;
    {
        io_ntc_error_t init_err = io_ntc_create(&obj, &demo_cfg, io_ntc_demo_adc_read, NULL);
        if (init_err != IO_NTC_ERROR_NONE) {
            printf("  error: create failed code=%u\n", (unsigned int)init_err);
            return -1;
        }
    }

    err = io_ntc_get_temp_c(&obj, &temp_c);
    if (err != IO_NTC_ERROR_NONE) {
        printf("  error: code=%u\n", (unsigned int)err);
        return -1;
    }

    diff = IO_NTC_FABS(temp_c - expect_c);

    printf("adc_mv=%.0f expect=%.3f io_ntc=%.3f diff=%.4f\n",
           (double)adc_mv,
           (double)expect_c,
           (double)temp_c,
           (double)diff);

    return (diff > IO_NTC_DEMO_EPS_C) ? -1 : 0;
}

/**
 * @brief 演示入口：运行采样点测试及故障诊断验证，全部通过返回 0
 */
int main(void)
{
    int fail = 0;

    if (io_ntc_demo_run_case((io_ntc_real_t)1650.0f, (io_ntc_real_t)25.0f) != 0) { fail = 1; }
    if (io_ntc_demo_run_case((io_ntc_real_t)1100.0f, (io_ntc_real_t)41.286f) != 0) { fail = 1; }

    /* 演示故障诊断码：注入非法 ADC 电压，验证错误码可正确区分故障类型 */
    {
        io_ntc_t       err_test = {0};
        io_ntc_real_t  unused_temp;
        io_ntc_error_t err;

        io_ntc_create(&err_test, &demo_cfg, io_ntc_demo_adc_read, NULL);
        /* 演示注入：合法配置不会失败，仅关注后续 get_temp_c 的错误码 */ 
        demo_adc_mv = (io_ntc_real_t)0.0f;
        err = io_ntc_get_temp_c(&err_test, &unused_temp);

        printf("err_demo: adc_mv=0 err=%u (expect %u)\n",
               (unsigned int)err,
               (unsigned int)IO_NTC_ERROR_ADC_LOW);
        if (err != IO_NTC_ERROR_ADC_LOW) { fail = 1; }
    }

    if (fail == 0) {
        printf("io_ntc_demo: pass\n");
        return 0;
    }

    printf("io_ntc_demo: fail\n");
    return 1;
}
