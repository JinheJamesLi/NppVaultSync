# 更新日志 (Changelog)

本项目遵循 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/) 规范记录每次版本迭代与功能修复。

## [Unreleased] / 持续更新

### Added
- 新增 **跨设备自定义密钥加密**（`CryptoEngine.hpp`）：支持输入自定义密钥（PBKDF2-HMAC-SHA256 100,000 次迭代 + AES-256-GCM 认证加密，`WXAES1` 格式），未设置密钥时自动使用本机 Windows DPAPI 保护历史快照与会话草稿。
- 新增 **程序图标资源**（`src/app.ico`、`src/app.rc`）：内嵌多分辨率无限钢笔图标至可执行文件与窗口/任务栏，并同步更新 `CMakeLists.txt` 构建配置。
- 新增 **工具栏行距调节**（`1.0` / `1.15` / `1.3` / `1.5` / `2.0`），默认保持紧凑 `1.0` 倍行距。

### Changed
- **防丢字与自动保存机制升级**：
  - 停止输入自动快照与落盘间隔调整为 **30 秒**（`TIMER_AUTOSAVE`）。
  - 新增 **连续输入 10 秒定期刷盘**，即使持续打字不曾停顿也会每 10 秒将正文与草稿原子写入磁盘。
  - 新增系统关机/注销拦截（`WM_QUERYENDSESSION` / `WM_ENDSESSION`）与退出全量刷盘，确保异常或正常退出均不丢失已编辑文本。
- **编辑器排版与视觉优化**：通过 `EM_SETRECT` 为编辑区增加左/上/右/下舒适留白边距；调整列选模式多行竖线光标为贴合字号与缩放比例的 `1px` 细线。

### Fixed
- **修复列选模式删除字符导致整行粗体丢失**：将 `ApplyColumnEdit` 从整篇 `SetWindowTextW` 重写改为逐行原地 `EM_SETSEL` + `EM_REPLACESEL` 局部编辑，完整保留其他字符的粗体、字号与颜色格式。
- **修复自动保存后栈溢出闪退**：修正 `HistoryEngine::DecryptFromVault` 在非 AES 数据分支误调用自身导致无限递归的问题，改为正确调用 `DecryptDpapiOrPlain`。
- **修复 `NowTimestamp` 与密钥弹窗闪退**：用 `std::wostringstream` 替换 MinGW `msvcrt.dll` 下存在参数校验崩溃风险的 `swprintf_s`；在密钥模态弹窗期间暂停自动保存定时器，并为 `BCryptEncrypt`/`BCryptDecrypt` 的 0 字节输入提供非空安全缓冲区。
- **修复按 `Esc` 误退出程序**：屏蔽未处于列选模式时的 `Esc` 误关闭行为（仅在列选模式或搜索框聚焦时用于退出列选/清空搜索）。
- **修复搜索框交互**：新增 `Ctrl + A / X / C / V / Z` 与 `Esc` 清空快捷键，并保持实时搜索期间焦点不意外跳转至正文框。

---

## [1.0.0] - 2026-12-15

### Added
- 初始开源版本发布（原名 `VaultPad`，现品牌统一为 **无限本 Wuxianben**）。
- 原生 Win32 + RichEdit C++20 架构，支持免安装单文件运行与同目录自动建仓（`VaultRepo/`）。
- SHA-256 内容去重历史快照（单文档最多保留 100 份历史版本）、LCS 行级差异对比与恢复前自动备份。
- 原子文件写入（`.tmp` + `MoveFileExW` `MOVEFILE_WRITE_THROUGH`）与转义 TSV 索引持久化。
- 左侧目录树实时搜索、拖拽打开、`Alt+Shift+方向键` 列选多行同步编辑、选中文字局部加粗与字号缩放。
- 补充 `CMakeLists.txt`、`.github/workflows/build.yml`、`LICENSE` 与 `README.md`。
