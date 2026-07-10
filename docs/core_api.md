# IO-NTC API 参考

---

| 日期 | 作者 | 说明 |
| :---: | :---: | --- |
| 2026.07.10 | linzhiwei | API 参考初版 |
| | | |

应用层仅需 `#include "io_ntc.h"`。

## 配置宏

| 名称 | 说明 |
| --- | --- |
| `IO_NTC_USE_DOUBLE` | 为 1 时使用 `double`，默认 0（`float`）；可用编译选项覆盖 |
| `IO_NTC_USE_USER_DATA` | 为 1 时实例保存 `user_data` 并传给 ADC 回调；默认 0 |
| `IO_NTC_ENABLE_WIRE_PULLUP` | 编译上拉分压接法；默认 1 |
| `IO_NTC_ENABLE_WIRE_PULLDOWN` | 编译下拉分压接法；默认 0 |
| `IO_NTC_ENABLE_WIRE_EXCITE_I` | 编译恒流激励接法；默认 0 |
| `IO_TEMP_C_TO_F(temp_c)` | 摄氏度转华氏度 |
| `IO_TEMP_F_TO_C(temp_f)` | 华氏度转摄氏度 |
| `IO_NTC_FABS` | 绝对值（`fabs` / `fabsf`） |

## 类型

| 名称 | 说明 |
| --- | --- |
| `io_ntc_real_t` | 模块浮点类型（由 `IO_NTC_USE_DOUBLE` 决定） |
| `io_ntc_wire_mode_t` | 采样电路接法：`PULLUP` / `PULLDOWN` / `EXCITE_I` |
| `io_ntc_error_t` | 故障诊断码（见下表） |
| `io_ntc_adc_read_cb_t` | ADC 电压读取回调，返回值单位 mV |
| `io_ntc_config_t` | NTC 静态配置（阻值字段可用 kΩ 或 Ω，须同单位） |
| `io_ntc_t` | NTC 实例（用户预分配） |

### `io_ntc_error_t` 成员

| 枚举 | 说明 |
| --- | --- |
| `IO_NTC_ERROR_NONE` | 无错误 |
| `IO_NTC_ERROR_NOT_INITIALIZED` | 实例未初始化或 ADC 回调未绑定 |
| `IO_NTC_ERROR_INVALID_PARAM` | 函数传入非法参数（NULL 指针等） |
| `IO_NTC_ERROR_ADC_LOW` | ADC 电压过低（短路或接线错误） |
| `IO_NTC_ERROR_ADC_HIGH` | ADC 电压接近 VCC（NTC 开路或断路） |
| `IO_NTC_ERROR_PARAM_ZERO` | 配置参数为零（供电电压或固定电阻） |
| `IO_NTC_ERROR_WIRE_MODE_INVALID` | 采样电路接法无效 |
| `IO_NTC_ERROR_RESISTANCE_INVALID` | NTC 阻值换算异常 |
| `IO_NTC_ERROR_CALC_OVERFLOW` | 温度计算溢出 |

### `io_ntc_config_t` 字段

| 字段 | 说明 |
| --- | --- |
| `wire_mode` | 采样电路接法 |
| `supply_voltage_mv` | 供电电压，mV（分压接法） |
| `fixed_resistor_ohm` | 分压固定电阻，kΩ 或 Ω（须与 r0 同单位） |
| `excite_current_ma` | 激励电流，mA（仅 `EXCITE_I` 使能时存在） |
| `r0` | 参考温度下阻值 R0，kΩ 或 Ω（须与 fixed_resistor_ohm 同单位） |
| `b` | Beta 系数 B |
| `t0` | 参考温度 T0，°C |

## 函数

### `io_ntc_create`

| 项 | 内容 |
| --- | --- |
| 原型 | `io_ntc_error_t io_ntc_create(io_ntc_t* obj, const io_ntc_config_t* cfg, io_ntc_adc_read_cb_t read_adc, void* user_data)` |
| 说明 | 初始化 NTC 实例，导入配置并绑定 ADC 回调 |
| `obj` | 已预分配的实例对象 |
| `cfg` | NTC 静态配置参数（数据手册规格值） |
| `read_adc` | ADC 电压读取回调，返回值单位为 mV |
| `user_data` | 回调上下文指针（`IO_NTC_USE_USER_DATA` 使能时有效） |
| 返回 | `IO_NTC_ERROR_NONE` 成功；`IO_NTC_ERROR_INVALID_PARAM` 参数非法 |

### `io_ntc_get_temp_c`

| 项 | 内容 |
| --- | --- |
| 原型 | `io_ntc_error_t io_ntc_get_temp_c(io_ntc_t* obj, io_ntc_real_t* out_temp)` |
| 说明 | 读取当前温度 |
| `obj` | 已通过 `io_ntc_create` 初始化的实例 |
| `out_temp` | 输出温度（°C）；仅返回 `IO_NTC_ERROR_NONE` 时有效 |
| 返回 | `IO_NTC_ERROR_NONE` 成功；其他值为具体故障原因 |

### `io_ntc_adc_read_cb_t`

| 项 | 内容 |
| --- | --- |
| 原型 | `io_ntc_real_t (*)(void* user_data)` |
| 说明 | ADC 电压读取回调 |
| `user_data` | 由 `io_ntc_create` 绑定的上下文 |
| 返回 | 当前 ADC 采样电压，单位 mV；采样失败应返回 0 |
