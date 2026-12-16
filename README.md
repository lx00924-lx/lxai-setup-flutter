# LxAI Windows 安装器（自研 · Flutter 自绘）

替代 LxAI 项目里那套 Inno Setup 安装器。

**当初为什么换掉 Inno（2026-10-04 修正措辞）**：先前这里写的是"后者只能换向导图，
版式改不动"——这话**不准确**。旧的那份 `.iss` 其实有 `[Code]` 段，用 Pascal Script
往安装页上动态贴了图片+标题+描述做幻灯片，不只换了图。
真正的限制是：**只能在 `WizardForm` 既定版式里做加法**，按钮行、页面框架这些改不动；
要再往下走就得上第三方皮肤 DLL（botva2 / InnoUI 那类），属于不受支持的注入式做法
（未签名 DLL、非官方 API、跨 Inno 版本与 DPI 都脆）。自研 Flutter 是为了**用正常 UI
框架拿到完整控制权**，代价是 ~28 MB 的 Flutter 运行时、且做不成单文件。

**当前状态：全部里程碑只差 M5。** Flutter 版 M0 / M1 / M2 / M4 已完成
（无边框四步向导 + 真实安装引擎：解包素材、写文件、建快捷方式、写注册表卸载项、
清占用进程、覆盖安装、开机自启 + 完整卸载流程含 VBS 延迟自毁）；
**原生版（现在的主线，见下方「原生版」与「N2」两节）已经把 M3 也做完了** ——
`tool\build-installer.ps1` 一键出 25.5 MB 单文件、卸载器、快捷方式、开机自启全部落地并实测。
**未完成：M5（代码签名 / 对接自更新）**；另有 UAC 提权分支**代码已写完、只是没专门实测**
（默认装 `%LOCALAPPDATA%` 走不到那条分支，已决定不单独验证；见文末 N2 收尾）。

> 🔀 **2026-10-04：单文件这条路上，已决定改走原生方案。**
> 上面这套 Flutter 版**暂时保留可用**（它把安装逻辑都写清楚了，是原生版的行为参照），
> 但不再往"单文件"方向投入 —— Flutter 的 exe 做不到自带运行时。
> 新的原生安装器在 [`native/`](./native/)（**C++ + WebView2**，N0 已完成）：
> 单 exe、零运行时依赖、界面用 HTML/CSS 写。详见下方「原生版」一节。

## 跑起来

```powershell
flutter run -d windows              # 开发（热重载）
flutter build windows --release     # 产物：build\windows\x64\runner\Release\lxai_setup.exe
powershell -File tool\build-payload.ps1     # 把 App 产物 + 私有 Python + 许可文本铺进 payload\
powershell -File tool\build-installer.ps1   # 拼成单文件 exe，产物在 output\
```

⚠️ `build-payload.ps1` 会**整个覆盖** `payload\app` 和 `payload\python`，而 App 产物它优先取
`..\flutter-app\...\Release`（打包目录）、取不到才回退源码仓。所以**跑之前先确认那处的产物是最新的**
—— 否则会把 payload 里较新的 App 换回旧版，而脚本只在"用了源码仓"时才会警告。

