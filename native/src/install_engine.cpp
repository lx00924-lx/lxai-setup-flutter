#include "install_engine.h"

#include <windows.h>

#include <filesystem>
#include <system_error>
#include <vector>

#include "process_util.h"
#include "registry.h"
#include "shortcut.h"

namespace lxai {

const wchar_t* const kMarkerAppExe = L"app\\LxAI.exe";
const wchar_t* const kMarkerPythonExe = L"python\\python.exe";

namespace fs = std::filesystem;

namespace {

std::wstring JoinPath(const std::wstring& a, const wchar_t* b) {
  fs::path p(a);
  p /= b;
  return p.wstring();
}

bool FileExists(const std::wstring& path) {
  std::error_code ec;
  return fs::is_regular_file(fs::path(path), ec);
}

/// `std::error_code::message()` 给的是窄字符串（Windows 上是系统 ANSI/GBK），
/// 而界面上的文案全是宽字符。不转一道就会编译不过（`const char*` 接不到 `wstring` 上），
/// 而且**中文错误信息在 GBK 下也是对的**，所以按 CP_ACP 解而不是 UTF-8。
std::wstring Widen(const std::string& s) {
  if (s.empty()) return L"";
  const int n = MultiByteToWideChar(CP_ACP, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
  if (n <= 0) return L"";
  std::wstring out(static_cast<size_t>(n), L'\0');
  MultiByteToWideChar(CP_ACP, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n);
  return out;
}

/// 界面上的进度文案。复制阶段占 0.05~0.88，留头尾给"准备"、"关闭占用进程"和"系统集成"，
/// 免得进度条一上来就是 100% 然后长时间不动 —— 那种进度条比没有还让人不安。
constexpr double kCopyBegin = 0.05;
constexpr double kCopyEnd = 0.88;

/// 素材里的相对路径 → 安装目录里的相对路径。
///
/// ⚠️ **`app\` 要铺平到安装根目录**，这是本项目最容易搞错的一处映射：
///
/// | 素材里 | 装完之后 |
/// | :--- | :--- |
/// | `app\LxAI.exe` | `{app}\LxAI.exe` |
/// | `app\data\app.so` | `{app}\data\app.so` |
/// | `python\python.exe` | `{app}\python\python.exe` |
/// | `NOTICE` | `{app}\NOTICE` |
///
/// 为什么不能照搬相对结构：App 起来之后按 `{自己所在目录}\python\python.exe` 找内置运行时
/// （见 `BridgeProcessManager._resolvePythonExecutable()`）。要是装成 `{app}\app\LxAI.exe`，
/// 它就会去找 `{app}\app\python\python.exe` —— 那儿什么都没有，于是"桥接起不来"。
/// 目标布局与旧 Inno 版保持一致，也正是为了原地覆盖升级。
///
/// 返回空串表示"映射到了安装根目录本身"（只可能是 `app` 这个目录项）。
std::wstring MapToTarget(const std::wstring& relative) {
  constexpr size_t kPrefixLen = 4;  // "app\"
  if (relative.size() >= kPrefixLen &&
      _wcsnicmp(relative.c_str(), L"app\\", kPrefixLen) == 0) {
    return relative.substr(kPrefixLen);
  }
  if (_wcsicmp(relative.c_str(), L"app") == 0) return L"";
  return relative;
}

}  // namespace

bool PayloadLooksComplete(const std::wstring& payloadDir) {
  if (payloadDir.empty()) return false;
  return FileExists(JoinPath(payloadDir, kMarkerAppExe)) &&
         FileExists(JoinPath(payloadDir, kMarkerPythonExe));
}

std::wstring AppExePath(const std::wstring& installDir) {
  if (installDir.empty()) return L"";
  return JoinPath(installDir, L"LxAI.exe");
}

bool MeasurePayload(const std::wstring& payloadDir, int& fileCount, unsigned long long& totalBytes) {
  fileCount = 0;
  totalBytes = 0;

  std::error_code ec;
  if (!fs::is_directory(fs::path(payloadDir), ec)) return false;

  // 跳过符号链接，避免递归进环里（素材是我们自己打的包，理论上没有，但遍历代码不该假设这一点）。
  fs::recursive_directory_iterator it(fs::path(payloadDir), fs::directory_options::skip_permission_denied, ec);
  if (ec) return false;

  const fs::recursive_directory_iterator end;
  for (; it != end; it.increment(ec)) {
    if (ec) break;
    std::error_code entryEc;
    const auto& entry = *it;
    if (entry.is_directory(entryEc)) continue;
    if (!entry.is_regular_file(entryEc)) continue;
    const auto size = entry.file_size(entryEc);
    if (entryEc) continue;
    ++fileCount;
    totalBytes += size;
  }
  return fileCount > 0;
}

InstallResult RunInstall(const InstallOptions& options, const ProgressFn& onProgress) {
  InstallResult result;

  const auto report = [&](const std::wstring& stage, double value) {
    if (!onProgress) return;
    InstallProgress p;
    p.stage = stage;
    p.value = value;
    onProgress(p);
  };

  if (options.installDir.empty()) {
    result.error = L"没有选择安装位置。";
    return result;
  }

  report(L"正在检查安装素材…", 0.0);

  if (!PayloadLooksComplete(options.payloadDir)) {
    // 这是自部署者最常见的翻车方式：只拷了 exe 没拷素材。
    // 所以说清楚缺什么、去哪儿找，而不是甩一句"安装失败"。
    result.error =
        L"安装素材不完整，找不到 app\\LxAI.exe 或 python\\python.exe。\n\n"
        L"素材目录：" + options.payloadDir + L"\n\n"
        L"如果你是从源码构建的，请先运行 tool\\build-payload.ps1 生成素材；\n"
        L"如果是分发包，请确认解压完整（exe 与 payload 需要在一起）。";
    return result;
  }

  int totalFiles = 0;
  unsigned long long totalBytes = 0;
  if (!MeasurePayload(options.payloadDir, totalFiles, totalBytes)) {
    result.error = L"无法读取安装素材目录：" + options.payloadDir;
    return result;
  }

  report(L"正在准备安装目录…", 0.02);

  std::error_code ec;
  fs::create_directories(fs::path(options.installDir), ec);
  if (ec) {
    result.error = L"无法创建安装目录：" + options.installDir + L"\n\n" + Widen(ec.message());
    return result;
  }

  // ── 覆盖安装：先结束住在安装目录里的进程，再动手 ──
  //
  // 与主流安装器（Chrome / VS Code 那类 updater）一致：**先杀后更，不弹窗问**。
  // 不这么做的后果是实测过的：LxAI 点 X 只是收进托盘、桥接又是独立进程，
  // 于是 `python\...\speedups.cp313-win_amd64.pyd` 被锁，复制到那儿直接 ACCESS_DENIED，
  // 用户拿到的是"装了一半的 LxAI"。
  {
    const std::vector<std::wstring> running = FindProcessesUnder(options.installDir);
    if (!running.empty()) {
      std::wstring names;
      for (size_t i = 0; i < running.size(); ++i) {
        if (i > 0) names += L"、";
        names += running[i];
      }
      report(L"正在关闭正在运行的程序…（" + names + L"）", 0.03);

      const ReapResult reap = TerminateProcessesUnder(options.installDir);
      result.processesClosed = reap.killed;
      result.closedNames = names;

      // 结束时限（8 秒）在 TerminateProcessesUnder 里已经等过，这里只处理失败的情况：
      // 结束不掉多半是"它以管理员身份在跑"，而我们是普通权限 —— 这时候瞒着用户继续装
      // 只会换来一个语焉不详的 ACCESS_DENIED，不如现在就给出能照做的说明。
      if (reap.failed > 0 && reap.killed == 0) {
        result.error =
            L"LxAI 正在运行，但无法自动关闭它。\n\n"
            L"它可能是以管理员身份启动的，而本安装程序当前不是。\n"
            L"请手动退出 LxAI（右键任务栏托盘图标 → 退出 LxAI 并停止桥接），或以管理员身份重新运行本安装程序。";
        return result;
      }
      report(L"已关闭正在运行的程序，继续安装…", 0.04);
    }
  }

  // 目标目录至少要能写 —— 装在 Program Files 而没提权时，这里就会失败。
  // 提前探测比复制到一半再失败好：那时候已经铺了一半文件，用户看到的是"半个程序"。
  {
    const fs::path probe = fs::path(options.installDir) / L".lxai-write-probe";
    HANDLE h = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
      const DWORD err = GetLastError();
      result.error = L"没有写入权限：" + options.installDir + L"\n\n";
      if (err == ERROR_ACCESS_DENIED) {
        result.error += L"这个位置需要管理员权限。请改用「仅为我安装」，或右键以管理员身份运行。";
      } else {
        result.error += L"系统错误码：" + std::to_wstring(err);
      }
      return result;
    }
    CloseHandle(h);
  }

