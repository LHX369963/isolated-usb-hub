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

用户用示波器观察到：

```text
USB 后级 VBUS 插入瞬间最低约 2 V
持续约 100 µs 后恢复
B0505 前级电压在该瞬间基本不变
```

用户还观察到 USB6 与 USB7 的插入瞬态电压跌落相同。