**开发期必须把 `payload\` 和 exe 放在一起**（引擎会从 exe 所在目录逐级向上找它），
所以现在还不是"一个 exe 拷到哪都能装"的形态 —— 原因与出路见「单文件安装包」一节。

## 结构

| 路径 | 职责 |
| :--- | :--- |
| `lib/main.dart` | 入口：无边框窗口（820×620、固定尺寸、居中、系统标题栏交给自绘）；命令行开关解析 |
| `lib/app.dart` | 四步状态机（欢迎 / 选项 / 进度 / 完成）+ 卸载确认；**唯一接安装引擎的地方** |
| `lib/theme/brand.dart` | 全部配色与**窗口尺寸** token；改观感只改这里，页面里不写死颜色 |
| `lib/core/installer_engine.dart` | 安装引擎：铺文件 → 建快捷方式 → 注册表 → 部署卸载器 |
| `lib/core/uninstaller.dart` | 卸载流程：删文件、清注册表/快捷方式、VBS 延迟自毁；用户数据默认保留 |
| `lib/core/registry.dart` · `shortcut.dart` · `ps.dart` | 注册表、快捷方式、PowerShell 调用（均走 `.ps1` + `-File`） |
| `lib/pages/` | 欢迎 / 选项 / 进度 / 完成 / 卸载确认 |
| `lib/widgets/` | 自绘标题栏、左侧品牌区、主次按钮 |
| `tool/build-payload.ps1` | 组装 `payload\`（App 产物 + 私有 Python 运行时 + 许可文本 + 图标） |
| `licenses/` | 随安装包分发的第三方许可文本（WebView2 / Expat / miniz），整目录被复制进 `payload\licenses\` |
| `native/third_party/` | 编进宿主的第三方代码与库：`Microsoft.Web.WebView2`（SDK 及其许可文件）、`miniz`（读尾部 ZIP） |
| `assets/` | 品牌图标（由 LxAI 的 `tools/make_icons.py` 生成）与功能截图 |

## 里程碑

- [x] **M0** 无边框窗口 + 四步跳转
- [x] **M1** payload 解压 + 写文件 + 建快捷方式
- [x] **M2** 注册表卸载项 + `--uninstall` 模式（部署为 `{app}\uninstaller\uninstall.exe`）
- [x] **M3** 单文件打包（`tool\build-installer.ps1` 出 25.5 MB 单文件）+ 提权分支
      （`RelaunchElevated`；⚠️ 提权这条**代码完整、未专门实测**——已决定不单独验证，见文末 N2 收尾）
- [x] **M4** 覆盖安装（清占用进程）+ 开机自启
- [ ] **M5** 代码签名 + 对接 App 自更新

设计稿与踩坑记录在 `..\lxai-installer-research\` 的 `笔记-04-自研安装器方案.md`、`笔记-05-M0原型说明.md`。

## 单文件安装包（M3）：实测结论与待选项

> 这一节是**实测**出来的，不是推测。重做之前先看完，能省掉一轮试错。
> ⚠️ 下面列的候选**已经定了**：2026-10-04 选了 D（C++ + WebView2 原生版），
> 且 10-03 就已落地成单文件 exe。本节保留为"为什么不能走 Flutter 那条路"的证据。

### 结论：Flutter 应用做不到"单个 exe 直接跑"

试过的做法：把素材压成 zip 追加到安装器 exe 尾部（Windows 加载 PE 只认头部结构、
尾部多余字节会忽略 —— Inno / NSIS 就是这么干的），运行时按偏移自读自解。
脚本产出了 25.2 MB 的单文件、大小校验与尾部魔数都正确。

**结果：双击起不来。** 二分测试直接指向根因：

| 测试 | 结果 |
| :--- | :--- |
| **原始 exe（完全没动过）单独拷到别的目录** | **✘ 起不来** |
| 追加 1KB / 1MB / 25MB | ✘ 起不来 |

**问题不在追加，而在于 Flutter 的 exe 本来就不能单独运行** —— 它必须和
`flutter_windows.dll`（20.8 MB）、`data\app.so`、各插件 DLL 待在一起。
所以"让 exe 读自己尾巴解包"这条路逻辑上就不成立：**Flutter 引擎还没启动，谁来解包。**

### 代价：任何"保留 Flutter 向导 + 单文件"的方案都是 ~44 MB

| 组成 | 大小 |
| :--- | ---: |
| 安装器自身的 Flutter 运行时 | 28 MB |
| 素材 payload | 56 MB → 压后 25 MB |
| 自解压引导器（原生） | ~5 MB |
| **合计** | **≈ 44 MB** |

对比：旧 Inno 包 `LxAI-Setup-1.0.1.exe` 是 **22 MB**（`lzma2/max` + solid）。
贵的这一倍，全是那个自定义 Flutter 向导的运行时。

### 待选的四条路

| 方案 | 单文件 | 体积 | UI 自定义 | 工作量 |
| :--- | :---: | ---: | :--- | :--- |
| **Inno Setup + 皮肤** | ✓ | ~22 MB | 强（国内大厂安装器多数就是这么做的） | 中 |
| **NSIS + 插件** | ✓ | ~22 MB | 强 | 中 |
| **原生 C++/Win32** | ✓ | ~1-2 MB | 完全自由 | 高（现有引擎逻辑需移植） |
| **Dart CLI 引导器 + 本工程** | ✓ | ~44 MB | 本工程的 UI 原样保留 | 低 |

两条补充事实：

- **「不用 Flutter」不等于「放弃自定义界面」**：微信/QQ 那类大图背景 + 无边框 +
  自定义按钮的安装器，绝大多数是 Inno Setup + 皮肤插件（botva2 / InnoUI 之类）做的。
  代价是那类皮肤库多为第三方个人项目，不是官方 API。
- **Inno 原生就在 `{app}` 放 `unins000.exe`**（装完目录里那个卸载 exe），
  不用像本工程现在这样自己部署一份到 `{app}\uninstaller\`。

### 另一件没做的事：提权（方案已选定并实现，但没实测）

这里说的是**Flutter 版**：「为所有用户安装」开关目前**只改了安装路径与注册表分支（HKLM）**，
没有 UAC 提权，所以非管理员勾它、写 `Program Files` / HKLM 会失败。

✅ **原生版已经补上**：`RelaunchElevated()`（`ShellExecuteEx` + `runas`，带 `--elevated --auto --dir`），
界面侧「以管理员身份重试」按钮只在报"没权限"类错误时露出。
⚠️ 这条分支**代码完整但未专门实测**（已决定不单独验证）：默认装在 `%LOCALAPPDATA%\Programs\LxAI`
不需要提权，所以走不到它；要用之前先隔离目标目录验证。

## 原生版（`native/`）：C++ + WebView2 —— 这是往后的主线

**为什么换**：Flutter 版做不成单文件（必须带 28 MB 运行时），而"一个 exe 双击即装"是发布形态的硬要求。
原生方案体积几乎只剩素材本身（~22–26 MB），界面还能用 HTML/CSS 写。

分工：**C++ 管安装逻辑，WebView2 只负责渲染界面**。两者靠 `postMessage` 传 JSON。

```powershell
powershell -ExecutionPolicy Bypass -File native\build.ps1   # 拉 SDK → CMake → MSBuild
# 产物：native\build\Release\LxAI-Setup.exe（当前 76 KB）
```

| 路径 | 职责 |
| :--- | :--- |
| `native/src/main.cpp` | 宿主：环境检测、无边框窗口、WebView2 初始化、JS 桥、安装流程调度 |
| `native/src/install_engine.{h,cpp}` | **安装引擎**（不依赖 WebView2，可单独测）：素材校验、清理占用、遍历、铺文件、真实进度回报 |
| `native/src/process_util.{h,cpp}` | **进程清理**：结束"可执行文件住在安装目录里"的进程（覆盖安装前先杀后装） |
| `native/ui/index.html` | 界面（HTML/CSS/JS）—— **换皮改这里，不用重编译** |
| `native/ui/app_icon.{png,ico}` | **与 App 同一张脸的图标**：png 给界面用，ico 给窗口/任务栏用 |
| `native/CMakeLists.txt` | 构建定义（用 WebView2 的**静态** loader，免得附带 DLL） |
| `native/build.ps1` | 一键构建（nuget 拉 SDK → cmake → msbuild） |
| `native/tool/screenshot.ps1` | 开发期给窗口截图 / 模拟点击（不随包分发） |

**N0 已完成并实测**（2026-10-04）：

- ✅ **环境检测 + 缺 WebView2 弹提示**：用官方 `GetAvailableCoreWebView2BrowserVersionString`
  探测；缺了弹一个带"打开官方下载页"出路的对话框（不是甩一句"缺少组件"就退）。
  用环境变量 `LXAI_SETUP_FORCE_NO_WEBVIEW2=1` 可以复现这条分支 —— WebView2 装上了就没法方便卸掉，
  而这个兜底恰恰最该实测。
- ✅ **无边框窗口 + HTML/CSS 界面**渲染正常（820×620，与 Flutter 版同尺寸）。
- ✅ **双向桥已通**：界面显示 C++ 探测回传的 `WebView2 运行时 154.0.4258.48`，
  标题栏拖动/最小化/关闭都经桥交给 C++ 执行。

**N1 已完成并实测**（2026-10-04）：**它现在真的会装东西了。**

- ✅ **安装引擎**（`install_engine.cpp`）：素材完整性校验（缺 `app\LxAI.exe` / `python\python.exe`
  就明确报缺什么）→ 统计文件数与总字节 → **写权限预探测**（没权限在动手前就说清楚，
  而不是铺了一半才失败）→ 逐文件 `CopyFileW` → 按 1% 步长回报进度。
- ✅ **四步向导界面**：环境检查 → 安装选项 → 正在安装 → 完成，外加一个出错页。
  左侧步骤指示器跟着走；素材不全时「下一步」**直接禁用**，不让用户走到最后才碰壁。
- ✅ **安装位置可改**：默认 `%LOCALAPPDATA%\Programs\LxAI`（当前用户，不弹 UAC），
  带「浏览…」按钮走系统 `IFileOpenDialog`。
- ✅ **实测结果**：155 个文件 / 56.2 MB → 目标目录**逐字节比对 155/155 一致**，无残留探针文件。
  进度页实拍在 `150 / 155 · 92%`（延迟 250 ms 抓的），确认是**逐文件真实回报**而不是估算动画。
- ✅ 体积 **137.5 KB**（N0 是 76 KB）—— 安装逻辑只花了几十 KB，界面照旧不占体积。

**踩过的坑（别再踩）**：

1. `postMessage({对象})` 在 WebView2 里是**按 JSON 投递**，C++ 侧必须用
   **`get_WebMessageAsJson`**；用 `TryGetWebMessageAsString` 只会静默失败 —— 表现是"桥完全没反应"，
   不报任何错。
2. 内层 lambda 访问外层 lambda 的捕获变量时**必须写进捕获列表**（`[uiFile]`），
   写 `[]` 会报 C2326「函数无法访问 uiFile」。
3. `ShellExecuteW` 要 `#include <shellapi.h>`；`/utf-8` 必须开，否则 MSVC 按 GBK 解源文件，中文全乱码。
4. **worker 线程不能直接 `PostWebMessageAsJson`** —— WebView2 只允许在**创建它的线程**上调用。
   安装跑在后台线程，必须 `PostMessage(WM_APP+n)` 把 JSON 丢回 UI 线程再发（本项目的做法见
   `kMsgFromWorker`）。直接调不会报错，是静默失效。