  report(L"正在复制文件…", kCopyBegin);

  fs::recursive_directory_iterator it(fs::path(options.payloadDir),
                                      fs::directory_options::skip_permission_denied, ec);
  if (ec) {
    result.error = L"无法遍历安装素材：" + options.payloadDir;
    return result;
  }

  const fs::recursive_directory_iterator end;
  int done = 0;
  unsigned long long bytesDone = 0;
  for (; it != end; it.increment(ec)) {
    if (ec) {
      result.error = L"遍历安装素材时出错：" + Widen(ec.message());
      return result;
    }

    std::error_code entryEc;
    const fs::path src = it->path();

    std::error_code relEc;
    const fs::path rel = fs::relative(src, fs::path(options.payloadDir), relEc);
    if (relEc) {
      if (it->is_directory(entryEc)) continue;
      result.error = L"无法计算相对路径：" + src.wstring();
      return result;
    }

    // 素材结构 → 目标结构（`app\` 铺平到根）。别省这一步，理由见 MapToTarget。
    const std::wstring mapped = MapToTarget(rel.wstring());
    if (mapped.empty()) continue;  // 就是 `app` 目录本身，对应安装根目录，已经在前面建过了

    if (it->is_directory(entryEc)) {
      std::error_code mkEc;
      fs::create_directories(fs::path(options.installDir) / mapped, mkEc);
      continue;
    }
    if (!it->is_regular_file(entryEc)) continue;

    const fs::path dst = fs::path(options.installDir) / mapped;
    std::error_code mkEc;
    fs::create_directories(dst.parent_path(), mkEc);

    // CopyFileW 而不是 fs::copy_file：它能覆盖只读文件、保留时间戳，
    // 而且失败时给的是 Win32 错误码 —— 报错能报得具体（比如"文件被占用"）。
    if (!CopyFileW(src.c_str(), dst.c_str(), FALSE)) {
      const DWORD err = GetLastError();
      result.error = L"复制文件失败：" + mapped + L"\n\n";
      if (err == ERROR_SHARING_VIOLATION || err == ERROR_ACCESS_DENIED) {
        result.error +=
            L"文件被占用或没有权限。安装程序已经尝试结束占用安装目录的进程，\n"
            L"仍然失败通常是因为它有管理员权限（比如以管理员身份启动过 LxAI）——\n"
            L"请手动退出它，或右键以管理员身份重新运行本安装程序。";
      } else {
        result.error += L"系统错误码：" + std::to_wstring(err);
      }
      return result;
    }

    ++done;
    bytesDone += it->file_size(entryEc);
    result.filesCopied = done;
    result.bytesCopied = bytesDone;

    // 每个文件都回报会很吵（几千次 postMessage 把界面线程压住），
    // 按 1% 或 32 个文件为步长回报一次。最后一个文件一定回报，保证进度能到 100%。
    const int step = totalFiles > 0 ? (totalFiles / 100 + 1) : 32;
    if (done % step == 0 || done == totalFiles) {
      const double ratio = totalFiles > 0 ? static_cast<double>(done) / totalFiles : 1.0;
      wchar_t buf[128];
      swprintf_s(buf, L"正在复制文件… %d / %d", done, totalFiles);
      report(buf, kCopyBegin + (kCopyEnd - kCopyBegin) * ratio);
    }
  }

