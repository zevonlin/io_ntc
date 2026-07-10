/**
 * @file io_ntc.h
 * @brief NTC 热敏电阻温度采集 API
 *
 * @details
 * C 语言实现的 NTC 热敏电阻温度采集库，支持多实例和多种采样电路接法（上拉分压、下拉分压、恒流激励）。
 * 通过回调函数获取 ADC 电压值，经 Beta 模型换算为摄氏温度。
 * 采用错误码返回模式：返回值指示操作结果，结果数据通过输出参数传递。
 * 用户通过 io_ntc_config_t 配置 NTC 参数，调用 io_ntc_create 完成一次性初始化。
 * 适用于嵌入式系统和资源受限环境。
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
 * 2026-07-10     linzhiwei    架构重构；r0/fixed 改为 uint32_t（支持 Ω 大阻值） v1.0.0
 * 2026-05-29     linzhiwei    首次发布                                        v0.9.0
 */

#ifndef IO_NTC_H
#define IO_NTC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 用户配置区
 */
#ifndef IO_NTC_USE_DOUBLE
#define IO_NTC_USE_DOUBLE           0
#endif

#define IO_NTC_USE_USER_DATA        0

#define IO_NTC_ENABLE_WIRE_PULLUP   1
#define IO_NTC_ENABLE_WIRE_PULLDOWN 0
#define IO_NTC_ENABLE_WIRE_EXCITE_I 0

/**
 * @brief 转换宏定义
 */
#if IO_NTC_USE_DOUBLE
/** @brief 摄氏度转华氏度 */
#define IO_TEMP_C_TO_F(temp_c) (((temp_c) * 9.0 / 5.0) + 32.0)
/** @brief 华氏度转摄氏度 */
#define IO_TEMP_F_TO_C(temp_f) (((temp_f) - 32.0) * 5.0 / 9.0)
#else
/** @brief 摄氏度转华氏度 */
#define IO_TEMP_C_TO_F(temp_c) (((temp_c) * 9.0f / 5.0f) + 32.0f)
/** @brief 华氏度转摄氏度 */
#define IO_TEMP_F_TO_C(temp_f) (((temp_f) - 32.0f) * 5.0f / 9.0f)
#endif

#if IO_NTC_USE_DOUBLE
/** @brief 模块浮点类型（双精度） */
typedef double io_ntc_real_t;
#define IO_NTC_FABS            fabs
#else
/** @brief 模块浮点类型（单精度） */
typedef float io_ntc_real_t;
#define IO_NTC_FABS            fabsf
#endif

/**
 * @brief NTC 采样电路接法
 */
typedef enum {
    IO_NTC_WIRE_MODE_PULLUP = 0,        /**< 上拉分压接法 */
    IO_NTC_WIRE_MODE_PULLDOWN,          /**< 下拉分压接法 */
    IO_NTC_WIRE_MODE_EXCITE_I,          /**< 恒流激励接法 */
} io_ntc_wire_mode_t;

/**
 * @brief NTC 采样故障诊断码
 *
 * @details
 * 作为 io_ntc_get_temp_c 和内部子函数的返回值，指示操作结果。
 * IO_NTC_ERROR_NONE 表示成功，其他值对应具体的故障类型。
 */
typedef enum {
    IO_NTC_ERROR_NONE = 0,              /**< 无错误 */
    IO_NTC_ERROR_NOT_INITIALIZED,       /**< 实例未初始化或 ADC 回调未绑定 */
    IO_NTC_ERROR_INVALID_PARAM,         /**< 函数传入非法参数（NULL 指针等） */
    IO_NTC_ERROR_ADC_LOW,               /**< ADC 电压过低（短路或接线错误） */
    IO_NTC_ERROR_ADC_HIGH,              /**< ADC 电压接近 VCC（NTC 开路或断路） */
    IO_NTC_ERROR_PARAM_ZERO,            /**< 配置参数为零（供电电压或固定电阻） */
    IO_NTC_ERROR_WIRE_MODE_INVALID,     /**< 采样电路接法无效（不在枚举范围内） */
    IO_NTC_ERROR_RESISTANCE_INVALID,    /**< NTC 阻值换算异常（阻值 <= 0 或比率异常） */
    IO_NTC_ERROR_CALC_OVERFLOW,         /**< 温度计算溢出（涵盖极端高温或极端低温） */
} io_ntc_error_t;