5. **Windows 路径里的 `\` 不转义就会生成非法 JSON**（`"C:\LxAI"` 的 `\L` 是非法转义），
   JS 那边 `JSON.parse` 抛异常 → 症状是"进度条一动不动"，而 C++ 侧一切正常、毫无错误。
   凡是往界面送路径的地方都必须过一遍 `JsonEscape`。
6. `std::error_code::message()` 是**窄字符串**（本机是 GBK），和 `std::wstring` 相加编译不过；
   要按 `CP_ACP` 转宽（不能用 UTF-8，中文系统错误信息会乱码）。
7. **截图调试**：`FindWindow(null, "标题")` 对本安装器窗口**恒返回 0**（`GetWindowTextW` 读出来
   逐字符相同也找不到），要用 `Process.MainWindowHandle`；而 `SetForegroundWindow` 会被系统的
   前台锁拦掉，截出来是别的窗口盖在上面 —— 得**临时置顶**（`SetWindowPos(HWND_TOPMOST)`）再截。
   两条都写进 `native/tool/screenshot.ps1` 了。
8. ⚠️ **覆盖安装时，正在运行的 LxAI 会锁住 `python\...\websockets\speedups.cp313-win_amd64.pyd`**，
   `CopyFileW` 返回 `ERROR_ACCESS_DENIED`。实测第一次跑就撞上了（当时目标目录正是机器上
   **正在用的那份安装**）。**N2 已修**（见下）。

**N2 第一部分已完成并实测**（2026-10-04）：**先杀后装，与主流安装器一致。**

- ✅ **覆盖安装前自动结束占用安装目录的进程**（`process_util.cpp`），不弹窗问。
  判据是 **`ExecutablePath` 落在安装目录之下**，不是进程名 —— 详见 `docs` 式的两条铁律注释。
  界面在进度条上显示「正在关闭正在运行的程序…（LxAI.exe、python.exe）」，完成页也会写明
  刚才关了谁 —— **静默把人家应用杀掉不是好习惯**，做了什么得让用户看得见。
- ✅ **实测**（沙箱内还原现场）：把素材铺进 `_uitest\Programs\LxAI`，再起一个
  `{沙箱}\python\python.exe` 真的加载住那个 `.pyd`（用 `[IO.File]::Open(...,'Write','None')`
  确认过锁存在），然后跑安装器：

  | 验证项 | 结果 |
  | :--- | :--- |
  | 沙箱里持有锁的进程 | ✅ 已被结束 |
  | 机器上**同名但不同目录**的桥接 `python.exe` | ✅ 存活（证明判据是路径不是名字） |
  | 用户的 `LxAI.exe` | ✅ 存活 |
  | 文件完整性 | ✅ 155/155 逐字节一致 |

**N2 新增的坑（别再踩）**：

9. **`TerminateProcess` 是异步的**：调完就返回，进程还没死透、文件句柄还没释放，
   紧接着 `CopyFileW` 照样 `ACCESS_DENIED`。必须 `WaitForSingleObject` 到它真的退出
   （本实现整体最多等 8 秒，且用 `WaitForMultipleObjects` 并发等）。
10. **排除调用者自己**：卸载器就住在 `{app}\uninstaller\` 里，它按这个规则清理时会把自己
    也结束掉 —— 用户看到的是"卸载到一半窗口凭空消失"。按 PID 排除，不是按路径。
11. **"住在安装目录下"要按目录边界比对**：`C:\LxAI` 不能匹配到 `C:\LxAI-Backup\...`，
    所以比对完前缀还要确认下一个字符是 `\`（`HasPrefixNoCase`）。
12. **路径要归一化再比**：用户可能填 8.3 短名（`C:\PROGRA~1\LxAI`）或带 `..`，而
    `QueryFullProcessImageNameW` 给回的一定是完整长路径 —— 不归一化就永远比不中，
    表现是"检测不到正在运行的进程"，然后复制照样失败（`CanonicalDir` 做这件事）。
13. **目录太浅就拒绝执行**：安装路径是用户可编辑的输入，`C:\Windows\System32` 这种
    也能填进来。`IsSafeToReap` 要求至少有盘符 + 两级目录，否则一个手滑就是灾难。

**N2 第二部分已完成并实测**（2026-10-04）：**界面与布局对齐成品**。

- ✅ **品牌标识换成真·App 图标**：此前标题栏是 CSS 画的渐变方块、左侧是一颗 🔗 emoji ——
  和成品 App 不是同一张脸，用户会怀疑自己装的是别的东西。现在标题栏、左侧品牌区、
  窗口/任务栏/Alt+Tab 三处都用 `native/ui/app_icon.{png,ico}`（与 `flutter_app/assets/icon/`
  同一份，SHA256 一致）。窗口图标按 `SM_CXICON` / `SM_CXSMICON` 分别取尺寸加载，
  比"加载一张让系统缩"清晰（16×16 用 256×256 缩出来是糊的）。
- ✅ **去掉「当前架构 x64 · Win32」一行**：对普通用户是没有信息量的噪音。
- ✅ **完成页加「启动应用」**（主按钮）+「完成安装」（次按钮，原「关闭」）。
  启动**刻意不自动关掉安装器** —— 万一 App 起不来（被杀软拦、缺运行库），
  窗口已经消失的话用户只剩一脸茫然；现在停在原地写清楚成功还是失败。
  `ShellExecuteW` 的失败码还做了人话翻译（拒绝访问 → "可能被安全软件拦截"）。
- ✅ **修掉一个会装出"能装不能跑"的映射 bug**：见下面第 14 条。

**实测**（沙箱）：

| 验证项 | 结果 |
| :--- | :--- |
| 安装后的目录布局 | ✅ 与旧 Inno 版一致：`{app}\LxAI.exe` + `{app}\data\` + `{app}\python\`，**没有 `{app}\app\` 这一层** |
| 文件完整性（按新映射比对） | ✅ 155/155 逐字节一致 |
| 窗口图标 | ✅ `WM_GETICON` 大/小句柄都非 0 |
| 「启动应用」成功路径 | ✅ 进程真的起来了（用 `cmd.exe` 当替身试的，**没拿真 LxAI.exe 试**），按钮变「已启动」并禁用 |
| 「启动应用」失败路径 | ✅ 删掉 `LxAI.exe` 后点它 → 红字说明缺哪个文件，按钮保持可点 |

⚠️ **测「启动应用」时必须用替身 exe**：真的 `LxAI.exe` 会读到 `Documents` 里共享的登录态，
在沙箱里跑起来等于**又开一台电脑端**，会按单点互斥把用户正在用的设备顶下线。

**N2 第二部分新增的坑**：

14. ⚠️ **素材里的 `app\` 必须铺平到安装根目录**，不能照搬相对结构：

    | 素材里 | 装完之后 |
    | :--- | :--- |
    | `app\LxAI.exe` | `{app}\LxAI.exe` |
    | `app\data\app.so` | `{app}\data\app.so` |
    | `python\python.exe` | `{app}\python\python.exe` |

    为什么：App 起来之后按 **`{自己所在目录}\python\python.exe`** 找内置运行时
    （`BridgeProcessManager._resolvePythonExecutable()`）。要是装成 `{app}\app\LxAI.exe`，
    它就会去找 `{app}\app\python\python.exe` —— 那儿什么都没有，症状是"装上去了但桥接起不来"，
    而且报错离真因很远。目标布局也必须与旧 Inno 版一致，否则原地覆盖升级会留下两份文件。
    （C++ 版一开始就是照搬相对结构写的，2026-10-04 发现并修正，见 `MapToTarget()`。）

**N2 第三部分已完成并实测**（2026-10-04）：**界面文案面向最终用户 + 启动后自杀**。

- ✅ **清掉所有实现细节文案**。此前第一步上还留着这些给开发看的东西：
  品牌区页脚「原生宿主 N1 · C++ + WebView2」、「WebView2 运行时 154.0.4258.48」、
  「界面通道 已连通（C++ 宿主在线）」、整张「这套安装器是怎么工作的（安装逻辑在 C++ 里…）」卡片、
  进度页的「进度由 C++ 安装引擎逐文件回报」。**用户看到这些只会犯嘀咕"这装的是什么奇怪东西"，
  没有任何决策价值**，全部删除或改写成用户能用的信息。
- ✅ 第一步标题从「环境检查」改成「**准备安装**」，内容改成「安装检查」（运行环境 → 通过 /
  安装内容 → 155 个文件 · 56.2 MB）+「安装须知」（要不要管理员权限、会不会动系统环境、
  要不要先手动退出 LxAI）。
- ✅ **修掉 Markdown 星号被原样显示的 bug**：卡片里写了 `**独立的 Python 运行时**`，
  而 HTML 不渲染 Markdown，界面上就真的显示成两颗星。改用 `<strong>`。
- ✅ **「启动应用」成功后安装程序自动退出**（用户明确要求"启动完成后自杀"）。
  留 900 ms 让「已启动」这个反馈被看见 —— 立刻关窗的话像是崩了。
  ⚠️ **启动失败时绝不自动关窗**：窗口没了用户只剩一脸茫然，得留在原地告诉他去哪儿手动打开。

| 验证项 | 结果 |
| :--- | :--- |
| 第一步界面 | ✅ 只剩「运行环境 通过 / 安装内容 155 个文件 · 56.2 MB」+ 安装须知，无任何 C++/WebView2/架构字样 |
| 第二、三步 | ✅ 星号已消失，无「素材位置」这类对用户无意义的行 |
| 启动成功后自杀 | ✅ 点击 → 显示「LxAI 已启动，本安装程序即将退出…」→ 3 秒后进程确认已退出 |
| 启动失败 | ✅（N2 二已验）红字说明 + 窗口保持打开 |

**N2 第三部分新增的坑**：

15. **别把 Markdown 的 `**粗体**` 直接写进 HTML** —— 界面文案常从 Markdown 文档里搬，
    搬过来星号会原样显示（`**独立的 Python 运行时**` 在界面上真的就是两颗星）。
    要么用 `<strong>`，要么去掉星号。
16. **调试脚本的变量名要当心 PowerShell 大小写不敏感**：用 `$I` 当安装目录、循环里又用 `$i`
    接 `Get-Item` 的结果，两者**是同一个变量** —— 第一次迭代后目录变量就被覆盖了，
    之后的比对全部报"缺失 155 个文件"。这次排查里连着踩了两回（先前还有 `$D`/`$d`），
    看着像"安装把用户的东西删光了"，其实一行没动。**命名要么完全不同，要么统一小写。**

**N2 第四部分已完成并实测**（2026-10-04）：**第一步改成欢迎页**。

沿用 Flutter 版 `lib/pages/welcome_page.dart` 已经定好的结构（国内大厂的规矩）：
**大标题 + 一句话价值主张 + 三个卖点 + 一个"无脑下一步"主按钮 + 一个"我想自己选"次按钮**。

- 标题「欢迎使用 LxAI 安装向导」；主张「轻量原生客户端，用来远程指挥你电脑上的私有 Agent。
  全程约 20 秒，装完即可扫码连接。」
- 三个卖点卡片：一键安装（内置运行环境，无需另装 Python）/ 数据本机（聊天记录与密钥只留在你的电脑）/
  免公网 IP（反向长连接，扫码即可远程）。图标用**内联 SVG**而不是 emoji ——
  emoji 在 Windows 上是彩色字体，大小与基线都不受控，一眼就"业余"。
- 按钮：「快速安装」（主，用默认位置直接开装）+「自定义安装」（次，进安装位置页）；
  左下角一行小字说明快速安装会装到哪儿（含文件数与体积）。
- 原来的「运行环境 通过 / 安装内容」两行删掉：**窗口能出现本身就说明环境检测过了**，
  摆在欢迎页上纯属噪音。安装包完整性检查还在，只是改成"不完整时禁用两个按钮 + 显示红色横幅"，
  而不是平时也占两行。

| 验证项 | 结果 |
| :--- | :--- |
| 欢迎页渲染 | ✅ 标题/主张/三卖点/须知/按钮齐全，步骤名改为「欢迎」 |
| 「自定义安装」 | ✅ 进入安装位置页 |
| 「快速安装」 | ✅ 直接开装（截图抓到 130/155 · 80%），不经过选项页 |

**N2 第五部分已完成并实测**（2026-10-04）：**快捷方式 + 开机自启**。

- ✅ `native/src/shortcut.{h,cpp}` —— 直接用 `IShellLink` + `IPersistFile`，**不走 PowerShell**
  （Flutter 版走的是 `New-Object -ComObject WScript.Shell`，那是被 Dart 没有原生 COM 逼的）。
  接口语义与 Flutter 版一致，以后要换实现不用改调用方。
- ✅ `native/src/registry.{h,cpp}` —— 开机自启直接 `RegCreateKeyExW` / `RegSetValueExW`。
  删除一律**幂等**（`ERROR_FILE_NOT_FOUND` 算成功）——这条是 2026-10-02 卸载卡死的根因。
- ✅ 选项页三个开关：创建桌面快捷方式（默认 ✓）、创建开始菜单快捷方式（默认 ✓）、
  开机自动启动（默认 ✗，且写明"开机后收进托盘，不弹窗口"）。快速安装也读这三个值，
  此时它们还是默认值 —— 正是"快速"该有的语义。
- ✅ 应用名/版本/描述**从 App exe 的 VERSIONINFO 里读**，不硬编码：
  Flutter 构建时会把 `pubspec.yaml` 的版本写进 `Runner.rc` 再编进 exe，
  所以 App exe 自己就是版本的唯一真相，安装器跟着走就不可能对不上
  （硬编码的版本号在发版时必然忘记改）。实测读到 `LxAI` / `1.0.1+101` /
  `LxAI - 私有 Agent 控制中心`。
- ✅ 完成页如实汇报"在系统里留下了什么"：`已创建 2 个快捷方式；已设置开机自动启动。`
  **静默建快捷方式、静默登记开机自启都不是好习惯**，用户得能自己核对。

| 验证项 | 结果 |
| :--- | :--- |
| 桌面快捷方式 | ✅ 建出来了；目标 / 工作目录 / 图标 / 描述全部正确 |
| 开始菜单快捷方式 | ✅ 同上 |
| 开机自启 | ✅ `HKCU\...\Run\LxAI` = `"{app}\LxAI.exe" --minimized` |
| 完成页汇报 | ✅ `已创建 2 个快捷方式；已设置开机自动启动。` |

⚠️ **测试这一步会真的动到用户机器**（桌面快捷方式、开始菜单、Run 键）。
本次测试前把用户原有的 `Desktop\LxAI.lnk` 与 Run 值备份到临时目录，测完逐项还原并核对
（快捷方式目标回到正式安装、字节数一致、Run 值逐字相同、测试新建的开始菜单项删掉）。

**注册表卸载项这件事已经补上了**（当初推迟的理由是卸载器还没做，见下方 N2 收尾）：
现在 `WriteUninstallEntry` 会写入 `UninstallString`，指向部署好的
`{app}\uninstaller\uninstall.exe`；界面先嵌进 exe 这个前置条件也已满足
（素材走虚拟主机 `https://lxai.setup/`，那份被截短的 exe 能找到自己的 UI）。

