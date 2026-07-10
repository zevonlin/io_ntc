/**
 * @file io_ntc.c
 * @brief NTC 热敏电阻温度采集 — Beta 模型算法实现
 *
 * @details
 * 实现三层纯函数管线：
 *   1. io_ntc_adc_mv_to_resistance — ADC 电压 → NTC 阻值（分压/恒流物理模型）
 *   2. io_ntc_resistance_to_temp   — NTC 阻值 → 温度（Beta 模型）
 *   3. io_ntc_get_temp_c           — 编排层，调用回调、调度子函数、处理错误
 * 所有子函数返回 io_ntc_error_t，结果通过输出参数传递。
 * 配置字段统一通过 obj->cfg 访问，与运行时状态（read_adc、user_data）分离。
 * @note Encoding for Chinese Comments :UTF8 (no BOM)
 *
 * @author linzhiwei(zevonlin)
 * @email  zevonlin@gmail.com
 * @date 2026-07-10
 * @version 1.0.0
 *
 * @copyright Copyright (c) 2026 linzhiwei(zevonlin)
 * @license   SPDX-License-Identifier: Apache-2.0
 *
 * @see https://github.com/zevonlin
 *
 * Change Logs:
 * Date           Author       Notes                                           version
 * 2026-07-10     linzhiwei    架构重构；r0 形参改为 uint32_t（支持 Ω 大阻值） v1.0.0
 * 2026-05-29     linzhiwei    首次发布                                        v0.9.0
 */

#include "io_ntc/io_ntc.h"

#include <math.h>

#if IO_NTC_USE_DOUBLE
#define IO_NTC_LOG           log
#define IO_NTC_ONE           (1.0)
#define IO_NTC_ZERO          (0.0)
#define IO_NTC_KELVIN_OFFSET (273.15)
#define IO_NTC_ADC_MARGIN_MV (5.0)
#define IO_NTC_EXCITE_MIN_MA (1e-6)
#else
#define IO_NTC_LOG           logf
#define IO_NTC_ONE           (1.0f)
#define IO_NTC_ZERO          (0.0f)
#define IO_NTC_KELVIN_OFFSET (273.15f)
#define IO_NTC_ADC_MARGIN_MV (5.0f)
#define IO_NTC_EXCITE_MIN_MA (1e-6f)
#endif

#if IO_NTC_USE_USER_DATA
#define IO_NTC_ADC_READ(obj) ((obj)->read_adc((obj)->user_data))
#else
#define IO_NTC_ADC_READ(obj) ((obj)->read_adc(NULL))
#endif

/**
 * @brief 按 wire_mode 将 ADC 电压换算为 NTC 阻值
 * @param obj NTC 对象指针（只读），包含采样配置参数
 * @param adc_voltage_mv ADC 电压值，单位 mV
 * @param out_r 输出 NTC 阻值，单位与 fixed_resistor_ohm、r0 一致（kΩ 或 Ω）
 * @return IO_NTC_ERROR_NONE 成功；其他值表示具体故障原因
 */
static io_ntc_error_t io_ntc_adc_mv_to_resistance (const io_ntc_t* obj, io_ntc_real_t adc_voltage_mv, io_ntc_real_t* out_r)
{
    /* ADC 电压过低，可能是采样失败或接线错误 */
    if (adc_voltage_mv < IO_NTC_ADC_MARGIN_MV) {
        return IO_NTC_ERROR_ADC_LOW;
    }

    switch (obj->cfg.wire_mode) {
#if IO_NTC_ENABLE_WIRE_PULLUP
        case IO_NTC_WIRE_MODE_PULLUP:
            if ( (obj->cfg.supply_voltage_mv == 0U) || (obj->cfg.fixed_resistor_ohm == 0U)) {
                return IO_NTC_ERROR_PARAM_ZERO;
            }
            /* NTC 开路或顶到 VCC */
            if (adc_voltage_mv >= ((io_ntc_real_t)obj->cfg.supply_voltage_mv - IO_NTC_ADC_MARGIN_MV)) {
                return IO_NTC_ERROR_ADC_HIGH;
            }
            /* Rt = Vadc * Rfixed / (Vcc - Vadc)，单位与 Rfixed 一致 */
            *out_r = adc_voltage_mv * (io_ntc_real_t)obj->cfg.fixed_resistor_ohm
                     / ((io_ntc_real_t)obj->cfg.supply_voltage_mv - adc_voltage_mv);
            return IO_NTC_ERROR_NONE;
#endif
#if IO_NTC_ENABLE_WIRE_PULLDOWN
        case IO_NTC_WIRE_MODE_PULLDOWN:
            if ( (obj->cfg.supply_voltage_mv == 0U) || (obj->cfg.fixed_resistor_ohm == 0U)) {
                return IO_NTC_ERROR_PARAM_ZERO;
            }
            /* NTC 开路或顶到 VCC */
            if (adc_voltage_mv >= ((io_ntc_real_t)obj->cfg.supply_voltage_mv - IO_NTC_ADC_MARGIN_MV)) {
                return IO_NTC_ERROR_ADC_HIGH;
            }
            /* Rt = Rfixed * (Vcc - Vadc) / Vadc，单位与 Rfixed 一致 */
            *out_r = (io_ntc_real_t)obj->cfg.fixed_resistor_ohm
                     * ((io_ntc_real_t)obj->cfg.supply_voltage_mv - adc_voltage_mv)
                     / adc_voltage_mv;
            return IO_NTC_ERROR_NONE;
#endif
#if IO_NTC_ENABLE_WIRE_EXCITE_I
        case IO_NTC_WIRE_MODE_EXCITE_I:
            /* 避免除以零电流 */
            if (obj->cfg.excite_current_ma <= IO_NTC_EXCITE_MIN_MA) {
                return IO_NTC_ERROR_PARAM_ZERO;
            }
            /* Rt = Vadc(mV)/I(mA) 物理量为 Ω；若 r0 按 kΩ 计数须换算到同单位 */
            *out_r = adc_voltage_mv / obj->cfg.excite_current_ma;
            return IO_NTC_ERROR_NONE;
#endif
        default:
            break;
    }

    return IO_NTC_ERROR_WIRE_MODE_INVALID;
}

