<p align="center">
  <img src="Artwork/FelixZip-icon-512.png" width="140" alt="FelixZip icon">
</p>

<h1 align="center">FelixZip</h1>

<p align="center">
  基于 <strong>NanaZip 7.0.1935.0</strong>（其本身源自 <strong>7-Zip</strong>）的 Windows 压缩软件非官方二改版
</p>

> [!IMPORTANT]
> **非官方声明：** FelixZip 是独立第三方修改版，与 **M2-Team、NanaZip 作者/维护者、Igor Pavlov、7-Zip 官方** 不存在任何隶属、合作、赞助、授权或背书关系。上游项目不对本修改版负责。
>
> 使用本项目即表示你已理解：软件按“现状”提供，不附带任何明示或默示担保；压缩/解压操作前请备份重要数据。完整归属、许可与免责声明见 **[NOTICE.md](NOTICE.md)**。

## 这是什么

FelixZip 不是简单改名或重新打包，而是在 **NanaZip 7.0.1935.0 源码**（基线提交 `b41904d1c7d5ea8401af91b107f8f6c9411d3df5`）基础上进行实际修改并重新编译的 Windows 10/11 x64 压缩软件。

- 直接上游：[M2Team/NanaZip](https://github.com/M2Team/NanaZip)
- 更上游：[7-Zip](https://www.7-zip.org/)（NanaZip 基于 7-Zip 源码 fork，并继承 7-Zip ZS / NSIS 及多个第三方库）
- 本项目定位：个人维护的非官方外观与体验改造版；不提供商业支持或官方兼容承诺

## 主要二改内容

| 类别 | 修改内容 |
| --- | --- |
| 界面重构 | 经典界面按 Apple HIG 风格改造：圆角控件、柔和阴影、半透明卡片、大尺寸主工具栏、统一配色与中文字体 |
| 壁纸系统 | 新增自定义壁纸、壁纸透明度/遮罩调节、窗口边框装饰开关与预设；修复文件列表滚动时的壁纸残影和空白条带 |
| 压缩对话框 | 移除贴图式外观，改为圆角卡片式“添加到压缩包”对话框，保持可调整压缩格式/等级/分卷/密码等原有能力 |
| 路径栏 | 支持直接输入路径（可含首尾空格或成对引号）回车跳转，Ctrl+L 聚焦路径栏 |
| 设置界面 | 设置页归类与圆角按钮统一，将壁纸和窗口边框设置集中到可视化选项页 |
| 资源管理器集成 | 右键菜单新增“FelixZip：添加到压缩包…”；多选文件/文件夹时聚合为单个压缩对话框；保留原有解压/智能解压/测试入口 |
| 图标 | 使用独立设计的“F”图标替换 NanaZip 改色图标，避免发行受 CC BY-ND 约束的官方 Logo 改作版本 |
| 稳定性 | 修复界面缩小/放大/最大化切换时的组件绘制残缺、壁纸滚动残影等问题（详见 `MODIFICATIONS.md`） |

逐文件修改清单见 **[MODIFICATIONS.md](MODIFICATIONS.md)**。上游原有 `ReadMe.md` 已保存到 [`Documents/Upstream-ReadMe.md`](Documents/Upstream-ReadMe.md) 以便对照。

## 下载与使用

构建产物位于本仓库 [`dist/`](dist/) 目录，也会同步发布到 [GitHub Releases](https://github.com/fengmingdahyh/FelixZip/releases)：

- `FelixZip-Setup-7.0.1935.0-x64.exe` — Windows 10/11 x64 安装包（NSIS，可静默安装）
- `FelixZip-7.0.1935.0-x64-portable.zip` — 便携版压缩包
- `FelixZip-7.0.1935.0-modified-source.zip` — 修改源码归档（Releases 附件）
- `SHA256SUMS.txt` — 校验和

安装：

```powershell
# 常规安装：双击安装包，或运行：
.\FelixZip-Setup-7.0.1935.0-x64.exe /S /D=E:\FelixZip
```

主要功能：

- 支持 7z / ZIP / RAR 解压（RAR 解压受 unRAR 限制，不提供 RAR 压缩器）/ TAR / GZ / BZ2 / XZ 等 NanaZip/7-Zip 原有格式能力
- 工具栏“添加到压缩包”、解压到当前文件夹、解压到同名文件夹、智能解压
- 资源管理器右键“FelixZip：添加到压缩包…”（普通文件与文件夹均支持，多选聚合为一个对话框）
- 设置页可配置壁纸、透明度、窗口边框与常规选项

## 构建

环境要求：Windows 10/11 x64、Visual Studio 2022 Build Tools（C++ 桌面工作负载）、Windows SDK、.NET/NuGet 恢复能力。

```powershell
# 在仓库根目录（Visual Studio 开发者命令提示符或已加载 vcvars64 的环境）
msbuild .\NanaZip.UI.Classic\NanaZip.vcxproj /restore /m /nologo /p:Configuration=Release /p:Platform=x64 /p:PreferredToolArchitecture=x64

# 主程序输出通常位于：
# .\Output\Binaries\Release\x64\NanaZip.exe
```

安装包构建（可选）：

```powershell
# 需要 NSIS 3.x，且先更新 Installer\payload 内的 FelixZip.exe
makensis .\Installer\FelixZip.nsi
```

> 说明：本仓库为便于公开托管，未包含 `.github` CI 工作流；`Output/` 等构建中间产物已在 `.gitignore` 中忽略。公开仓库中的构建脚本与文件路径已调整为仓库内相对路径。

## 许可证与合规

本项目保留上游全部许可证文本，**不改变任何上游文件原有许可**：

| 内容 | 许可证 / 归属 |
| --- | --- |
| NanaZip 原创源码部分 | MIT License，Copyright (c) M2-Team and Contributors |
| 7-Zip 及 7-Zip 衍生源码部分 | 7-Zip License：GNU LGPL v2.1+（主要）、BSD 3-Clause（部分）、unRAR license restriction（RAR 解压引擎） |
| 第三方库 | 各自原始许可证（保留在对应源文件/目录） |
| 上游未修改的 Logo/图形资源（如仍保留） | CC BY-ND 4.0；按原样保留并署名，不改作发行 |
| FelixZip 作者原创的修改/新增部分 | MIT License（仅限有权许可的原创部分） |

**重要提示：**

- 完整许可证原文：[License.md](License.md)；归属与非官方声明：[NOTICE.md](NOTICE.md)。
- **unRAR 限制：** 包含的 RAR 解压引擎来自 unRAR 源码，**不得用于开发 RAR（WinRAR）兼容的压缩器**。
- **商标与名称：** “NanaZip”“7-Zip”等名称仅用于说明代码来源、许可归属与兼容关系；相关名称、标识与商标归各自权利人所有。
- **非官方：** 本项目不是 NanaZip 或 7-Zip 官方发行版；请勿将本项目表述为官方版本或获得官方认可。

## 免责声明（摘要）

本软件及源码按 **“AS IS”** 提供，不附带任何明示或默示担保。在适用法律允许的最大范围内，作者与贡献者不对因使用或无法使用本软件产生的任何直接、间接、附带或后果性损失负责，包括数据丢失、文件损坏、业务中断或第三方索赔。请在使用前备份数据，并自行评估压缩包来源与安全性。

完整条款以 **[NOTICE.md](NOTICE.md)** 与 **[License.md](License.md)** 为准；本 README 仅为摘要，不构成法律意见。

## 相关文档

- [NOTICE.md](NOTICE.md) — 上游归属、非官方声明、二改说明、许可证与免责声明
- [MODIFICATIONS.md](MODIFICATIONS.md) — 相对上游基线的逐文件修改清单
- [License.md](License.md) — 上游完整许可证原文（原样保留）
- [Documents/Upstream-ReadMe.md](Documents/Upstream-ReadMe.md) — NanaZip 上游原 README
- [Artwork/](Artwork/) — FelixZip 独立图标源码与生成图

---

**上游致谢：** 感谢 Kenji Mouri (MouriNaruto) 与 M2-Team、Igor Pavlov 以及 NanaZip / 7-Zip / 7-Zip ZS 等所有上游与第三方开源贡献者。没有这些上游工作，就没有本修改版。