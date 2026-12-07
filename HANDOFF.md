# Mem Reduct+ 二次开发交接文档（Handoff Guide）

> 本文档用于将 `D:\Project\memreduct` 的二次开发工作无缝交接给其他 AI 或开发者。请先完整阅读本文件再动手修改代码。

---

## 1. 项目概览与仓库信息

- **本地代码路径**：`D:\Project\memreduct`
- **本地依赖路径**：`D:\Project\routine`（`henrypp/routine` 兄弟目录，仅用于本地语法检查与参考，编译由 GitHub Actions 自动拉取）
- **Git 远程配置**：
  - `origin`：`https://github.com/2523472604/memreduct-plus.git`（用户个人仓库，推送目标）
  - `upstream`：`https://github.com/henrypp/memreduct.git`（上游原作者仓库，**切勿向其推送**）
- **当前分支**：`main`
- **基准版本**：基于上游稳定发布标签 **`v.3.5.1`**（commit `2f5c55d`）
- **最新提交**：
  - `885761e`：`feat: add CPU monitor, 3-ring modern UI, tray hover flyout & GitHub Actions build`
  - `f33f527`：`fix: enlarge main window height, add clean status feedback, bigger squircle tray icon, restore lightweight native tooltip`
  - `9f20263`：`docs: add HANDOFF.md for project continuation`
  - `6a07f6e`：`feat: real stage progress line on clean button, fix stuck busy state without elevation`
  - `1c5dc8d`：`perf: cache back buffer and fonts, release them in the tray`
  - `23bc347`：`style: drop the divider line from the dual-line tray icon`
  - `2913dff`：`docs: rewrite README for the fork`
  - `85cb319`：`fix: override the dark-red window border of the routine dark theme`
  - `b055b67`：`docs: record the window border fix in the handoff notes`
  - `5cf390a`：`feat: keyboard access, settings button, memory-aware action colour`
  - `0ff3a15`：`ci: verify built binary, add release workflow; docs: downloads, unsigned note, limits`
- **已发布的版本**：`v3.5.1-plus.1`（tag 打在 `0ff3a15`，GitHub Release 内含 `memreduct-plus-x64.zip` 与 `SHA256SUMS.txt`；exe `401,920` 字节，sha256 `10E57105E80BE235BBC843380094F4DF7E44C4F5D7C135780827E2FAD0D0A4CF`）

### ⚠️ 重要版本说明（为什么基于 `v.3.5.1` 而不是上游 `master`）
上游 `henrypp/memreduct` 的 `master`（未发布的 `v3.5.3`）依赖作者**未公开推送的私有新版 `routine` 库**（例如 3 参数的 `_r_config_getulong`、`_r_fs_getvolumemountpoints` 等）。公开仓库 `https://github.com/henrypp/routine` 停留在 `f768aeaaf69b63819fe0500ed64f456b60ba02f7`（2025 年初 API）。
- **结论**：必须保持基于 `v.3.5.1` 且在 `.github/workflows/build.yml` 中锁定 `henrypp/routine` 为 `f768aeaaf69b63819fe0500ed64f456b60ba02f7`，否则 GitHub Actions 会因 API 不匹配报错。

---

## 2. 用户核心需求与红线约束

1. **只改样式 + 增加 CPU 监控，绝不动核心清理逻辑**：
   - 原版 `_app_memoryclean`、`SettingsProc`、热键、自动清理、UAC 提权、右键托盘菜单、语言包机制**保持原样**。
2. **极致低内存占用**：
   - 保持纯 Win32 C 实现，**不要引入 WebView / Electron / 复杂常驻悬浮弹窗**。
   - 托盘悬停已按用户要求精简为 **0 额外内存** 的 Windows 原生 4 行文字提示（物理内存 / 虚拟内存 / 系统工作集 / CPU）。
3. **操作目录优先放在 D 盘**：工作目录保持在 `D:\Project\memreduct`。
4. **编译方式**：本机无 Visual Studio / MSVC，统一走 **GitHub Actions（`windows-latest` + MSBuild）** 云端编译 `x64 Release` 便携版。

---

## 3. 代码结构与改动清单

