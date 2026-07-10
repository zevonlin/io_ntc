# IO-NTC移植说明


---



| 日期 | 作者 | 说明 |
| :---: | :---: | --- |
| 2026.07.10 | linzhiwei | 移植说明初版 |
| | | |


## 移植方式:
所需移植的文件内容位于`/src`文件夹内

```c
── src/                                # 框架核心源码目录
│   ├── io_ntc.h                       # 函数声明（应用层仅需包含此文件）
│   └── io_ntc.c                       # 核心框架实现
```

本模块无独立 `port/` 适配层源码；平台相关部分通过 **ADC 回调** 完成。

### 移植步骤

1. 将 `src/io_ntc.c`、`src/io_ntc.h` 加入工程，并链接数学库（如 `-lm`，视工具链而定）。
2. 配置头文件搜索路径，使 `#include "io_ntc.h"`（应用层）与实现文件中的 `#include "io_ntc/io_ntc.h"` 均可解析；若采用扁平 `src/` 布局，可将实现中的 include 改为 `"io_ntc.h"`。
3. 按硬件接法设置宏：`IO_NTC_ENABLE_WIRE_PULLUP` / `PULLDOWN` / `EXCITE_I`（默认仅上拉）。
4. 实现 `io_ntc_adc_read_cb_t`：从 ADC 读取分压点电压，单位 **mV**；失败返回 0。
5. 填充 `io_ntc_config_t`：`fixed_resistor_ohm` 与 `r0` 可用 **kΩ 或 Ω**，但二者单位须一致；`supply_voltage_mv`、`b`、`t0` 按数据手册填写。恒流接法下公式物理结果为 Ω，若 `r0` 按 kΩ 计数须换算到同单位。
6. 调用 `io_ntc_create` 后循环或按需调用 `io_ntc_get_temp_c`，根据 `io_ntc_error_t` 处理故障。

### 回调约定

| 项 | 说明 |
| --- | --- |
| 类型 | `io_ntc_adc_read_cb_t` |
| 返回 | ADC 电压，mV |
| `user_data` | 仅当 `IO_NTC_USE_USER_DATA=1` 时由库传入；默认宏下回调收到 `NULL` |

## 调用方式
当平台适配完成后即可使用，应用层仅需包含 `io_ntc.h`。