**N2 第五部分新增的坑**：

17. **桌面目录不能自己拼 `%USERPROFILE%\Desktop`** —— 桌面被重定向到 OneDrive 的机器上
    拼出来是错的，快捷方式会建到用户根本看不见的地方。要用 `SHGetKnownFolderPath(FOLDERID_Desktop)`。
    （Flutter 版 `shortcut.dart` 就是这么拼的，属于潜在 bug；C++ 版改对了。）
18. **COM 要按线程初始化**：安装跑在 worker 线程，主线程的 `CoInitializeEx` 不算数，
    worker 里直接 `CoCreateInstance` 会返回 `CO_E_NOTINITIALIZED`，症状是"快捷方式一个都没建出来"
    却看不出原因。另外 `RPC_E_CHANGED_MODE` 时**不能**由我们去 `CoUninitialize`。
19. **`GetFileVersionInfo` 的语言代码页要从 `\VarFileInfo\Translation` 查**，
    不能猜 `040904B0` —— 不同工具链写进去的翻译 ID 不一样，猜错了就是"明明有版本信息却读不出来"。
20. `HKCU` 与 `HKLM` 下 `...\CurrentVersion\Run` 的**路径字符串是一样的**，只有根不同。
    别照着 Flutter 版的样子写一个带 `allUsers` 参数却返回同一串东西的函数。

