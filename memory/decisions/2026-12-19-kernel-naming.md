# 决策：内核版本命名规则的实现方式（12 位提交 ID 节选）

- 日期：2026-12-19
- 状态：已实施（用户确认：短哈希用 12 位，实现方式交由我决定）
- 目标：`uname -r` / banner / 构建产物命名统一为 `<内核版本>-Euokora-<12位提交ID节选>`，例：`6.18.39-Euokora-f9f3f8b035b6`

## 实现方式

在 `ack-6.18/scripts/setlocalversion` 中，`auto.conf` 存在性检查之后、上游 localversion 组装逻辑之前，
插入本项目专属命名分支：

- 仅当 `srctree` 是内核树 git 仓库的**根目录**（`git rev-parse --git-dir` 成功且 `--show-prefix` 为空）时生效；
- 输出 `${KERNELVERSION}-Euokora-$(git -C "$srctree" rev-parse --short=12 HEAD)` 并直接退出；
- 其它调用场景（构建外部/子目录模块的 `module_scmversion`、`--no-local`、非 git 目录）保持上游原逻辑不变。

### 为什么选 scripts/setlocalversion 而不是 CONFIG_LOCALVERSION

1. 提交 ID 随每次 commit 变化，不能写死在 `gki_defconfig` 的 `CONFIG_LOCALVERSION` 里；
2. 上游 `scripts/setlocalversion` 的最终输出是 `${KERNELVERSION}${file_localversion}${config_localversion}${LOCALVERSION}${scm_version}`，
   gki_defconfig 首行 `CONFIG_LOCALVERSION="-4k"` 以及 `+`/`-g<sha>` 等后缀都会混入结果，无法得到严格的目标格式；
3. 在 setlocalversion 里集中输出，与具体构建入口无关（make 直接生效；不依赖 Kleaf 的注入方式），
   且不会给 `gki_defconfig` 增加与上游无关的 delta。gki_defconfig 中的 `CONFIG_LOCALVERSION="-4k"` 保留不动。

### 为什么短哈希取 12 位

- project.md 规定默认 12 位（`git rev-parse --short=12 HEAD`），12 位 SHA-1 前缀在单仓库内冲突概率可忽略；
- 与上游 `setlocalversion` 自身的 `%.12s` 长度约定一致（本脚本第 131 行）。

## 验证（本地，Git Bash，objtree 指向临时 auto.conf）

```
$ KERNELVERSION=6.18.39 objtree=/tmp/fakeobj sh scripts/setlocalversion .
6.18.39-Euokora-f9f3f8b035b6
$ ... sh scripts/setlocalversion drivers/kernelsu        # 子目录：上游逻辑
6.18.39"-4k"
$ ... sh scripts/setlocalversion --no-local .            # --no-local：上游逻辑
6.18.39-gf9f3f8b035b6
$ sh -n scripts/setlocalversion                          # 语法 OK
```

注：`--no-local` 与子目录调用出现 `6.18.39"-4k"` 是上游逻辑在 auto.conf 中读取带引号 `CONFIG_LOCALVERSION` 的原有行为，
与本项目命名分支无关（内核 release 走根目录调用分支）。

## 后续

- GitHub Actions 首次构建后需核对：`strings Image | grep 'Linux version'` 或构建产物版本字符串为 `6.18.39-Euokora-<12位>`。
- 若后续切换到 Kleaf：Kleaf 会用 `setlocalversion` 输出拼接自己的 STABLE_SCMVERSION/CONFIG_LOCALVERSION，
  届时需要复核最终 release 字符串是否仍严格符合本格式，必要时在 Kleaf 参数层（`--local_version`）对齐。

## 补充（方案 B 定案后）

- 判定条件改为：`srctree` 位于某个 git 工作树内（`git rev-parse --git-dir` 成功）且本身是内核树根
  （存在含 `^VERSION = ` 与 `^PATCHLEVEL = ` 的 `Makefile`）。不再要求 srctree == git top-level，
  因为内核树现位于根仓库的 `ack-6.18/` 子目录。提交 ID 取自根仓库 HEAD。
- 适配后本地测试：`scripts/setlocalversion ack-6.18` → `6.18.39-Euokora-<根仓库 HEAD 12位>`；
  `scripts/setlocalversion ack-6.18/drivers/kernelsu` → 上游回退逻辑（不受影响）。

## 迁移到 ACK 7.3 LTS（2026-12-26）

- 迁移 `ack-7.3/` 时漏掉该钩子，导致 CI run `51967060299` 构建成功后 `Check kernel.release matches expected` 失败（7.3 上游拼接出 `7.3.6-4k` 而非目标格式）。
- 已在 `ack-7.3/scripts/setlocalversion` 同一位置（auto.conf 存在性检查后、`CONFIG_LOCALVERSION` 拼接前）补回同样逻辑；
  本地验证 `KERNELVERSION=7.3.6 objtree=<fake> sh ack-7.3/scripts/setlocalversion ack-7.3` → `7.3.6-Euokora-72441916c50c`；
  `--no-local` 保持上游输出 `7.3.6`。该脚本钩子属于 `ack-7.3/` 的最小必要 in-tree 改动之一。
