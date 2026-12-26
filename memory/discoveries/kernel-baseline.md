# 发现：ACK 7.3 LTS 内核基线（ack-7.3/）

- 日期：2026-12-26
- 状态：已导入根仓库并通过 `scripts/verify_kernel_tree.sh`（含 2026-12-26 新增的洁净基线检查）
- 取代：ACK 6.18.39 基线（`ack-6.18/`，分支 `android17-6.18`，commit `af886cd3b23be3b19c732d788e40124fb196c29d`，2026-12-26 移除；历史记录见 git 历史与本文件旧版/`docs/changelog/`）

## 基线信息

| 项目 | 值 |
|---|---|
| 上游仓库 | https://android.googlesource.com/kernel/common |
| 分支 | `android18-7.3-lts`（--single-branch；另有 `android18-7.3` = 7.3.2 非 LTS，未采用） |
| 基线 commit | `eeb97cbfb69f326d2a90a3de6db6b4c7a95b3bf7` |
| 内核版本 | `7.3.6`（VERSION=7, PATCHLEVEL=3, SUBLEVEL=6, NAME=Baby Opossum Posse） |
| 克隆方式 | 浅克隆 `--depth 1 --single-branch`（shallow=true） |
| 跟踪条目 | 96590（100644: 95141 / 100755: 1347 / 120000: 102） |
| 磁盘文件数 | 96577（与 6.18 相同的 13 对 NTFS 大小写冲突路径缺盘） |
| KMI 符号列表 | `ack-7.3/gki/aarch64/symbols/`（base、db845c、desktop、kunit、virtual_device） |
| 工作区路径 | `E:/Cepheus/android_kernel_cepheus_sm8150/ack-7.3` |

## clone 命令与过程

```bash
cd /e/Cepheus/android_kernel_cepheus_sm8150
git -c core.longpaths=true -c core.autocrlf=false clone --progress --depth 1 --single-branch \
    -b android18-7.3-lts https://android.googlesource.com/kernel/common ack-7.3
```

- 用时约 57m45s（pack 约 295MB，经代理速度 100–300KB/s；检出 96,590 文件约 10 分钟）。
- 尝试 USTC 镜像 `https://mirrors.ustc.edu.cn/aosp/kernel/common.git`（含相同 branch commit `eeb97cbf…`）但 git 服务端不出 pack，放弃。
- 克隆后 `.git` 移至 `E:/Cepheus/tmp/port-7.3/ack73.git` 作为上游 index 元数据来源（100755/120000/大小写冲突路径），ack-7.3 树经 `fast-export | fast-import` 导入根仓库（SHA-256）。

## 7.3 与 6.18 的差异（影响移植）

- 7.3 的 `sm8150.dtsi` **已自带** `refgen: regulator@88e7000` 节点与 DSI0/DSI1 的 `refgen-supply`（6.18 时需手工添加），6.18 的这两处 dtsi 补丁不再需要。
- 7.3 的 `sm8150.dtsi` UFS 节点仍是集成 ICE（`reg` 两项 `std`+`ice`、含 `ice_core_clk`），且无 `power-domains = <&gcc UFS_PHY_GDSC>`；standalone ICE 改动仍需迁移（含 `qcom,ufs.yaml` 放宽 + 非 `qcom,ice` 时严格分支、`qcom,inline-crypto-engine.yaml` 增加 `qcom,sm8150-inline-crypto-engine`、`arm/qcom.yaml` 增加 `xiaomi,cepheus`）。
- 7.3 树中不存在：`arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`、`drivers/gpu/drm/panel/panel-samsung-ea8076-f1mp.c`、`Documentation/devicetree/bindings/input/touchscreen/st,fts.yaml`、`display/panel/samsung,ea8076-f1mp.yaml`、`drivers/kernelsu/`。
- 7.3 的 `arch/arm64/configs/gki_defconfig` 无 `CONFIG_KSU*`；BakaSU 配置改在 `device/xiaomi/cepheus/cepheus.config` 片段设置（`CONFIG_KSU=m`、`CONFIG_KSU_TRACEPOINT_HOOK=y`、`# CONFIG_KSU_SUSFS is not set`）。

## 7.3 上需迁移的 6.18 本地改动

来源备份：`E:/Cepheus/tmp/port-7.3/ack-6.18-local-changes.patch`（2667 行）、`E:/Cepheus/tmp/port-7.3/kernelsu-src/`。

1. `arch/arm64/boot/dts/qcom/sm8150.dtsi`：standalone ICE（`ufs_mem_hc` 单 reg、8 clocks、`qcom,ice = <&ice>`；新增 `ice: crypto@1d90000` 节点；`power-domains = <&gcc UFS_PHY_GDSC>`）。
2. `arch/arm64/boot/dts/qcom/sm8150-xiaomi-cepheus.dts`（新增 544 行板级 DTS）与 `arch/arm64/boot/dts/qcom/Makefile` 登记。
3. bindings：`arm/qcom.yaml`（xiaomi,cepheus）、`crypto/qcom,inline-crypto-engine.yaml`（sm8150）、`ufs/qcom,ufs.yaml`、新增 `display/panel/samsung,ea8076-f1mp.yaml`、新增 `input/touchscreen/st,fts.yaml`。
4. `drivers/gpu/drm/panel/panel-samsung-ea8076-f1mp.c`（新增）+ panel Kconfig/Makefile。
5. `drivers/usb/gadget/function/u_serial.c`：`GS_CONSOLE_BUF_SIZE` 128KiB。
   `scripts/setlocalversion`：7.3 迁移时漏迁了项目内核命名钩子（`<版本>-Euokora-<12位HEAD>`），CI run `51967060299` 构建成功后 release check 暴露；已在 7.3 同位置补回（`7.3.6-Euokora-72441916c50c`）。
6. BakaSU（2026-12-26 晚修正）：不进入内核树；上游 `kernel/` 快照放在 `third_party/bakasu/`，作为外部模块构建 `kernelsu.ko`（`M=third_party/bakasu CONFIG_KSU=m ...`）；`ack-7.3/drivers/Kconfig`/`Makefile` 已还原为导入基线，`drivers/kernelsu/` 已删除（见 `memory/decisions/2026-12-26-clean-ack-baseline-bakasu-out-of-tree.md`）。

## 7.3 KMI 符号列表缺口（2026-12-26 发现）

- `gki/aarch64/symbols/` 只有 `base`/`db845c`/`desktop`/`kunit`/`virtual_device`（约 3.8k），缺少 6.18 时的 qcom/xiaomi 等 partner 列表；`pm_stay_awake`/`pm_relax`、`register_kprobe` 等常用导出符号不在列表内。详见 `memory/blockers/ack73-kmi-symbol-list-gap.md`。