**N2 收尾（原待办 4 条，2026-10-03 全部落地）**：

1. ✅ 快捷方式（`IShellLink`，桌面路径走 `SHGetKnownFolderPath(FOLDERID_Desktop)`）、
   注册表卸载项、开机自启。
2. ✅ 部署 `{app}\uninstaller\uninstall.exe` + VBS 自毁（卸载器自己也要走一遍"先杀后卸"）。
3. ✅ 素材追加进 exe 尾部做成**真单文件**（32 字节尾部标记 `LXAIZIP1`，`tool\build-installer.ps1` 产出）。
4. ✅ **UAC 提权**（`RelaunchElevated`：`ShellExecuteEx` + `runas`）。

⚠️ 上面第 4 条**代码是完整的，只是没专门实测**（已决定不单独验证，非遗留缺口）：
默认装到 `%LOCALAPPDATA%\Programs\LxAI`（免管理员、不弹 UAC），
用户不改路径就走不到"装到 `Program Files`"那条分支；真走到时行为也是良性的
（UAC 点「否」→ 旧窗口原地不动、错误说明还在，用户仍可改目录或退出）。
哪天要验证，先照本文件「开发期注意」那节的做法隔离目标目录。

## ⚠️ 开发期注意

自研安装器与机器上装的 LxAI 是**同一个 App**（共用卸载项 GUID
`{8CC1E567-9691-46FF-914C-B7A24B230C39}`，所以自研版能原地覆盖 Inno 版）。

