<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# macOS 登录诊断

在 iDroid 的 Mac 设置 → 反馈与诊断中开启「下次启动时诊断 Mac 登录」。先保存工作，再完整关闭并启动 macOS。重新连回已有桌面不会启用诊断。启动后开关恢复关闭，这轮采集持续到关机。请勿同时启用完整 trap 日志。

尝试一次登录，记下操作和报错时间，等约 15 秒。在再次重启前，打开同一设置页的「查看登录诊断」，选择复制。单独的诊断摘要只包含固定事件、进程名、相对启动时间、PID 和数字字段。常规完整日志包含其他信息，不需要为此分享整个 ZIP。

## 读数

- 内核选项为 `--device-check-log`，只用于 macOS 正常启动。事件前缀 `device-check`。Android 端只展示当前内核日志最后 2 MiB 中最后 160 个符合格式的事件。
- `enabled` 为启动标记。`exec`、`exit`、`jetsam` 分别记录进入进程映像、正常退出路径上的等待状态、内存回收档位。ChatGPT 只记录这些进程事件。
- `devicecheckd` 与 `mobileactivationd` 的 `busy` 和 `idle` 表示服务自己报告的忙闲变化。两者时间差是忙碌区间，不一定对应单次请求。回收晚于错误或位于空闲期，不能据此认定回收导致错误。
- 上述两项服务及 `trustd`、`securityd` 使用 `OS_ACTIVITY_DT_MODE=1`。`stderr` 说明观察到该服务的首次标准错误输出。每次 write/writev 最多检查前 2048 字节，每个服务进程最多记录 128 次匹配，触顶记 `limit`。一个写入可能包含多个错误域，每个域保留第一个匹配的整数错误码。系统服务也为其他应用工作，需要对齐时间。
- `dc-mention` 只表示发现 DeviceCheck 或 AppAttest 字样，可能仅来自进程名前缀。`failure-mention`、`unsupported`、`entitlement-missing` 和 `timeout` 等也只表示关键词命中。摘要隐藏这些标记末尾的占位 0。带有错误域的 0（例如 `com.apple.devicecheck.error 0`）是实际从文本中提取的数字。
- `aks-ref-unsupported` 表示受观察的服务调用 AppleKeyStore 引用密钥接口时收到不支持的返回值。每个进程映像最多记一次，不采集输入或输出内容。此事件本身无法确定具体操作或请求来源。
- 只有启动或回收事件，不能判定设备验证失败原因。没有命中也不能证明认证正常。此选项不更改内存回收、设备身份、认证结果或网络请求。

## 主机测试

在有 C++20 编译器和 JDK 17 的 Linux 主机，执行以下命令验证跨语言的过滤和输出。

```sh
mkdir -p build/check
g++ -std=c++20 tests/host/devicechecklogtest.cpp -o build/check/devicechecklogtest
build/check/devicechecklogtest > build/check/sample
javac --release 8 -d build/check app/src/dev/idroid/panel/DeviceCheckReport.java tests/host/DeviceCheckReportTest.java
java -cp build/check dev.idroid.panel.DeviceCheckReportTest build/check/sample
```
