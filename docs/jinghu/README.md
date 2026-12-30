<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
# Xiaomi Pad 7 Ultra (`jinghu`) 适配与分支设计

本目录记录 `wenjinliuu/idroid`（[`tiann/iDroid`](https://github.com/tiann/iDroid) 下游 Fork）面向 **Xiaomi Pad 7 Ultra（`jinghu` / `25032RP42C` / 玄戒 XRING O1 / Mali-G925）** 的分支治理、云端构建架构、实测基线与后续待办。

> 所有自有文档独立放在 `docs/jinghu/` 下，不修改上游 `README.md`、`AGENTS.md` 等公共文件，保证后续 `git rebase main` 同步上游零冲突。

---

## 1. 目标设备基线

- **机型**：Xiaomi Pad 7 Ultra（代号 `jinghu`，型号 `25032RP42C`，`3200×2136 @ 120 Hz` OLED）
- **平台**：Xiaomi XRING O1（10 核 ARM64，Mali-G925-Immortalis）
- **系统基线**（2026-12-30 实测）：Android 17（API 37，ROM `CP2A.260605.016`，内核 `6.18.21-android17-5-g284297031c53-abogki553682993-4k`），12.1 GB RAM
- **前提约束**：**Bootloader 锁定、无 Root、不刷写任何分区**，完全以普通 Android App 方式运行与测试（主要目标为 **macOS 27.2.1**，兼顾 iPadOS 对照验证）

---

## 2. 三层分支与上游同步规范

| 分支 | 定位 | 规则 |
| --- | --- | --- |
| `main` | 上游 `tiann/iDroid:main` 的 1:1 干净镜像 | **严禁直接提交改动**。仅做 `--ff-only` 同步上游 |
| `jinghu` | Pad 7 Ultra 长期集成分支（薄补丁栈） | 基于 `main`，仅保留自有文档、Ubuntu 云端构建 workflow 与实机验证过的最小补丁。上游更新后通过 `git rebase main` 同步，上游已吸收的补丁自动退场 |
| `jinghu-<topic>` | 自用功能 / CI / 提前挑入上游未合并 PR 的短分支 | 从 `jinghu` 拉出（避免与 `refs/heads/jinghu` 引用目录冲突），每次只改一个变量，验证通过后合回 `jinghu` 并删除短分支 |
| `fix/<topic>` | 计划回馈上游 `tiann/iDroid` 的通用修复短分支 | **从干净的 `main` 拉出**，确保提交干净无下游杂质；既可直接向上游提 PR，也可 `cherry-pick` 进 `jinghu` 先行打包自测 |

### 常用同步命令

```sh
# 1. 快进同步上游 main
git fetch upstream
git checkout main
git merge --ff-only upstream/main
git push origin main

# 2. 将 jinghu 补丁栈变基到最新上游
git checkout jinghu
git rebase main
```

### 上游协作红线

- **DCO 签名**：所有提交必须使用 `git commit -s`（携带 `Signed-off-by`），否则无法合入上游 PR（见 [`CONTRIBUTING.md`](../../CONTRIBUTING.md)）。
- **Clean-Room 原则**：严禁提交任何苹果固件、二进制或直接复制自 APSL 苹果开源源码的代码。
- **商标与包名**：个人调试自用无需改名；若对外公开发布魔改 APK，必须按 [`TRADEMARKS.md`](../../TRADEMARKS.md) 修改应用名称、包名（不可沿用 `dev.idroid.panel`）和图标/开机图。

---

## 3. 构建与测试架构（GitHub Actions 纯 Ubuntu 出包）

为避免在磁盘受限的本地 Linux 主机拉取数十 GB 的 NDK / Rust / Mesa 编译缓存，且绕开上游 `.github/workflows/apk.yml` 中作者自建私有 Mac Runner（`runs-on: xcode-27`），采用**云端纯 `ubuntu-24.04` 构建 + 固定个人签名**方案：

1. **云端免费编译（公开 Fork）**：
   - 在 `jinghu` 分支新增独立工作流文件（例如 `.github/workflows/jinghu-apk.yml`，不改动上游 `apk.yml`），仅使用 GitHub 免费的 `ubuntu-24.04` Runner。
   - **Android / Linux 侧全量编译**：`ikernel`、`fwprep`、`gpu-host`、`libreims_vgpu.so`（含 `metal2vulkan` 补丁）、`libidroid_vulkan.so`、`libvulkan_panfrost.so` 与 Android Java App。
   - **Apple 侧预编插件复用**：自动下载对应基线版本的官方 `tiann/iDroid` Release APK，提取其中未改动的苹果侧预编小插件（`assets/gpu-mac`、`assets/audio-mac`、`assets/daemons` 等）直接复用进打包目录。
2. **固定个人签名与保留 65 GB 固件**：
   - 在 Fork 仓库 Secrets 配置一把固定不变的 `ANDROID_KEYSTORE`（base64 编码）。
   - 平板首次从官方签名切到个人签名 APK 后（可通过本地备份 IPSW 免重下 14 GB），**后续所有自编 APK 均直接覆盖安装，65 GB macOS 系统与数据完整保留**。
3. **本地主机职责**：
   - 本机（`/home/ubuntu/projects/idroid`）仅保持轻量源码树，用于阅读源码、分析平板导出的 `Share logs` ZIP、编写补丁、管理分支与推送触发 CI。

---

## 4. `v0.14.0` 实机基线与优先待办（2026-12-30）

### 已采集基线摘要（`iDroid 0.14.0` / `80bc3041`，macOS 27.2.1）

| 轮次 | 实际 GPU 驱动 | 分辨率 / 刷新率 | 管线缓存命中 / 编译 | `jetsam` | 帧率 / 超时 | 关键结论 |
| --- | --- | --- | --- | --- | --- | --- |
| Run 1 | 系统 Mali (`pool: none`) | 自动 / 120 Hz | 30% / 19.68 s | 172 | P50 26.7 / P90 64.4，超时 90 次 | 首次冷编译 983 条管线 + 19.8 GB 可写比对拷贝 + ADPF 31/121 槽满 |
| Run 2 | 选 PanVK → **崩溃回退系统 Mali** | `2560×1708` / 120 Hz | 96.2% / 0.85 s | 20 | P50 21.8 / P90 79.2，超时 66 次 | **实锤新 Bug**：PanVK 启动瞬间在 `libGLES_mali.so!vulkanSetBlobCacheFuncsANDROID+24` SIGSEGV（`0x10000000800`） |
| Run 3 | 系统 Mali (`pool: none`) | 降分辨率 / 120 Hz | 97.4% / 0.44 s | **0** | 流畅段 **86–115 FPS（1.3–2.5 ms）**，起手掉至 8–9 FPS，超时 53 次 | 内存压到 536 MB 零 `jetsam`；起手卡顿源于 ADPF 31/114 爆满导致玄戒 O1 升频滞后 + `pool: none` 拷贝抖动 |

- **液态玻璃说明**：上游 PR `#1823`（`tools/fwprep/macos.go`）默认开启 `reduceTransparency = true`；实测在原厂 Mali 驱动下关闭「降低透明度」会出现模糊黑块（与上游 `#5808` / `#4470` 一致），`#5808` 报告切换到 PanVK 可彻底消除该黑块。

### 下一步待办队列（分阶段推进）

- [x] **P0（已合入 `jinghu`）**：配置固定 `ANDROID_KEYSTORE` Secret，落地独立 `ubuntu-24.04` 云端出包 workflow（[`.github/workflows/jinghu-apk.yml`](../../.github/workflows/jinghu-apk.yml) + [`scripts/jinghu-extract-apple-assets.sh`](../../scripts/jinghu-extract-apple-assets.sh)），拆分 `gpu-dist` 与 Mesa/PanVK 缓存实现 `libadrenotools` / `vulkan_shim` 约 2.5 分钟增量出包；按 `TRADEMARKS.md` 仅输出 Actions Artifact 不发公开 Release。
- [x] **P1（已合入上游 `tiann/iDroid#5857` / `v0.14.1`）**：修复 HyperOS Android 17 `libvulkan.so` 在 `vkCreateDevice` 中误加载原厂 `libGLES_mali.so` 触发 `SIGSEGV` 的问题。PanVK 在 Pad 7 Ultra 上稳定启用 `pool: shared dma-buf (2048 MiB)`，彻底消除原厂 Mali 液态玻璃模糊黑块。
- [x] **P2（调度与易用性，Run 8–10 实测验证）**：
  - 挑入 `#5795` 的 ADPF `.appex` 与僵尸 TID 过滤；为 Mesa `MESA_VK_ENABLE_SUBMIT_THREAD` 线程命名 `panvk-submit` 并纳入 `ThreadKind::kFrame`（P 核 + `nice -8`）；启用 Android 15+/17 API 35+ `APerformanceHint_reportActualWorkDuration2` 分离式 GPU+CPU 耗时上报。Run 10 实测 `rt-commit-to-scheduled > 33 ms` 全程归零（0/0/0），活跃中位 3.10 ms，顺滑拖动段达 110–121 FPS。
  - 验证并回滚了 `IDROID_VULKAN_HIDE_FEEDBACK_LOOP=0`（PanVK 缺少 `VK_EXT_rasterization_order_attachment_access` / coherent tile image，开启会导致 pass 重启暴涨 40×）。
  - 设置页「反馈与诊断」新增一键「保存日志到本地 / Save logs to Downloads」（`MediaStore.Downloads`），绕开 HyperOS 分享面板缺少「保存到文件」的问题。
- [ ] **P3（`v0.14.1` 同步 + PanVK 带宽与零拷贝四连优化，待实机验证）**：
  1. `jinghu` 变基至上游 `v0.14.1`（纳入 `#5633` FramePace CPU/GPU 分离、`#5870` PanVK `tess_heap` 延迟分配、`#5748`、`#5791` 等）。
  2. **PanVK `COMPOSER_OVERLAY`**：`DisplayOut::ahb_sink()` 默认使用 `COMPOSER_OVERLAY`（释放 PanVK `VkAndroidHardwareBufferUsageANDROID` 查询自动附加 `MALI_GRALLOC_USAGE_NO_AFBC | GRALLOC_USAGE_HW_COMPOSER`），保留 `IDROID_PANVK_OVERLAY=0` 兜底开关。
  3. **Mali-G925 2D Color AFBC**：将 `metal2vulkan` 中 PanVK 的 `DriverBug::OptimalColorAfbc` 收窄至 `gpu_id < 0xd000_0000`（`PAN_ARCH < 13`），为 5th-Gen v13 Mali-G925-Immortalis 重新开启硬件 AFBC。
  4. **零拷贝 Shared DMA-BUF 纹理 + `/dev/dma_heap/system-uncached` 区域块**：新增 `Laid::SharedDmaBuf` 实现 Shared DMA-BUF 池原地纹理绑定（消除 `OverCause::Dedicated` 16–30 GB 拷贝风暴）；在 `metal2vulkan`/`reims-vgpu`/`gpu-host`/`ikernel` 落地直接 dma-buf 区域块，对非 IO 一致驱动启动时实测 `/dev/dma_heap/system-uncached` 双向 GPU 一致性通过后才启用，消除 `rt-imports-region` 全拒与 81–99 GB CPU shadow compare。