| 文件 | 改动类型 | 职责说明 |
| :--- | :---: | :--- |
| `src/ui_modern.h` | 新增 | 现代 UI、CPU 采样、清理状态回调、双行托盘图标接口声明 |
| `src/ui_modern.c` | 新增 | 核心 UI 渲染模块（~780 行纯 C）：<br>1. **CPU 采样**：`GetSystemTimes()` 差值计算 `0~100%`<br>2. **动态 GDI+ Flat API**：运行时加载 `gdiplus.dll`，绘制抗锯齿圆环进度条、圆角卡片、自定义复选框<br>3. **主窗口双缓冲重绘**：顶部三圆环卡片（物理内存 / 虚拟内存 / CPU，支持深浅主题随 `_r_theme_isenabled()` 切换）+ 中部 7 项中文清理区域（与 `ReductMask2` 双向同步，`备用列表*` 与 `备用列表(无优先级)` 互斥）+ 底部全宽清理按钮（支持 `正在清理...` → `✓ 已释放 X.XX GB` 3 秒绿色反馈）<br>4. **清理进度线**：`_ui_clean_begin()` / `_ui_clean_stage()` 在按钮底边内侧画 3px 细进度线（轨道 = 白色 16% 叠加在按钮底色上，填充 = 88%），文字上移让位，右侧小号 `n/N` 阶段计数；`_ui_blend()` 做不透明混色，避免 GDI+ 无渐变刷<br>5. **双行托盘图标（无分隔线）**：上行物理内存 %（带原版警告/危险变色）+ 下行高对比度亮冰青色 CPU %；早期版本两行之间有一条 1px 灰线，在 16px 图标上会让两行数字读成"分数 48/6"，已按用户要求删除（`23bc347`），字号比例调为 `0.58f` / `0.50f`<br>6. **绘制资源缓存（低内存）**：双缓冲 `HDC`/`HBITMAP` 与 7 个 `HFONT` 只在窗口尺寸或 DPI 变化时重建（`_ui_backbuffer()` / `_ui_fonts_update()`），不再每次 `WM_PAINT` 新建销毁；`_ui_update_metrics()` 比较上次绘制的指标，完全没变就不重绘；`_ui_uninit()` 统一释放；窗口收起进托盘（`WM_SHOWWINDOW` 且 `wparam==FALSE`）时 `_ui_release_cache()` 立即释放双缓冲，托盘静置时不占这 4 MB<br>7. **进度线动画**：`_ui_anim_to()` 用 easeOutCubic（`1-(1-t)^3`）在 `UI_ANIM_MS`(120ms) 内推进 `line_frac`，`_ui_fade_done()` 用 `UI_ANIM_FADE_MS`(160ms) 把按钮从忙碌蓝渐变到完成绿；清理在 UI 线程同步执行，故用 `_ui_pump_paint()` 只派发 `WM_PAINT`/`WM_ERASEBKGND`/`WM_TIMER` 让动画在阶段之间真实走起来（不派发鼠标/键盘，避免重入清理）；双缓冲创建失败时自动退回直接画到 `hdc_out`<br>8. **交互细节**：清理按钮不再占满整行，右侧留出方形齿轮按钮（`g_ui.gear_rect`）打开设置；空闲时按钮随内存压力变色（`>= danger_level` 红 `0xDC2626`、`>= warn_level` 橙 `0xEA580C`）；`Space`/`Enter` 触发清理（`_ui_trigger_clean()`），聚焦时按钮画 2px 焦点环 |
| `src/main.h` | 最小修改 | 在 `STATIC_DATA` 中新增 `ULONG cpu_prev;`；导出 `extern STATIC_DATA config;`、`_app_drawbackground`、`_app_iconredraw` |
| `src/main.c` | 最小钩子 | 仅接入生命周期、绘图、鼠标交互与状态回调：<br>- `DlgProc` 的 `WM_INITDIALOG`：`_ui_fix_borders ()` 修正 routine 深色主题写死的暗红窗口边框（`WND_BORDER_CLR` = `RGB(0x90,0x10,0x20)`，见 `routine\src\rapp.c:4990` `_r_theme_setwindowframe`），改为卡片边框色 `RGB(0x32,0x37,0x44)`；`SettingsProc` 的 `RM_INITIALIZE` 与 `IDM_USEDARKTHEME` 分支同样调用，故设置窗口/命令框也一并修正<br>- `_app_memoryclean`：`_ui_clean_begin (hwnd, mask)` 统计本次要跑的阶段数；**每个 `NtSetSystemInformation` 阶段之后各加一行 `_ui_clean_stage (hwnd)`** 推进进度线（顺序：工作集 → 系统工作集 → 已修改页面 → 备用列表 → 备用列表(无优先级) → 注册表 → 合并列表）；清理后 `_ui_notify_cleaned` + `_app_iconredraw`；取消确认、无 UAC 权限时调 `_ui_on_timer` 复位按钮（无权限分支原先会一直卡在 `正在清理...`，已修）<br>- `_app_timercallback`：更新 CPU、绘制双行托盘图标、设置 4 行原生 Tooltip、刷新 UI<br>- `DlgProc`：挂载 `WM_INITDIALOG` / `WM_DESTROY` / `WM_ERASEBKGND` / `WM_PAINT` / `WM_MOUSEMOVE` / `WM_MOUSELEAVE` / `WM_SETCURSOR` / `WM_LBUTTONDOWN` / `WM_TIMER` / `WM_DPICHANGED` / `WM_SHOWWINDOW` / `IDM_USEDARKTHEME`，以及键盘三件套 `WM_SETFOCUS` / `WM_KILLFOCUS`（通知 UI 画焦点环）/ `WM_KEYDOWN`（`VK_SPACE`、`VK_RETURN` → `_ui_trigger_clean()`，`return TRUE` 吞掉消息避免 Dialog 默认按钮被按两次） |
| `src/resource.rc` | 最小修改 | `IDD_MAIN` 对话框尺寸调整为 `340, 282`（旧 `IDC_LISTVIEW` 与 `IDC_CLEAN` 保留在模板中并隐藏，确保兼容） |
| `memreduct.vcxproj` / `.filters` | 最小修改 | 注册 `src\ui_modern.c` 与 `src\ui_modern.h` |
| `.github/workflows/build.yml` | 新增 | 自动拉取 `memreduct` 与锁定版 `routine`，自动探测 `PlatformToolset`（v143/v145），编译 `Release|x64`；`Verify produced binary` 步骤校验 PE 头、体积区间（300KB–2MB）与四个 UTF-16 标记串（`dwmapi.dll`、`gdiplus.dll`、`%lu/%lu`、`TrayColorBg`），并输出 sha256 到 Job Summary；打包 `memreduct-plus-x64.zip` + `SHA256SUMS.txt`，上传 artifact `memreduct-plus-x64` |
| `.github/workflows/release.yml` | 新增 | `push` 标签 `v*` 或手动触发：同样的编译流程 + 打包 + `softprops/action-gh-release@v2` 发 GitHub Release（`generate_release_notes: true`，附件 zip 与 `SHA256SUMS.txt`） |

