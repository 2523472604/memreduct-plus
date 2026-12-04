<h1 align="center">Mem Reduct+</h1>

<p align="center">
	<em>把老牌内存清理工具 Mem Reduct 的界面重做成现代风格 —— 清理内核一行没改。</em>
</p>

<p align="center">
	<a href="https://github.com/2523472604/memreduct-plus/actions/workflows/build.yml"><img src="https://github.com/2523472604/memreduct-plus/actions/workflows/build.yml/badge.svg" /></a>
	<a href="https://github.com/2523472604/memreduct-plus/releases"><img src="https://img.shields.io/github/v/release/2523472604/memreduct-plus?style=flat-square&include_prereleases&label=version" /></a>
	<a href="https://github.com/2523472604/memreduct-plus/blob/main/LICENSE"><img src="https://img.shields.io/github/license/2523472604/memreduct-plus?style=flat-square" /></a>
	<img src="https://img.shields.io/badge/platform-Windows%207%20SP1%2B%20x64-0078D4?style=flat-square" />
	<img src="https://img.shields.io/badge/exe-400%20KB-2ea44f?style=flat-square" />
</p>

-------

## 这是什么

本项目是 [henrypp/memreduct](https://github.com/henrypp/memreduct) **v3.5.1** 的二次开发分支，只做界面与呈现层的重做，**内存清理逻辑、热键、自动清理、命令行、多语言机制全部沿用原版**。

原版用未文档化的 Native API（`NtSetSystemInformation`）清理系统工作集、工作集、待命列表、已修改页面列表与注册表缓存，释放量视情况约 10%–50%。这些行为在本分支里完全没有改动，改动只发生在"看得见的地方"。

## 与原版的区别

| | 原版 3.5.1 | Mem Reduct+ |
|---|---|---|
| 主界面 | Win32 原生控件拼装 | 自绘圆角卡片 + GDI+ 抗锯齿，深/浅主题跟随系统 |
| 内存信息 | 文本列表 | 三个圆环：**物理内存 / 虚拟内存 / CPU** |
| CPU 监控 | 无 | 有（`GetSystemTimes` 差值，1 秒粒度） |
| 清理反馈 | 无（点下去就卡住到结束） | 按钮底部细进度线 + 阶段计数 `n/N`，每阶段 120ms 缓动，完成后 160ms 蓝→绿渐变并显示释放量 |
| 托盘图标 | 单行内存百分比 | 双行：上行内存 %，下行 CPU %；仍保留原版的警告/危险变色 |
| 托盘提示 | 单行 | 4 行原生提示：物理内存 / 虚拟内存 / 系统缓存 / CPU |
| 键盘操作 | 仅鼠标 | `Space` / `Enter` 直接触发清理，聚焦时主按钮有焦点环 |
| 设置入口 | 菜单栏 / 托盘右键 | 主界面右下角的齿轮按钮，一键打开设置 |
| 资源占用 | 极小 | 同样极小：**无新增运行时依赖**，GDI+ 由 `gdiplus.dll` 运行时动态加载，窗口收起进托盘时立即释放双缓冲与 GDI+ 句柄 |
| 体积 | ~300 KB | ~400 KB，单文件，无安装包 |

界面颜色、字体、间距全部按 DPI 单位换算（`_r_dc_getdpi`），100%–200% 缩放下布局不变形。新界面的文案是硬编码中文（`L"\u5DE5\u4F5C\u96C6"` 这种 ASCII 转义形式），原版的语言包机制仍然作用于设置对话框、托盘菜单等原有界面。

## 下载与使用

**方式一（推荐）**：到 [Releases](https://github.com/2523472604/memreduct-plus/releases) 下载最新版本的 `memreduct-plus-x64.zip`，解压即用。同页附 `SHA256SUMS.txt`，可用 `certutil -hashfile memreduct-plus-x64.zip SHA256` 校验。

**方式二**：在 [Actions](https://github.com/2523472604/memreduct-plus/actions/workflows/build.yml) 里点开任意一次成功的构建，下载页面底部的 `memreduct-plus-x64` artifact（保留 90 天）。

- 需要**管理员权限**（清理 Native API 必须提权），首次启动会弹 UAC。
- 语言包在 `i18n\` 目录，`memreduct.lng` 是界面字符串。
- **便携模式**：把 `memreduct.ini` 放在 exe 同目录即启用（推荐，整个文件夹可搬走）；删除它则回落到 `%APPDATA%\Henry++\Mem Reduct\`。
- **开机自启**会写入 `HKCU\...\CurrentVersion\Run`，**跳过 UAC 提示**会用计划任务 `memreductTask` 实现 —— 两者都记录**当前 exe 的绝对路径**，所以：

> ⚠️ 移动或重命名 exe 之后，请重新勾选一次「开机自启」与「跳过 UAC 提示」，让注册表和计划任务指向新路径，否则会静默失效。

> 本程序**没有代码签名**，首次运行时 Windows SmartScreen 可能提示"已保护你的电脑"，选择"更多信息 → 仍要运行"即可。校验哈希请以 Releases 页的 `SHA256SUMS.txt` 为准。

## 从源码构建

### GitHub Actions（推荐）

推送即触发 [`.github/workflows/build.yml`](.github/workflows/build.yml)：自动检出 `henrypp/routine` 的固定提交、探测已安装的 MSVC 工具集、编译 x64 Release、**校验产物**（PE 头、体积区间、UI 关键标记串），然后打包上传 artifact 并写入 `SHA256SUMS.txt`。

打一个 `v*` 标签会额外触发 [`.github/workflows/release.yml`](.github/workflows/release.yml)，把同样的产物发成 GitHub Release：

```bat
git tag v3.5.1-plus.1
git push origin v3.5.1-plus.1
```

### 本地

需要 VS 2022+（v143，或已装 v145 工具集）+ Windows SDK，并在 **Developer Command Prompt** 里执行。

`memreduct.vcxproj` 里写死的是 `..\routine\src\`，所以两个仓库必须是**同级目录**：

```
D:\Project\
├─ memreduct\      ← 本项目
└─ routine\        ← 上游公共库
```

```bat
git clone https://github.com/2523472604/memreduct-plus
git clone https://github.com/henrypp/routine
cd routine
git checkout f768aeaaf69b63819fe0500ed64f456b60ba02f7
cd ..\memreduct
msbuild memreduct.sln /p:Configuration=Release /p:Platform=x64
```

> `.gitmodules` 里的路径写作 `path = ../routine`（仓库外），因此 `git clone --recurse-submodules` **不会**把它放到正确位置，请按上面的目录结构手动 clone。

**编译约束**（改代码前请务必了解，否则 CI 会红）：

- 纯 C（`stdclatest`）+ `/Gz`（默认 `__stdcall`）+ `/W3` + **`/WX`（警告即错误）** + `/sdl`
- `routine` 必须锁定上面的提交：上游 master 依赖作者未公开的 routine 新版 API，直接跟 master 会编译失败
- 中文必须写成 `L"\u6b63\u5728\u6e05\u7406"` 这种 ASCII 转义，源文件不要带 BOM/非 ASCII
- 不要 `#include <gdiplus.h>`，GDI+ 走 Flat API 函数指针（成员前缀 `fn_*`，避开 `windowsx.h` 的 `DeletePen`/`DeleteBrush` 宏）

更多细节（文件职责、消息钩子、清理阶段与进度线的对应关系）见 [`HANDOFF.md`](HANDOFF.md)。

## 已知限制

- 清理过程在 UI 线程同步执行（原版架构）：进度线与按钮动画会正常刷新，但清理期间点开设置、拖动窗口这类操作要等清理结束。
- 清理阶段的进度是"每阶段一格"，不是字节级进度 —— Native API 不提供中间进度。
- 目前只产出 **x64 便携版**，没有 x86/ARM64 与安装包；exe 未做代码签名。
- 托盘图标以 100% DPI 下的 16×16、150% 下的 24×24 为设计基准，再大也不会有更多细节。

## 许可证与致谢

本项目以 **GPL-3.0** 发布，与原版一致；再分发时请保留许可证与原作者版权声明。

- 上游项目：[henrypp/memreduct](https://github.com/henrypp/memreduct)，(c) 2011-2025 Henry++
- 公共代码：[henrypp/routine](https://github.com/henrypp/routine)
- 本分支的界面改造与 CI：见提交历史

> 本项目与原作者无关，不是官方分支。原版的捐赠链接（Bitcoin / Ethereum / PayPal）属于 Henry++，请直接支持上游。
