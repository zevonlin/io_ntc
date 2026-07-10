## IO-NTC简介
---

## 设计理念：
io-ntc 是NTC 热敏电阻温度采集 API。
C 语言实现的 NTC 热敏电阻温度采集库，支持多实例和多种采样电路接法（上拉分压、下拉分压、恒流激励）。
通过回调函数获取 ADC 电压值，经 Beta 模型换算为摄氏温度。
采用错误码返回模式：返回值指示操作结果，结果数据通过输出参数传递。
用户通过 io_ntc_config_t 配置 NTC 参数，调用 io_ntc_create 完成一次性初始化。
适用于嵌入式系统和资源受限环境。

## 设备框架：
应用层填充 `io_ntc_config_t`（`fixed_resistor_ohm` 与 `r0` 可用 kΩ 或 Ω，但须同单位）并实现 `io_ntc_adc_read_cb_t` 回调；调用 `io_ntc_create` 绑定实例后，通过 `io_ntc_get_temp_c` 读取温度。内部管线为：ADC 电压(mV) → NTC 阻值 → Beta 模型摄氏温度，失败时返回 `io_ntc_error_t`。

## 文件框架:
```c
io-ntc/
├── README.md                           # 项目简介
├── ChangeLog.md                        # 修改日志
│
├── LICENSE                             # 开源协议
│
├── docs/                               # 文档目录（根据维护情况可能为空）
│   ├── png/                            # 文档图片
│   ├── porting_guide.md                # 移植指南
│   ├── core_api.md                     # API 参考文档
│
├── src/                                # 框架核心源码目录
│   ├── io_ntc.h                        # 函数声明（应用层仅需包含此文件）
│   └── io_ntc.c                        # 核心框架实现
│
├── port/                               # 平台移植参考目录
│
└── examples/                           # 示例工程目录
    └── usage/                          # 使用示例工程（待补充）
```

## 支持设备：
该框架为通用框架,允许移植在任何C语言开发环境中。

## 建议与注意事项：
- `fixed_resistor_ohm` 与 `r0` 可用 **kΩ 或 Ω**，二者单位须一致且不能为 0（如 100kΩ 可填 `100` 或 `100000`）
- `uint32_t` 阻值字段可容纳按 Ω 填写的大阻值（如 `100000`）
- 通过宏裁剪接法：`IO_NTC_ENABLE_WIRE_PULLUP` / `PULLDOWN` / `EXCITE_I`；默认仅上拉
- `IO_NTC_USE_DOUBLE` 控制单/双精度；`IO_NTC_USE_USER_DATA` 控制回调上下文
- ADC 回调返回值单位为 mV；采样失败应返回 0
- 仅当 `io_ntc_get_temp_c` 返回 `IO_NTC_ERROR_NONE` 时，`out_temp` 有效
- 实现文件当前 `#include "io_ntc/io_ntc.h"`，集成时请配置包含路径，或按工程布局调整 include

## 相关信息：
```c
@module name  :io_ntc
@author       :zevonlin@gmail.com
@date         :2026-07-10
@note         :
@see          :https://github.com/zevonlin
@main Version :v1.0.0
```