  report(L"正在添加系统集成…", kCopyEnd);

  // ── 快捷方式与开机自启 ──
  //
  // 失败策略：**快捷方式建不上不中止安装**。文件已经铺好了、App 能跑，
  // 为了一个桌面图标把整次安装判死，对用户来说是净损失。
  // 但要如实汇报 —— 完成页会写"已创建 N 个快捷方式"，建了 0 个用户自己能看出来。
  const std::wstring appExe = AppExePath(options.installDir);

  AppInfo app;
  const bool hasInfo = ReadAppInfoFromExe(appExe, &app);
  const std::wstring appName = (hasInfo && !app.productName.empty()) ? app.productName : L"LxAI";
  const std::wstring description =
      (hasInfo && !app.fileDescription.empty()) ? app.fileDescription : appName;

  ShortcutSpec spec;

  // ⚠️ 为什么快捷方式不直接指向 `LxAI.exe`（2026-10-24 实测，用户报"图标全白"）：
  //
  // Windows 的图标缓存**只认路径**，不认文件内容。往同一个路径反复覆盖安装时，
  // 缓存里那份坏掉的记录永远不会刷新 —— 表现是**桌面图标和任务栏图标都是白纸**。
  // 实测排除过的做法（全部无效）：杀掉并重启 explorer、删除 `iconcache*.db`、
  // 清注册表 `IconStreams`、把 exe 的创建/修改时间改成"现在"。
  // **把同一个 exe 换个文件名，图标立刻正常** —— 这一条把根因钉死在"路径"上。
  //
  // 所以：在安装目录里放一份**固定名字的启动器副本**，快捷方式指向它。
  // 原 `LxAI.exe` 保持不动 —— 卸载器、开机自启、桥接的进程管理都还按原名找它，
  // 改名会牵动一大串，不值得。
  //
  // 代价只有一份 170 KB 的副本；换来的是**不管覆盖安装多少次，图标永远是新的**，
  // 因为每次安装都是往这个副本路径写入新内容，而新路径的缓存在第一次见到时就正确。
  const std::wstring launcherExe = options.installDir + L"\\LxAI-app.exe";
  bool launcherReady = false;
  if (!appExe.empty()) {
    // FALSE = 允许覆盖（覆盖安装时这个文件已经存在）
    launcherReady = CopyFileW(appExe.c_str(), launcherExe.c_str(), FALSE) != FALSE;
    if (!launcherReady) {
      // 被占用是最常见的失败原因（App 还开着）。不影响安装，回退到原 exe：
      // 图标可能还是白的，但程序能用 —— 比装不上强。
      launcherReady = false;
    }
  }

