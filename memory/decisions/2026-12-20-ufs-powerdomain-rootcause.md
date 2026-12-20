# 决策：UFS link startup 根因 = 控制器缺 UFS_PHY_GDSC 电源域

## 结论

真机反复出现 `ufshcd-qcom 1d84000.ufshc: link startup failed 1` 并循环重启，根因是本地 ACK 6.18 `sm8150.dtsi` 的 `ufs_mem_hc` 节点**缺少 `power-domains = <&gcc UFS_PHY_GDSC>`**。对比 qaz6750/linux-downstream `linux-xiaomi-6.18.y`（已真机验证启动）的 cepheus DTS 确认该行存在。

## 依据

- qaz dtsi `ufs_mem_hc`：`power-domains = <&gcc UFS_PHY_GDSC>` 明确存在；本地 ACK dtsi 缺失。
- 两处 `ufs_mem_phy` 节点都有该 power-domain，唯独 HC 节点漏掉。
- 我们此前加的 `reset-gpios`/vcc/vccq/vccq2/vdda-phy/pll supply 是照搬下游 4.14 思路，qaz 的 6.18 成功配置里完全没有；`ufshcd_populate_vreg()` 对缺失 supply 按 always-on 处理，移除无副作用。
- 供电/regulator 由 bootloader + PMIC 默认状态提供，GDSC 才是驱动侧需要显式声明的电源域。

## 决策

1. 对齐 qaz 真机验证配置：`ufs_mem_hc` 补 `power-domains`，board UFS 覆盖只留 status okay。
2. 后续所有硬件适配，一律以 qaz6750 `linux-xiaomi-6.18.y` 的真机验证 DTS 为首选基准，而非下游 4.14 DTS（后者 compatible/驱动模型不同，照搬其 supply/reset 会引入错误）。
3. 调试期串口日志用默认 loglevel，不再用 `loglevel=8`（8KB g_serial 缓冲会被打爆丢关键早期日志）。

## 附：CI 构建缓存优化（2026-12-20 16:0x）

- 分析 CI 各步骤耗时（run 50596176817）：Free disk 104s、AOSP clang 下载 94s、Build 660s、dtbs_check 34s，其余 <20s。总约 15 分钟。
- 优化（均在 workflow 内，不违反"禁止 CI 拉取内核源码/补丁"规则，仅缓存工具链与编译中间产物）：
  1. `actions/cache@v4` 缓存 AOSP prebuilt clang（`runner.temp/aosp-clang`，key=`aosp-clang-<ver>-v1`），下载后删 `.git` 缩小缓存；命中则跳过 git clone，省 ~94s。
  2. `ccache` 缓存编译中间产物（`runner.temp/ccache`，key 含 `github.sha`，restore-keys 前缀按 clang 版本）：内核 Makefile 硬赋值 `CC=clang`，故用 PATH 前置的 clang wrapper（`exec ccache <real clang> "$@"`）让所有 make 调用透明走 ccache；`compiler_check='%compiler% --version'` 保证缓存恢复后命中稳定；job summary 打印命中率。
  3. 未改 Free disk（104s 为磁盘 I/O 硬成本，改动风险大于收益）。
- 本地校验：YAML 解析通过（24 步）、wrapper 脚本 `sh -n` 通过、printf 生成内容正确。未推送：当前 UFS 修复 CI（50598862461）仍在跑，避免 push 触发额外 run；待 UFS 真机验证后再推送。

## 补充（2026-12-20 16:5x，诊断 #4 结果）

- UFS power-domain 修复**已验证生效**：`5c136b5be` 真机日志不再有 `link startup failed`。该修复方向确认正确。
- **新阻断点**：init first-stage mount 因 `/dev/block/by-name/system` 在 10 秒超时内未生成而失败（`InitFatalReboot` → 循环重启）。根因是 UFS 存储探测完成太晚（约 9 秒，sda 在 InitFatalReboot 之后才出现），分区/by-name 未就绪。原厂 4.14 的 UFS 明显更快。
- 关键早期日志（29KB）被 g_serial 8KB 控制台回放缓冲丢弃，无法确认 UFS probe 慢的精确原因。已把 `GS_CONSOLE_BUF_SIZE` 从 8192 提升到 128KB（drivers/usb/gadget/function/u_serial.c），下次真机可拿到完整 UFS probe 日志。
- 用户要求本次不刷机实测（要用设备），已回刷原厂 boot/dtbo 恢复。改动本地暂存，待下次真机验证时推送。