**测试真安装逻辑时务必先隔离目标目录**，否则会打到你自己天天在用的那一份安装上。
2026-10-04 实测踩过：N1 第一次跑用的是默认目录 `%LOCALAPPDATA%\Programs\LxAI`，
而那里**正装着一份在运行的 LxAI**（`LxAI.exe` + `python.exe lxai_bridge.py` 连着生产中继），
复制到 `websockets\speedups.cp313-win_amd64.pyd` 时被占用而失败。

- 事后逐文件核对：那 155 个文件**本来就存在且逐字节相同**（`{app}\app\` 与根目录的 Flutter 产物
  本来就是同一份副本），所以**实际什么都没改**；但这是运气，不是设计。
- 现在的做法：用改过的 `LOCALAPPDATA` 启动安装器，默认目录就会落进沙箱，
  不用去点输入框改路径：

  ```powershell
  $env:LOCALAPPDATA = 'F:\ai\flutter\lxai-setup-flutter\_uitest'
  Start-Process native\build\Release\LxAI-Setup.exe
  # 默认安装目录变成 _uitest\Programs\LxAI
  ```

- 真要往真实目录装也不用手动退 LxAI 了：**N2 起安装器会自己先把它们结束掉**（先杀后装）。
  但**测试仍然建议用沙箱** —— 毕竟它会关掉你正在用的应用。
- ⚠️ **但 `LOCALAPPDATA` 沙箱只隔离得了安装目录，隔离不了快捷方式和注册表**：
  从 N2 第五部分起，安装器会往 `桌面\LxAI.lnk`、`开始菜单\LxAI.lnk`、
  `HKCU\...\Run\LxAI` 写东西，这些**不受 `LOCALAPPDATA` 影响**，会直接改到本机真实状态。
  测试前先备份、测完逐项还原并核对：

  ```powershell
  # 备份
  Copy-Item "$([Environment]::GetFolderPath('Desktop'))\LxAI.lnk" "$env:TEMP\bak.lnk" -Force
  (Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' -Name LxAI).LxAI
  # 还原：拷回 .lnk、删掉测试新建的开始菜单项、Set-ItemProperty 写回原值
  ```

- ⚠️ **卸载页的两个勾选项会动真实用户数据（2026-12-16 晚加，默认不勾）**：
  「同时删除本机用户数据」删的是 `FOLDERID_Documents` 下白名单里的 Hive/同步日志
  （`auth_box*` / `settings_box*` / `sessions_box*` / `messages_box*` /
  `music_library_box*` 的 `.hive` / `.lock`）和 `%APPDATA%\LxAI Team\LxAI` 缓存；
  「同时删除下载的音乐」删的是 `FOLDERID_Music\LxAI`（只删这个默认下载目录，
  用户手动添加的文件夹不碰）。`LOCALAPPDATA` 沙箱**隔离不了**这些目录 ——
  测这两个选项前先备份或只在副本环境里测。不勾时行为不变（用户数据保留）。

## 第三方组件与许可

安装器不是纯自研的 exe：宿主里静态链接了两个第三方库，素材包里还带着一整套 Python 运行时。
它们各自的许可都要求"随二进制分发时附带许可与声明"，所以这些文本**必须随安装包发出去** ——
装完后在安装目录的 `licenses\` 下能看到。

| 组件 | 用在哪 | 许可 | 文本在哪 |
| :--- | :--- | :--- | :--- |
| Microsoft.Web.WebView2 SDK 1.0.4258.31 | 宿主界面（静态链接 `WebView2LoaderStatic.lib`） | BSD-3-Clause | `licenses\WebView2-LICENSE.txt` + `licenses\WebView2-NOTICE.txt` |
| miniz 3.1.2 | 读追加在 exe 尾部的 ZIP 素材段 | MIT | `licenses\miniz.txt` |
| Expat（`pyexpat.pyd`） | 私有 Python 运行时的一部分 | MIT | `licenses\Expat.txt` |
| CPython 3.13 运行时 | 跑 `lxai_bridge.py` | PSF（含 libffi、OpenSSL/Apache-2.0） | `payload\python\LICENSE.txt`，运行时自带 |
| websockets 17.1 | 桥接脚本的依赖 | BSD-3-Clause | 运行时里 `websockets-*.dist-info` 自带 |
| App 自身及其 Dart/npm 依赖 | `payload\app\` | 见主仓库 | `payload\NOTICE` + App 内「关于 → 开源许可」页 |

维护规则：

- **源在仓库根的 `licenses\`**，`tool\build-payload.ps1` 会整目录复制进 `payload\licenses\`。
  **不要手工往 `payload\` 里塞** —— 那是生成物，下次跑脚本就对不上了。
- 前两份是从 `native\third_party\Microsoft.Web.WebView2.1.0.4258.31\` **原样复制**的。
  升级 SDK 时要连许可文件一起换：版本变了，NOTICE 的内容也可能变。
- `Expat.txt` 之所以单独成文件：CPython 自带的 `LICENSE.txt`（645 行）里有 PSF、libffi 和
  OpenSSL/Apache-2.0 全文，**唯独没有 Expat 这一段**，只能自己补。
- 改了这里要重跑 `tool\build-payload.ps1` 和 `tool\build-installer.ps1`，
  `build-payload.ps1` 的自检会确认 `licenses\` 下的文件到位。

⚠️ **WebView2 的 Evergreen Runtime 不在上表里**：它是微软自己装进系统的外部运行时，
不随本安装包分发，代码只负责检测并引导用户安装（详见「单文件安装包」一节）。

## 许可

Apache-2.0（与 LxAI 项目一致）。

随包分发的第三方组件、各自的许可条款和文本位置见上一节。
