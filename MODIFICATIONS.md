# 相对上游的修改清单

- 上游项目：`M2Team/NanaZip`
- 基线提交：`b41904d1c7d5ea8401af91b107f8f6c9411d3df5`（2026-12-18，`Update version.`）
- 基线版本：`7.0.1935.0`
- 7-Zip 上游说明：NanaZip 本身基于 7-Zip 源码 fork；本清单仅列出 FelixZip 相对 NanaZip 基线的工作区差异，不重复列出上游自身历史。

## 修改概览

1. **界面与主题**：Apple HIG 风格圆角控件、柔和阴影、半透明卡片、大尺寸主工具栏、统一配色、中文界面优化；修复窗口缩放/最大化切换时组件绘制残缺。
2. **壁纸与窗口边框**：新增壁纸绘制、透明度调节、遮罩调节、边框装饰开关与预设；修复文件列表滚动时壁纸残影/记录条带/空白。
3. **压缩/解压对话框**：美化“添加到压缩包”对话框与解压对话框布局，去除贴图式外观；保留原有压缩参数与行为。
4. **路径栏**：支持直接输入路径并回车跳转（支持首尾空格与成对引号），Ctrl+L 聚焦。
5. **设置页**：新增壁纸与窗口边框设置项及对应资源。
6. **资源管理器右键**：新增 `--add-to-archive` 命令入口、右键动词注册，以及多选并发进程的共享内存队列聚合（只弹出一个“添加到压缩包”对话框）。
7. **图标资源**：将原 NanaZip 图标替换为独立设计的 FelixZip 图标（见 `Artwork/`），避免发布 NanaZip 官方 Logo 的改作版本。

## 修改的既有文件（49 个）

### 图标与网站资源（7）

- `Assets/NanaZip.ico`
- `Assets/NanaZip.png`
- `Assets/NanaZipPreview.ico`
- `Assets/NanaZipPreview.png`
- `Assets/NanaZipPreviewSfx.ico`
- `Assets/NanaZipSfx.ico`
- `Documents/Website/public/NanaZip.ico`

### K7User 主题与壁纸支持（5）

- `K7User/K7User.def`
- `K7User/K7User.h`
- `K7User/K7UserDarkMode.cpp`
- `K7User/K7UserPrivate.h`
- `K7User/K7UserStatic.vcxproj`

### 核心与界面工程（37）

- `NanaZip.Core/SevenZip/CPP/7zip/UI/FileManager/LangUtils.cpp`
- `NanaZip.Core/SevenZip/CPP/7zip/UI/GUI/ExtractDialog.cpp`
- `NanaZip.Core/SevenZip/CPP/7zip/UI/GUI/ExtractDialog.h`
- `NanaZip.UI.Classic/NanaZip.vcxproj`
- `NanaZip.UI.Classic/SevenZip/CPP/7zip/UI/Common/CompressCall.cpp`
- `NanaZip.UI.Classic/SevenZip/CPP/7zip/UI/Explorer/ContextMenu.cpp`
- `NanaZip.UI.Classic/SevenZip/CPP/7zip/UI/FileManager/App.cpp`
- `NanaZip.UI.Classic/SevenZip/CPP/7zip/UI/FileManager/FM.cpp`
- `NanaZip.UI.Classic/SevenZip/CPP/7zip/UI/FileManager/LangUtils.cpp`
- `NanaZip.UI.Classic/SevenZip/CPP/7zip/UI/FileManager/MenuPage.cpp`
- `NanaZip.UI.Classic/SevenZip/CPP/7zip/UI/FileManager/Panel.cpp`
- `NanaZip.UI.Classic/SevenZip/CPP/7zip/UI/FileManager/Panel.h`
- `NanaZip.UI.Classic/SevenZip/CPP/7zip/UI/FileManager/PanelItems.cpp`
- `NanaZip.UI.Classic/SevenZip/CPP/7zip/UI/FileManager/SettingsPage.cpp`
- `NanaZip.UI.Classic/SevenZip/CPP/7zip/UI/FileManager/SettingsPage.h`
- `NanaZip.UI.Classic/SevenZip/CPP/7zip/UI/FileManager/SettingsPage2.rc`
- `NanaZip.UI.Classic/SevenZip/CPP/7zip/UI/FileManager/SettingsPageRes.h`
- `NanaZip.UI.Classic/SevenZip/CPP/7zip/UI/FileManager/ViewSettings.cpp`
- `NanaZip.UI.Classic/SevenZip/CPP/Common/Lang.cpp`
- `NanaZip.UI.Classic/SevenZip/CPP/Common/Lang.h`
- `NanaZip.UI.Modern/NanaZip.Modern.FileManager.vcxproj`
- `NanaZip.UI.Modern/SevenZip/CPP/7zip/UI/Common/CompressCall.cpp`
- `NanaZip.UI.Modern/SevenZip/CPP/7zip/UI/FileManager/LangUtils.cpp`
- `NanaZip.UI.Modern/SevenZip/CPP/7zip/UI/FileManager/PanelItems.cpp`
- `NanaZip.UI.Modern/SevenZip/CPP/7zip/UI/FileManager/SettingsPage.cpp`
- `NanaZip.UI.Modern/SevenZip/CPP/7zip/UI/FileManager/SettingsPage.h`
- `NanaZip.UI.Modern/SevenZip/CPP/7zip/UI/FileManager/SettingsPage2.rc`
- `NanaZip.UI.Modern/SevenZip/CPP/7zip/UI/FileManager/SettingsPageRes.h`
- `NanaZip.UI.Modern/SevenZip/CPP/7zip/UI/FileManager/ViewSettings.cpp`
- `NanaZip.Universal/NanaZip.Universal.Windows.vcxproj`
- `NanaZip.Universal/SevenZip/CPP/7zip/UI/FileManager/LangUtils.cpp`
- `NanaZip.Universal/SevenZip/CPP/7zip/UI/GUI/CompressDialog.rc`
- `NanaZip.Universal/SevenZip/CPP/7zip/UI/GUI/ExtractDialog.cpp`
- `NanaZip.Universal/SevenZip/CPP/7zip/UI/GUI/ExtractDialog.h`
- `NanaZip.Universal/SevenZip/CPP/Common/Lang.cpp`
- `NanaZip.Universal/SevenZip/CPP/Windows/Control/Dialog.cpp`
- `NanaZip.ZS.Codecs/NanaZip.ZS.Codecs.vcxproj`

## 新增文件（5 个源/文档文件）

- `K7User/K7UserAppleTheme.cpp` — Apple HIG 界面主题与控件绘制
- `K7User/K7UserWallpaper.cpp` — 壁纸与遮罩绘制
- `Lang/zh-cn.txt` — 中文语言资源补充
- `Lang/zh-cn-universal.txt` — 通用对话框中文语言资源补充
- `NOTICE.md` — 归属、非官方声明、二改与免责声明

## 仓库级新增文件（相对纯 NanaZip 源码树）

- `ReadMe.md` — 已重写为 FelixZip 项目 README（上游原文件保存在 `Documents/Upstream-ReadMe.md`）
- `Artwork/` — 独立设计的 FelixZip 图标生成脚本与图片
- `Installer/` — FelixZip NSIS 安装脚本与载荷（路径已相对仓库根目录调整）
- `dist/` — 公开发布的安装包、便携包与 SHA256 校验文件

## 说明

- 本清单按 2026-12-28 的公开仓库整理；`Output/` 为本地构建中间产物，不纳入仓库。
- 上游原 `ReadMe.md` 与 `License.md` 的许可条款原样保留；二进制发行包内同时包含 `License.md` 与 `NOTICE.md`。