/**
 * @brief ADC 电压读取回调（带用户上下文），返回值单位为 mV
 * @param user_data 由 io_ntc_create 绑定的回调上下文指针
 * @return 当前 ADC 采样电压值，单位 mV；采样失败应返回 0
 */
typedef io_ntc_real_t (*io_ntc_adc_read_cb_t) (void* user_data);

/**
 * @brief NTC 静态配置参数（数据手册规格值）
 *
 * @details
 * 所有字段均为整数规格值，与 NTC 数据手册对应。
 * 用户填充后传入 io_ntc_create 一次性完成初始化。
 * 可定义为 const 静态对象作为配置模板在多实例间共享。
 */
typedef struct {
    io_ntc_wire_mode_t wire_mode;       /**< 采样电路接法 */
    uint16_t supply_voltage_mv;         /**< 供电电压，mV（分压接法使用） */
    uint32_t fixed_resistor_ohm;        /**< 分压固定电阻，kΩ 或 Ω（须与 r0 同单位） */
#if IO_NTC_ENABLE_WIRE_EXCITE_I
    io_ntc_real_t excite_current_ma;    /**< 激励电流，mA（恒流接法使用） */
#endif
    uint32_t r0;                        /**< 参考温度下阻值 R0，kΩ 或 Ω（须与 fixed_resistor_ohm 同单位） */
    uint16_t b;                         /**< Beta 系数 B */
    int8_t   t0;                        /**< 参考温度 T0，°C */
} io_ntc_config_t;

/**
 * @brief NTC 实例（用户预分配，每实例独立电路与 NTC 参数）
 *
 * @details
 * 运行时状态（read_adc、user_data）与静态配置（cfg）分离。
 * 用户声明为 io_ntc_t obj = {0}，填充 io_ntc_config_t 后传入 io_ntc_create 完成初始化。
 */
typedef struct {
    io_ntc_adc_read_cb_t read_adc;      /**< ADC 回调，由 io_ntc_create 绑定 */
#if IO_NTC_USE_USER_DATA
    void* user_data;                    /**< 回调上下文，由 io_ntc_create 绑定 */
#endif
    io_ntc_config_t cfg;                /**< 静态配置参数，由 io_ntc_create 从 io_ntc_config_t 导入 */
} io_ntc_t;

/**
 * @brief 初始化 NTC 实例，导入配置并绑定 ADC 回调
 * @param obj 已预分配的实例对象
 * @param cfg NTC 静态配置参数（数据手册规格值）
 * @param read_adc ADC 电压读取回调，返回值单位为 mV
 * @param user_data 回调上下文指针（如果 IO_NTC_USE_USER_DATA 使能）
 * @return IO_NTC_ERROR_NONE 表示成功；IO_NTC_ERROR_INVALID_PARAM 表示参数非法
 * @note 一次性完成配置导入和回调绑定，调用后即可使用 io_ntc_get_temp_c。
 *       建议外部使用数组方式实现多实例管理，如 io_ntc_t ntc_instances[NUM_INSTANCES]
 * @warning cfg 中的 fixed_resistor_ohm 与 r0 可用 kΩ 或 Ω，但二者单位须一致，且不能为 0
 */
io_ntc_error_t io_ntc_create (io_ntc_t* obj, const io_ntc_config_t* cfg, io_ntc_adc_read_cb_t read_adc, void* user_data);

/**
 * @brief 读取当前温度
 *
 * @param obj 已配置参数且已通过 io_ntc_create 绑定回调的实例
 * @param out_temp 输出温度值（°C）；仅当返回 IO_NTC_ERROR_NONE 时有效
 * @return IO_NTC_ERROR_NONE 表示成功；其他值表示具体故障原因
 */
io_ntc_error_t io_ntc_get_temp_c (io_ntc_t* obj, io_ntc_real_t* out_temp);

#ifdef __cplusplus
}
#endif

#endif /* IO_NTC_H */