/**
 * @brief 按 Beta 模型将 NTC 阻值换算为摄氏温度
 * @param rt NTC 阻值（浮点），单位与 r0 一致（kΩ 或 Ω）
 * @param r0 参考温度下阻值 R0，来自 NTC 数据手册，典型值如 10000（Ω）或 10（kΩ）
 * @param beta_ntc Beta 系数 B，来自 NTC 数据手册，典型值如 3950
 * @param t0 参考温度 T0（°C），均为整数规格，如 25
 * @param out_temp 输出温度值（°C）
 * @return IO_NTC_ERROR_NONE 成功；其他值表示具体故障原因
 */
static io_ntc_error_t io_ntc_resistance_to_temp (io_ntc_real_t  rt,
                                                 uint32_t       r0,
                                                 uint16_t       beta_ntc,
                                                 int8_t         t0,
                                                 io_ntc_real_t* out_temp)
{
    io_ntc_real_t inv_temp_kelvin = IO_NTC_ZERO;
    io_ntc_real_t ratio           = IO_NTC_ZERO;

    if ( (rt <= 0) || (r0 == 0U) || (beta_ntc == 0U)) {
        return IO_NTC_ERROR_RESISTANCE_INVALID;
    }

    ratio = rt / r0;
    if (ratio <= 0) {
        return IO_NTC_ERROR_CALC_OVERFLOW;
    }

    /* 1/T = 1/T0 + (1/B) * ln(Rt/R0) */
    inv_temp_kelvin = IO_NTC_LOG (ratio) / beta_ntc;
    inv_temp_kelvin += IO_NTC_ONE / (t0 + IO_NTC_KELVIN_OFFSET);
    if (inv_temp_kelvin <= 0) {
        return IO_NTC_ERROR_CALC_OVERFLOW;
    }

    *out_temp = (IO_NTC_ONE / inv_temp_kelvin) - IO_NTC_KELVIN_OFFSET;
    return IO_NTC_ERROR_NONE;
}

/**
 * @brief 初始化 NTC 实例，导入配置并绑定 ADC 回调
 */
io_ntc_error_t io_ntc_create (io_ntc_t* obj, const io_ntc_config_t* cfg, io_ntc_adc_read_cb_t read_adc, void* user_data)
{
    if (!obj || !cfg || !read_adc) {
        return IO_NTC_ERROR_INVALID_PARAM;
    }
    obj->read_adc = read_adc;
#if IO_NTC_USE_USER_DATA
    obj->user_data = user_data;
#else
    (void) user_data;
#endif
    obj->cfg.wire_mode         = cfg->wire_mode;
    obj->cfg.supply_voltage_mv = cfg->supply_voltage_mv;
    obj->cfg.fixed_resistor_ohm = cfg->fixed_resistor_ohm;
#if IO_NTC_ENABLE_WIRE_EXCITE_I
    obj->cfg.excite_current_ma = cfg->excite_current_ma;
#endif
    obj->cfg.r0 = cfg->r0;
    obj->cfg.b  = cfg->b;
    obj->cfg.t0 = cfg->t0;
    return IO_NTC_ERROR_NONE;
}

/**
 * @brief 读取当前温度
 */
io_ntc_error_t io_ntc_get_temp_c (io_ntc_t* obj, io_ntc_real_t* out_temp)
{
    io_ntc_real_t  adc_voltage_mv = IO_NTC_ZERO;
    io_ntc_real_t  rt             = IO_NTC_ZERO;
    io_ntc_error_t err            = IO_NTC_ERROR_NONE;

    if (!obj || !obj->read_adc) {
        return IO_NTC_ERROR_NOT_INITIALIZED;
    }
    if (!out_temp) {
        return IO_NTC_ERROR_INVALID_PARAM;
    }

    adc_voltage_mv = IO_NTC_ADC_READ (obj);

    err = io_ntc_adc_mv_to_resistance (obj, adc_voltage_mv, &rt);
    if (err != IO_NTC_ERROR_NONE) {
        return err;
    }

    return io_ntc_resistance_to_temp (rt, obj->cfg.r0, obj->cfg.b, obj->cfg.t0, out_temp);
}
