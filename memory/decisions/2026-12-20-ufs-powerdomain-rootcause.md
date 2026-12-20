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
