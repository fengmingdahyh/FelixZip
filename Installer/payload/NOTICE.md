# FelixZip NOTICE / 归属、二改与免责声明

> 本文件用于说明 FelixZip 的来源、二次修改范围、许可证归属与风险限制。许可证的完整法律文本以仓库根目录的 [`License.md`](License.md) 为准；本文件不构成法律意见。

## 1. 上游项目与版本

FelixZip 是 **NanaZip 7.0.1935.0 的非官方二次修改版**。

- 直接上游：**NanaZip** — https://github.com/M2Team/NanaZip
  - 基线提交：`b41904d1c7d5ea8401af91b107f8f6c9411d3df5`（2026-12-18，`Update version.`）
  - NanaZip 本身 fork 自 7-Zip，并包含来自 7-Zip ZS、7-Zip NSIS 及多个第三方库的代码。
- 更上游：**7-Zip** — https://www.7-zip.org/ ，以及 NanaZip 已继承的其他上游组件。

### 非官方与无关联声明

本项目是独立第三方修改版，**与 M2-Team、NanaZip 作者/维护者、Igor Pavlov、7-Zip 官方及其关联方不存在任何隶属、合作、赞助、授权或背书关系**。本项目的任何问题、缺陷、修改或发布物均不代表上游项目，也不应由上游项目承担责任。

“NanaZip”“7-Zip”等名称仅用于如实说明代码来源、许可归属与兼容关系，相关名称、标识及商标归各自权利人所有。本项目不是 NanaZip 或 7-Zip 的官方发行版。

## 2. 二次修改说明

本仓库并非仅重命名原项目，而是对 NanaZip 7.0.1935.0 的源码进行了实际修改后重新编译。修改概览如下，逐文件清单见 [`MODIFICATIONS.md`](MODIFICATIONS.md)：

1. 对经典界面进行 Apple HIG 风格重构：圆角控件、配色、主工具栏大组件、窗口装饰边框。
2. 增加自定义壁纸、壁纸透明度与遮罩调节，并修复文件列表滚动时的壁纸残影/空白问题。
3. 美化“添加到压缩包”对话框，去除贴图式外观，采用圆角卡片式布局。
4. 路径栏支持直接输入路径并回车跳转。
5. 设置页增加壁纸与窗口边框相关选项，并统一圆角按钮外观。
6. 资源管理器右键菜单新增“FelixZip：添加到压缩包…”，并对多选文件/文件夹的并发调用做单对话框聚合。
7. 将应用与安装器图标替换为独立设计的 FelixZip“F”图形；不再使用 NanaZip 官方 Logo 的改色/改作版本。

本项目不包含、也不提供 NanaZip 官方商店版本、Sponge/Sponsor Edition 或任何付费服务的授权。若需原版或官方支持，请前往上游项目。

## 3. 许可证与第三方归属

| 内容 | 许可证/归属 | 说明 |
| --- | --- | --- |
| NanaZip 原创源码（非第三方、非 7-Zip 衍生部分） | MIT License，Copyright (c) M2-Team and Contributors | 原样保留于 `License.md` |
| 7-Zip 及 7-Zip 衍生源码（例如 `SevenZip`、`ZSCodecs` 等目录） | 7-Zip License：主要适用 GNU LGPL v2.1+；部分适用 BSD 3-Clause；RAR 解压引擎带 unRAR 许可限制 | 详见 `License.md` |
| NanaZip 官方 Logo/图标资源（`Assets` 目录中由 Shomnipotence 与原项目设计的部分） | CC BY-ND 4.0（署名—禁止演绎） | 上游原样资源仅按原许可保留用于归属；本项目已替换应用图标，不对官方 Logo 进行改作发布 |
| 第三方库与组件 | 各自原始许可证 | 保留在各源文件、目录及 `License.md` 中 |
| 本项目新增/修改部分 | MIT License（仅限作者有权许可的原创修改部分） | 不改变任何上游文件的原有许可证 |

### 二进制再分发提示

- 再分发本项目或其修改版本时，请保留 `License.md`、`NOTICE.md` 及其中涉及的版权、许可和免责声明。
- 7-Zip 的 RAR 解压引擎来自 unRAR 源码，受 **unRAR license restriction** 约束：**不得使用相关代码开发 RAR（WinRAR）兼容的压缩器**；详细原文见 `License.md`。
- 本仓库中可能仍保留少量未修改的上游图片/Logo 资源（例如上游文档或构建资源中），其版权属于原权利人，按 CC BY-ND 4.0 或其他原许可保留；它们不构成 FelixZip 的商标或官方背书。

## 4. 免责声明与责任限制

1. **按现状提供。** 本软件及源码按“现状（AS IS）”提供，不附带任何明示或默示担保，包括但不限于适销性、特定用途适用性、权属、不侵权、无缺陷、准确性、安全性、不中断或无恶意代码的担保。适用法律不允许排除的担保除外。
2. **使用风险自负。** 压缩、解压、覆盖、删除文件或处理不受信任的压缩包可能导致数据丢失、文件损坏、程序异常或系统安全问题。请在操作前备份重要数据，并自行评估文件来源与安全性。
3. **责任限制。** 在适用法律允许的最大范围内，作者、贡献者及再分发者不对因使用或无法使用本软件而产生的任何直接、间接、附带、特殊、惩罚性或后果性损失（包括但不限于数据丢失、业务中断、利润损失、设备损坏或第三方索赔）承担责任，即使已被告知发生此类损失的可能性。
4. **非官方修改版。** 本项目的修改、构建产物、发布包与问题处理均由本项目作者自行负责；上游项目及其作者不对本修改版承担任何责任或支持义务。
5. **合法使用。** 请仅在遵守适用法律法规及你拥有合法权限的前提下使用本软件。不得将本软件用于未经授权的访问、规避技术保护措施或其他违法用途。
6. **第三方渠道风险。** 请尽量从本仓库的 `dist/` 目录或作者明确列出的发布渠道获取构建产物，并核对校验和。从第三方镜像、网盘或改包渠道下载的文件可能被篡改，本项目不对其安全性负责。

## 5. 英文摘要 / English Summary

FelixZip is an **unofficial modified fork of NanaZip 7.0.1935.0** (which is itself based on 7-Zip and other upstream projects). It is **not affiliated with, endorsed by, sponsored by, or authorized by** M2-Team, the NanaZip maintainers, Igor Pavlov, or the 7-Zip project. Upstream names and marks are used only for factual attribution and compatibility description.

All upstream code and third-party components remain under their original licenses as described in `License.md`. Unmodified upstream logo assets remain under CC BY-ND 4.0; the FelixZip application icon is an original design. Original modifications made by this fork are offered under the MIT License, without changing the license of any upstream file. The software is provided **AS IS**, without warranty of any kind, and to the maximum extent permitted by law the authors accept no liability for data loss, damages, or other claims arising from its use. The unRAR license restriction applies: the RAR decompression code must not be used to develop a RAR (WinRAR) compatible archiver.