---

## 4. 编译规范与踩坑避雷（必读！）

`memreduct.vcxproj` 开启了严格编译选项：**纯 C (`stdclatest`) + `/Gz` (`__stdcall`) + `/W3` + `/WX`（警告视为错误）+ `/sdl`**。修改代码时务必遵守：

1. **禁止直接写 UTF-8 中文裸字面量**：
   - MSVC 未开启 `/utf-8` 时在英文 `windows-latest` Runner 上按 CP1252 解析中文会乱码或触发 `/WX` 编译失败。
   - **规范**：`src/ui_modern.c` 中的中文字符串**统一使用纯 ASCII 的 `\uXXXX` 宽字符转义**（例如 `L"\u7269\u7406\u5185\u5B58"`）。
2. **禁止使用 C++ 头文件（如 `<gdiplus.h>`）**：
   - 整个工程按 C 编译；GDI+ 必须通过 `ui_modern.c` 中的 Flat API 函数指针调用，且每个函数指针显式带 `WINAPI`。
   - 结构体成员统一用 `fn_*` 前缀（避免与 `<windowsx.h>` 中的 `DeletePen` / `DeleteBrush` 宏冲突）。
3. **Config API 为 2 参数版本**：
   - 使用 `_r_config_getulong(key, def)`、`_r_config_getboolean(key, def)`、`_r_config_setulong(key, val)`（不要传第 3 个 `NULL` 参数）。
4. **不要使用未声明的 `min`/`max` 或 `MAXULONG`**：
   - 使用 `ui_modern.c` 里的 `UI_MIN` / `UI_MAX` 和标准常量 `0xFFFFFFFFUL`。

---

## 5. 本地快速语法校验 & 推送发布流程

