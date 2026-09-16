# 程控隔离 Hub 硬件测试事实记录

日期：2026-09-16

## USB 枚举记录

已观察到的 USB 设备：

```text
1a86:809c  USB2.0 HUB
1a86:809c  USB2.0 HUB
1a86:809e  USB2.0 HUB（CH338L）
0483:5740  STM32 Virtual COM Port
1a86:7523  QinHeng CH340 serial converter
```

CH340 成功枚举时：

```text
/dev/ttyUSB0
驱动：ch341
```

NPS3010 查询命令：

```text
nps3010 --port /dev/ttyUSB0 --device 1 state
```

返回过：

```json
{"constant_current":false,"current_a":0.0,"fault":"NONE","output":false,"port":"/dev/ttyUSB0","power_w":0.0,"selected_current_digit":0,"selected_digit":null,"selected_voltage_digit":0,"set_current_a":1.0,"set_voltage_v":5.0,"settling":false,"slot":1,"view":"set","voltage_v":0.0}
```

## 端口和网表对应关系

固件逻辑端口：

```text
逻辑 1：PB0  → U1  → USB2
逻辑 2：PA7  → U4  → USB3
逻辑 3：PA6  → U8  → USB4
逻辑 4：PA5  → U11 → USB5
逻辑 5：PA4  → U12 → USB6
逻辑 6：PA3  → U14 → USB7
```

`Netlist.asc` 中的 USB6：

```text
USB6.1 → U12.1
USB6.2 → U9.32
USB6.3 → U9.33
USB6.4 → GND
```

`Netlist.asc` 中的 USB7 Type-C：

```text
USB7.A6、USB7.B6 → U9.34（SLAVE6_P）
USB7.A7、USB7.B7 → U9.35（SLAVE6_M）
USB7.A5、USB7.B5 → R13、R14 → 5V
USB7 VBUS       → SLAVE6_5V
```

## USB6 测试

对逻辑端口 5 执行：

```text
OFF → 等待 1 秒 → ON
```

执行时反馈：

```text
STATE 0x2F
STATE 0x3F
```

随后观察到：

```text
05e3:0749 Genesys Logic SD Card Reader and Writer
驱动：usb-storage
USB3.0 Card Reader
```

内核路径：

```text
usb 1-1.1.4.5
```

## USB7/第六下游端口错误记录

曾观察到内核路径：

```text
usb 1-1.1.4.6
```

错误信息包括：

```text
device descriptor read/64, error -32
device not accepting address, error -71
```

内核曾将该设备报告为：

```text
new low-speed USB device
```

## 电压测量记录

FNB48S 放置在 Hub 后级，用于测量电压。

已测得：

```text
无并联电阻：约 5.815 V
220 Ω：约 5.761 V
100 Ω：约 5.703 V
```

当前记录中，FNB48S 的电流字段不作为 Hub 总负载电流使用。

用户用示波器观察到：

```text
USB 后级 VBUS 插入瞬间最低约 2 V
持续约 100 µs 后恢复
B0505 前级电压在该瞬间基本不变
```

用户还观察到 USB6 与 USB7 的插入瞬态电压跌落相同。

## 固件功耗测试记录

测试固件额外开启：

```text
ADC1、ADC2 连续转换
TIM1、TIM2、TIM3 运行
CRC 外设运行
```

STM32F103 系统时钟保持 72 MHz。

FNB48S 记录：

```text
普通固件：约 5.815 V
测试固件：约 5.809 V
```

测试后已恢复 `POWER_LOAD_TEST=0` 的普通固件。

## 当前软件状态

Git 提交：

```text
4b668b8 baseline single-image staging firmware
0bb3381 add optional MCU power-load bench mode
```
