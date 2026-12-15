# 无限本 (Wuxianben)

轻量级原生 Windows C++20 笔记本与文本编辑器：免安装单文件运行，自动在同级目录建仓并持续保存正文与 SHA-256 去重历史版本，支持行级差异对比与一键回滚。

## 核心特性

- **同目录自动建仓与自动保存**：启动时在程序同级目录自动创建 `VaultRepo/` 仓库；新建或编辑的笔记在停止输入 30 秒后自动落盘保存并生成快照，连续输入期间每 10 秒定期刷盘，退出时自动保存当前工作区会话，下次打开自动恢复。
- **可折叠历史版本时间轴**：点击右上角 **「历史记录」** 按钮（或按 `Ctrl+H`）展开历史面板。每次手动保存（`Ctrl+S`）、自动保存或版本恢复前都会按 SHA-256 去重生成快照，支持 **行级差异对比（`+`/`-`）**、**全文预览** 与 **一键恢复此版本**（恢复前自动备份当前内容）。
- **列选多行同步编辑**：按住 `Alt + Shift + 方向键 / 小键盘方向键` 显示多行竖线光标，可同时对多行进行输入、退格、删除与按列复制（`Ctrl+C`）。
- **局部排版与视图缩放**：支持仅对选中文字切换粗体（`Ctrl+B`）与调整字号（`A+` / `A-` / 字号下拉框），按 `Enter` 换行自动恢复默认正文样式；支持 `Ctrl + 鼠标滚轮` / `Ctrl + =` / `Ctrl + -` / `Ctrl + 0` 整体缩放。
- **左侧目录树与实时搜索**：支持新建笔记、新建文件夹、内联重命名、删除、拖拽打开文件，以及按文件名或正文内容的实时过滤搜索。

## 目录结构

```text
Wuxianben/
├── .github/workflows/build.yml   # GitHub Actions 自动编译配置
├── src/
│   ├── main.cpp                  # Win32 GUI 主程序、多行编辑、搜索与历史面板
│   ├── CryptoEngine.hpp          # 跨设备 PBKDF2 + AES-256-GCM 加密引擎
│   ├── HistoryEngine.hpp         # SHA-256 去重历史快照与行级 Diff 引擎
│   ├── SessionEngine.hpp         # 会话与未关闭标签自动恢复引擎
│   ├── app.ico                   # 多分辨率程序图标
│   └── app.rc                    # Windows 图标资源脚本
├── CHANGELOG.md                  # 版本更新日志
├── CMakeLists.txt                # CMake 构建配置
├── LICENSE                       # MIT 开源协议
└── README.md                     # 使用与编译说明
```

## 使用方法与快捷键

1. 直接运行编译好的 `无限本.exe`（程序同级目录下会自动生成 `VaultRepo/` 存放笔记与 `.vault_meta/` 历史库）。
2. **常用快捷键**：
   - `Ctrl + N` / `Ctrl + O` / `Ctrl + S`：新建笔记 / 打开外部文件 / 立即保存并生成手动快照
   - `Ctrl + F` / `F3`：查找 / 查找下一个
   - `Ctrl + B`：仅对选中文字加粗或取消加粗
   - `Ctrl + Shift + >` / `<`：增大或减小选中文字字号
   - `Ctrl + =` / `Ctrl + -` / `Ctrl + 0`（或 `Ctrl + 滚轮`）：整体放大 / 缩小 / 重置视图
   - `Alt + Shift + ↑/↓/←/→`：列选多行同步编辑（`Esc` 退出列选）
   - `Ctrl + H` / `F2`：展开或收起历史记录面板 / 立即手动生成快照
   - `Ctrl + \`：展开或收起左侧目录管理栏
   - 搜索框内支持 `Ctrl + A` / `Ctrl + X` / `Ctrl + C` / `Ctrl + V` / `Ctrl + Z` 及 `Esc` 清空

## 从源码编译

### 方式一：Windows (CMake + Visual Studio 2022)

```bat
cmake -B build -A x64
cmake --build build --config Release
```

### 方式二：MinGW-w64 (Windows MSYS2 / Linux 交叉编译)

```bash
x86_64-w64-mingw32-g++-posix -std=c++20 -O2 -mwindows -municode \
  -static -static-libgcc -static-libstdc++ \
  -DUNICODE -D_UNICODE -DNOMINMAX \
  -Isrc src/main.cpp build/app.res.o -o 无限本.exe \
  -lcomctl32 -lcomdlg32 -lbcrypt -lcrypt32 -lshell32 -lole32 -luuid -luser32 -lgdi32
```

## 更新日志

详细的版本迭代、功能新增与问题修复记录请参阅 [CHANGELOG.md](CHANGELOG.md)。

## 开源协议

本项目基于 [MIT License](LICENSE) 开源。