  spec.target = launcherReady ? launcherExe : appExe;
  spec.workingDir = options.installDir;
  spec.iconPath = spec.target + L",0";
  spec.description = description;

  if (options.desktopIcon) {
    const std::wstring dir = DesktopDir(false);
    if (!dir.empty()) {
      spec.linkPath = dir + L"\\" + appName + L".lnk";
      std::wstring ignored;
      if (CreateShortcut(spec, &ignored)) ++result.shortcutsCreated;
    }
  } else {
    // ⚠️ **就算这次没勾"创建桌面图标"，也要修正桌面上已经存在的那个快捷方式。**
    //
    // 踩过的坑（2026-10-24，用户实测）：早先的安装器会把桌面快捷方式的图标指到一个
    // **独立 .ico 文件**（`app_icon_xxxx.ico`）。后来安装器改成指向 exe 内嵌图标，
    // 但如果这次安装没勾桌面图标，那个老快捷方式就不会被重建 —— 它继续指向老的 .ico，
    // 于是覆盖安装之后**桌面图标变白**（用户看到的是"空白/白纸"）。
    //
    // 判断依据只看"文件在不在"，不看内容：`CreateShortcut` 的 Save 带
    // `fRemember = TRUE`，会原地覆盖，所以重建一次就是幂等的。
    // 失败无所谓（桌面可能没有这个 lnk），不报错、不计数。
    const std::wstring dir = DesktopDir(false);
    if (!dir.empty()) {
      const std::wstring existing = dir + L"\\" + appName + L".lnk";
      if (GetFileAttributesW(existing.c_str()) != INVALID_FILE_ATTRIBUTES) {
        ShortcutSpec repair = spec;
        repair.linkPath = existing;
        std::wstring ignored;
        if (CreateShortcut(repair, &ignored)) ++result.shortcutsCreated;
      }
    }
  }

  if (options.startMenuIcon) {
    const std::wstring dir = StartMenuProgramsDir(false);
    if (!dir.empty()) {
      spec.linkPath = dir + L"\\" + appName + L".lnk";
      std::wstring ignored;
      if (CreateShortcut(spec, &ignored)) ++result.shortcutsCreated;
    }
  }

  if (options.autoStart) {
    report(L"正在设置开机自启…", kCopyEnd + 0.03);
    // `--minimized`：开机直接弹出主窗口会烦到用户，收进托盘就够了。
    std::wstring ignored;
    result.autoStartSet = SetRunAtStartup(appName, L"\"" + appExe + L"\" --minimized", &ignored);
  }

  report(L"安装完成。", 1.0);
  result.ok = true;
  return result;
}

}  // namespace lxai
