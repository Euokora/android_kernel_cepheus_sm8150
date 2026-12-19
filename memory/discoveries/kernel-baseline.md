# 发现：ACK 6.18 内核基线（ack-6.18/）

- 日期：2026-12-19
- 状态：已验证（scripts/verify_kernel_tree.sh PASS）

## 基线信息

| 项目 | 值 |
|---|---|
| 上游仓库 | https://android.googlesource.com/kernel/common |
| 分支 | `android17-6.18`（--single-branch） |
| 基线 commit | `af886cd3b23be3b19c732d788e40124fb196c29d` |
| 基线 commit 摘要 | `ANDROID: fuse-bpf: gate backing file lookup on connection attributes` — Kevin Athey <kda@google.com>, 2026-12-18 16:25:42 -0800 |
| 克隆方式 | 浅克隆（`.git/shallow` 存在，内容为基线 commit） |
| 内核版本（ack-6.18/Makefile） | `6.18.39`（VERSION=6, PATCHLEVEL=18, SUBLEVEL=39） |
| 文件数（不含 .git） | 91839（`git ls-files` 跟踪 91852 条） |
| 工作区路径 | `E:/Cepheus/android_kernel_cepheus_sm8150/ack-6.18` |

## clone 命令

```bash
cd /e/Cepheus/android_kernel_cepheus_sm8150
git -c core.longpaths=true -c core.autocrlf=false clone --depth 1 --single-branch \
    -b android17-6.18 https://android.googlesource.com/kernel/common ack-6.18
```

克隆后已在 ack-6.18/.git/config 中固化：
- `user.name=AEBC08`、`user.email=743727279@qq.com`
- `core.autocrlf=false`、`core.longpaths=true`（全局 gitconfig 的 autocrlf=true 来自 PortableGit 安装目录，必须用仓库级覆盖，避免提交时 LF→CRLF 污染）。

## 验证输出（scripts/verify_kernel_tree.sh）

```
== kernel tree: /e/Cepheus/android_kernel_cepheus_sm8150/ack-6.18
[PASS] all top-level directories present
[PASS] all top-level files present
[PASS] kernel Makefile version is 6.18.39
[PASS] file count = 91839 (> 70000)
[PASS] key SM8150 sources present (sm8150.dtsi, gcc-sm8150.c, pinctrl-sm8150.c)
[PASS] ack-6.18/.git present
       HEAD=af886cd3b23be3b19c732d788e40124fb196c29d shallow=true
== RESULT: PASS
```

## Windows NTFS 大小写不敏感带来的已知偏差（仅本地工作区）

Linux 上游树中存在 13 对仅大小写不同的路径，NTFS 上只能落盘其中一个，导致 `git status` 把这 13 个 tracked 文件显示为 modified：

1. `include/uapi/linux/netfilter/xt_CONNMARK.h` ↔ `xt_connmark.h`
2. `include/uapi/linux/netfilter/xt_DSCP.h` ↔ `xt_dscp.h`
3. `include/uapi/linux/netfilter/xt_MARK.h` ↔ `xt_mark.h`
4. `include/uapi/linux/netfilter/xt_RATEEST.h` ↔ `xt_rateest.h`
5. `include/uapi/linux/netfilter/xt_TCPMSS.h` ↔ `xt_tcpmss.h`
6. `include/uapi/linux/netfilter_ipv4/ipt_ECN.h` ↔ `ipt_ecn.h`
7. `include/uapi/linux/netfilter_ipv4/ipt_TTL.h` ↔ `ipt_ttl.h`
8. `include/uapi/linux/netfilter_ipv6/ip6t_HL.h` ↔ `ip6t_hl.h`
9. `net/netfilter/xt_DSCP.c` ↔ `xt_dscp.c`
10. `net/netfilter/xt_HL.c` ↔ `xt_hl.c`
11. `net/netfilter/xt_RATEEST.c` ↔ `xt_rateest.c`
12. `net/netfilter/xt_TCPMSS.c` ↔ `xt_tcpmss.c`
13. `tools/memory-model/litmus-tests/Z6.0+pooncelock+poonceLock+pombonce.litmus` ↔ `...pooncelock...litmus`

处理方式：
- 对上述 13 个 tracked 路径设置 `git update-index --assume-unchanged`（仅本地仓库 index 标志，不影响 commit 内容与 GitHub 上的树）；此后 `git status` 干净。
- **提交时禁止 `git add -A`/`git add .` 无差别暂存**，只按明确路径暂存本次改动，避免把 NTFS 伪差异带入 commit。
- 该偏差仅存在于本地 Windows NTFS 工作区；GitHub Actions 的 Linux runner 检出代码时是精确的 Linux 文件树，不受影响。

## 关键路径确认（后续阶段用）

- `arch/arm64/boot/dts/qcom/sm8150.dtsi`
- `drivers/clk/qcom/gcc-sm8150.c`
- `drivers/pinctrl/qcom/pinctrl-sm8150.c`
- `gki/aarch64/symbols/`（KMI 符号列表目录）
- `scripts/setlocalversion`

## 注意

- `build.config.gki.aarch64`、`build.config.gki`、`build.config.common` 在 ACK 6.18 中已是废弃桩文件（source 即报错退出），Kleaf 构建不再 source 它们；构建配置需查 Kleaf/Bazel 规则。

## 布局变更（2026-12-19 晚些时候，方案 B 定案）

- 用户选择"根仓库 = GitHub 仓库"布局，`ack-6.18/.git` 已在导出 bundle 与补丁后移除：
  - bundle：`E:/Cepheus/ack-6.18-baseline-and-commits-2026-12-19.bundle`（浅克隆导致 bundle 无法直接 clone，需配合 upstream 浅克隆恢复）
  - 补丁：`docs/patches/0001-*.patch`、`docs/patches/0002-*.patch`
- 此后 `ack-6.18/` 作为项目根仓库的普通目录跟踪；基线 commit 仍为 `af886cd3b23be3b19c732d788e40124fb196c29d`
  （上游 https://android.googlesource.com/kernel/common 分支 android17-6.18）。
- 13 对大小写冲突路径、1157 个 100755 脚本、86 个符号链接的 index 元数据（blob/mode）从上游 index 精确恢复，
  保证 Linux 检出后的文件树与上游逐字节一致（92028 个条目）。
