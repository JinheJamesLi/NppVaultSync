# NppVaultSync

Notepad++ 原生 C++20 插件：在不改变 Notepad++ 原有操作习惯的前提下，增加**本地仓库历史版本自动备份**与**账号密钥鉴权远程仓库持续同步**功能。

## 核心功能
- **离线可用本地历史**：绑定本地仓库文件夹后，每次保存文档自动用 SHA-256 去重并在 `.npp_history/` 生成时间戳快照，支持一键回滚上一版本。
- **账号 + 密钥持续同步**：使用 Windows DPAPI 加密保存账号与密钥，登录自建服务端并选择仓库后，后台线程持续拉取远端文档更新并推送本地修改。
- **零外部 C++ 依赖**：仅使用 Windows SDK（`WinHTTP`、`BCrypt`、`Crypt32`）与 MSVC C++20 静态编译（`/MT`），单 DLL 开箱即用。

## 目录结构
- `src/`：C++20 插件源码（`PluginMain.cpp`、`ConfigStore.hpp`、`HistoryStore.hpp`、`VaultClient.hpp`）
- `sdk/`：需放入 Notepad++ 官方插件头文件（`PluginInterface.h`、`Notepad_plus_msgs.h`、`Scintilla.h`、`menuCmdID.h`）
- `server/vault_server.py`：配套轻量自建服务端（Python 3 + SQLite，零第三方依赖）
- `NppVaultSync.iss`：Inno Setup 6 安装向导打包脚本
- `.github/workflows/release.yml`：GitHub Actions 云端自动编译并发布 Release

## 本地编译（Windows x64）
1. 从 [nppPluginTemplate](https://github.com/npp-plugins/nppPluginTemplate) 下载 `PluginInterface.h`、`Notepad_plus_msgs.h`、`Scintilla.h`、`menuCmdID.h` 放入 `sdk/`。
2. 在 **x64 Native Tools Command Prompt for VS** 中运行：
   ```bat
   cmake -B build -A x64
   cmake --build build --config Release
   ```
3. 将 `build\Release\NppVaultSync.dll` 复制到 `Notepad++\plugins\NppVaultSync\NppVaultSync.dll`，重启 Notepad++。

## 打包 `.exe` 安装向导
安装 Inno Setup 6 后运行：
```bat
"C:\Program Files (x86)\Inno Setup 6\ISCC.exe" NppVaultSync.iss
```
生成的安装包位于 `dist\NppVaultSync_Setup_v1.0.0_x64.exe`。

## 启动配套服务端
```bat
python server/vault_server.py
```
默认监听 `0.0.0.0:8765`，默认测试账号：`admin`，密钥：`my_secret_key_123`（可在 `server/vault_server.py` 中修改）。