### 每次改完代码、推送前，务必先用本机 Clang 做一次语法和类型检查：
```powershell
& "D:\Windhawk\Compiler\bin\clang++.exe" -x c -std=c23 -target x86_64-w64-mingw32 `
  -I"D:\Project\routine\src" -I"D:\Project\memreduct\src" `
  -D_UNICODE -DUNICODE -DWIN32_LEAN_AND_MEAN -DAPP_HAVE_AUTORUN -DAPP_HAVE_SKIPUAC -DAPP_HAVE_TRAY -DAPP_HAVE_UPDATES -DNDEBUG `
  -DEXTERN_C_START= -DEXTERN_C_END= -DDECLSPEC_ALLOCATOR= -DDECLSPEC_NOALIAS= -D_In_= -D_Out_= -D_In_opt_= -D_Out_opt_= -D_Inout_= -D_Inout_opt_= `
  -Wall -Wextra -Wno-pragma-pack -Wno-unknown-pragmas -Wno-unused-parameter -ferror-limit=100 -fsyntax-only `
  "D:\Project\memreduct\src\ui_modern.c" "D:\Project\memreduct\src\main.c" 2>&1 | Select-String -Pattern "(ui_modern|main\.c|main\.h):.*(error|warning):"
```
*(正常结果应无 `ui_modern` 报错/警告，仅剩上游 `main.c` 末尾一行无关紧要的 `CmdlineInstall` switch 提示。)*

### 推送并触发 GitHub Actions 编译：
```powershell
cd D:\Project\memreduct
git push origin main
```
推送后前往 `https://github.com/2523472604/memreduct-plus/actions` 等待 **`Build Mem Reduct+ (x64)`** 完成，下载 Artifact **`memreduct-plus-x64`** 到 `D:\Project\memreduct\dist` 即可测试。

### 用脚本自动取产物（本机）
```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File D:\Project\memreduct\dist\fetch-build.ps1 -Sha <完整 40 位 sha>
```
轮询 Actions → 下载 artifact → 解包出 `dist\memreduct-plus-x64-portable\memreduct.exe` 并打印 sha256。**必须传完整 SHA**（脚本按 `head_sha -eq $Sha` 比较，短 SHA 会一直 waiting）。脚本第 3 行内嵌 GitHub token，`dist\` 已在 `.git/info/exclude` 中忽略，不要提交。

### 发版
```powershell
git tag -a v3.5.1-plus.N -m "..."   # N 递增
git push origin v3.5.1-plus.N        # 触发 release.yml
```

### 覆盖正在运行的 exe（应用以管理员权限运行）
普通权限的 PowerShell 既 `Stop-Process` 不掉它，也删不掉/覆盖不了 exe；但**重命名可以**：
```powershell
Rename-Item 'D:\MemReductPlus\memreduct.exe' 'memreduct-old.exe'
Copy-Item 'D:\Project\memreduct\dist\memreduct-plus-x64-portable\memreduct.exe' 'D:\MemReductPlus\memreduct.exe'
```
新二进制要等用户从托盘退出、重新启动才会生效。

---

## 6. 当前状态与待办
- `main` 与 `origin/main` 同步（HEAD = `0ff3a15`），已发版 **`v3.5.1-plus.1`**（Release 附件 `memreduct-plus-x64.zip` + `SHA256SUMS.txt`）。
- 用户实际使用的程序目录：**`D:\MemReductPlus\`**（便携模式，`memreduct.ini` 与 exe 同目录；`memreduct-old.exe` 是上一版备份，可删）。**改完代码要同步更新的就是这里**，不是 `dist`。
- 已落地：三环主界面、清理流光推进与水平矢量小火箭加速动画（按钮圆角裁剪内绘深蓝座舱底色 + 电光蓝流光推进与青色尾流 + 4 条水平速度线 + 底部发光轨道 + 0° 水平飞行小火箭，珊瑚橙尾翼/整流罩 + 纯白对称机身 + 发光青色舷窗 + 3 层动态尾焰 + 4 颗尾迹火星；阶段间 smoothstep 动量加速，完成时 `_ui_anim_launch()` 触发 `-4°` 抬头指数级加力冲刺冲出按钮右侧，再衔接 220ms 翠绿扫光完成反馈）、键盘 `Space`/`Enter`、右下角齿轮设置入口、危险态按钮变色、双行托盘图标（无分隔线）、4 行原生托盘提示、暗红窗口边框修正、绘制资源缓存与托盘静置释放。
- 待办 / 可选项：
  1. README 仍缺真实截图（应用需管理员权限启动，助手无法自行截屏）。拿到截图后放 `docs\screenshot-main.png` 并在 README 引用。
  2. 代码签名（未签名导致 SmartScreen 提示，需要证书，暂无）。
  3. x86 / ARM64 产线、安装包（当前只有 x64 便携版）。
  4. 托盘静置时 `FreeLibrary (gdiplus.dll)` 可再省约 2 MB（尚未做）。
  5. 用户明确**不要**的功能：清理历史 / 阶段明细记录（原方案第 4 条）。
