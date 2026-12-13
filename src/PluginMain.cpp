#include <windows.h>
#include <shlobj.h>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "PluginInterface.h"
#include "Notepad_plus_msgs.h"
#include "ConfigStore.hpp"
#include "HistoryStore.hpp"
#include "VaultClient.hpp"

namespace {
constexpr wchar_t kPluginName[] = L"NppVaultSync";
constexpr int kNbFunc = 4;

HINSTANCE g_hInst = nullptr;
NppData g_nppData{};
FuncItem g_funcItems[kNbFunc]{};

std::mutex g_cfgMutex;
VaultConfig g_cfg;
std::filesystem::path g_cfgPath;

std::atomic<bool> g_stopWorker{ false };
std::thread g_worker;

std::wstring GetCurrentNppFile() {
    wchar_t buf[MAX_PATH]{};
    if (SendMessageW(g_nppData._nppHandle, NPPM_GETFULLCURRENTPATH, MAX_PATH, reinterpret_cast<LPARAM>(buf))) {
        return buf;
    }
    return {};
}

void RunSyncPass() {
    VaultConfig cfg;
    {
        std::lock_guard lk(g_cfgMutex);
        cfg = g_cfg;
    }
    if (cfg.localFolder.empty() || cfg.selectedRepo.empty() || cfg.username.empty() || cfg.apiKey.empty()) {
        return;
    }

    std::filesystem::path root(cfg.localFolder);
    std::error_code ec;
    std::filesystem::create_directories(root, ec);

    std::vector<RemoteDocMeta> remoteDocs;
    if (!VaultClient::ListRemoteDocs(cfg, remoteDocs)) {
        return;
    }

    std::unordered_map<std::string, RemoteDocMeta> remoteMap;
    for (auto& d : remoteDocs) remoteMap[d.relPath] = d;

    for (const auto& [rel, meta] : remoteMap) {
        std::filesystem::path localFile = root / ConfigStore::FromUtf8(rel);
        bool needDownload = !std::filesystem::exists(localFile, ec);
        if (!needDownload) {
            std::ifstream in(localFile, std::ios::binary);
            std::string localContent((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            std::string localSha = HistoryStore::ComputeSha256(localContent);
            auto localTime = std::chrono::duration_cast<std::chrono::seconds>(
                std::filesystem::last_write_time(localFile, ec).time_since_epoch()).count();
            if (localSha != meta.sha256 && meta.mtime > localTime) {
                needDownload = true;
            }
        }
        if (needDownload) {
            std::string content;
            if (VaultClient::DownloadDoc(cfg, rel, content)) {
                HistoryStore::RecordSnapshotIfChanged(root, localFile);
                std::filesystem::create_directories(localFile.parent_path(), ec);
                std::ofstream out(localFile, std::ios::binary | std::ios::trunc);
                out.write(content.data(), static_cast<std::streamsize>(content.size()));
                out.close();
                SendMessageW(g_nppData._nppHandle, NPPM_RELOADFILE, FALSE, reinterpret_cast<LPARAM>(localFile.c_str()));
            }
        }
    }

    for (const auto& entry : std::filesystem::recursive_directory_iterator(root, ec)) {
        if (!entry.is_regular_file()) continue;
        auto rel = std::filesystem::relative(entry.path(), root, ec);
        if (ec) continue;
        auto u8 = rel.generic_u8string();
        std::string relUtf8(reinterpret_cast<const char*>(u8.data()), u8.size());
        if (relUtf8.starts_with(".npp_history")) continue;

        std::ifstream in(entry.path(), std::ios::binary);
        std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::string sha = HistoryStore::ComputeSha256(content);

        auto it = remoteMap.find(relUtf8);
        if (it == remoteMap.end() || it->second.sha256 != sha) {
            VaultClient::UploadDoc(cfg, relUtf8, content);
        }
    }
}

void StartSyncWorker() {
    g_stopWorker = false;
    g_worker = std::thread([] {
        while (!g_stopWorker) {
            int interval = 10;
            bool enabled = true;
            {
                std::lock_guard lk(g_cfgMutex);
                interval = g_cfg.syncIntervalSec;
                enabled = g_cfg.autoSync;
            }
            if (enabled) RunSyncPass();
            for (int i = 0; i < interval * 10 && !g_stopWorker; ++i) {
                Sleep(100);
            }
        }
    });
}

struct SettingsControls {
    HWND hwnd = nullptr;
    HWND edUrl = nullptr, edUser = nullptr, edKey = nullptr, edFolder = nullptr, cbRepo = nullptr;
    bool done = false;
};

static std::wstring GetText(HWND h) {
    int len = GetWindowTextLengthW(h);
    std::wstring s(len + 1, L'\0');
    GetWindowTextW(h, s.data(), len + 1);
    s.resize(len);
    return s;
}

static LRESULT CALLBACK SettingsWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* ctx = reinterpret_cast<SettingsControls*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == 101) {
            BROWSEINFOW bi{};
            bi.hwndOwner = hwnd;
            bi.lpszTitle = L"选择绑定的本地仓库文件夹";
            bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
            if (PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi)) {
                wchar_t path[MAX_PATH]{};
                if (SHGetPathFromIDListW(pidl, path)) SetWindowTextW(ctx->edFolder, path);
                CoTaskMemFree(pidl);
            }
        } else if (id == 102) {
            VaultConfig tmp;
            tmp.serverUrl = GetText(ctx->edUrl);
            tmp.username = GetText(ctx->edUser);
            tmp.apiKey = GetText(ctx->edKey);
            std::vector<std::wstring> repos;
            if (VaultClient::VerifyAndListRepos(tmp, repos)) {
                SendMessageW(ctx->cbRepo, CB_RESETCONTENT, 0, 0);
                for (const auto& r : repos) SendMessageW(ctx->cbRepo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(r.c_str()));
                if (!repos.empty()) SendMessageW(ctx->cbRepo, CB_SETCURSEL, 0, 0);
                MessageBoxW(hwnd, L"登录成功，已读取仓库列表。", kPluginName, MB_ICONINFORMATION);
            } else {
                MessageBoxW(hwnd, L"登录或读取仓库失败，请检查地址、账号与密钥。", kPluginName, MB_ICONERROR);
            }
        } else if (id == IDOK) {
            std::lock_guard lk(g_cfgMutex);
            g_cfg.serverUrl = GetText(ctx->edUrl);
            g_cfg.username = GetText(ctx->edUser);
            g_cfg.apiKey = GetText(ctx->edKey);
            g_cfg.localFolder = GetText(ctx->edFolder);
            g_cfg.selectedRepo = GetText(ctx->cbRepo);
            ConfigStore::Save(g_cfgPath, g_cfg);
            ctx->done = true;
            DestroyWindow(hwnd);
        } else if (id == IDCANCEL) {
            ctx->done = true;
            DestroyWindow(hwnd);
        }
        return 0;
    }
    case WM_CLOSE:
        if (ctx) ctx->done = true;
        DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void CmdOpenSettings() {
    const wchar_t* clsName = L"NppVaultSyncSettingsWnd";
    WNDCLASSW wc{};
    wc.lpfnWndProc = SettingsWndProc;
    wc.hInstance = g_hInst;
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = clsName;
    RegisterClassW(&wc);

    SettingsControls ctx;
    HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, clsName, L"NppVaultSync - 账号与仓库绑定",
                                WS_POPUP | WS_CAPTION | WS_SYSMENU,
                                300, 200, 480, 290, g_nppData._nppHandle, nullptr, g_hInst, nullptr);
    ctx.hwnd = hwnd;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&ctx));

    auto addLabel = [&](const wchar_t* t, int y) {
        CreateWindowW(L"STATIC", t, WS_CHILD | WS_VISIBLE, 16, y + 3, 95, 20, hwnd, nullptr, g_hInst, nullptr);
    };
    auto addEdit = [&](const std::wstring& v, int y, int w = 335, DWORD extra = 0) {
        return CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", v.c_str(), WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | extra,
                               115, y, w, 24, hwnd, nullptr, g_hInst, nullptr);
    };

    VaultConfig snap;
    { std::lock_guard lk(g_cfgMutex); snap = g_cfg; }

    addLabel(L"服务器地址:", 18); ctx.edUrl = addEdit(snap.serverUrl, 18);
    addLabel(L"账号:", 52);       ctx.edUser = addEdit(snap.username, 52);
    addLabel(L"密钥/Token:", 86); ctx.edKey = addEdit(snap.apiKey, 86, 235, ES_PASSWORD);
    CreateWindowW(L"BUTTON", L"登录/拉取仓库", WS_CHILD | WS_VISIBLE, 355, 86, 95, 24, hwnd, reinterpret_cast<HMENU>(102), g_hInst, nullptr);

    addLabel(L"选择仓库:", 120);
    ctx.cbRepo = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWN | WS_VSCROLL,
                               115, 120, 335, 160, hwnd, nullptr, g_hInst, nullptr);
    if (!snap.selectedRepo.empty()) SetWindowTextW(ctx.cbRepo, snap.selectedRepo.c_str());

    addLabel(L"本地文件夹:", 154); ctx.edFolder = addEdit(snap.localFolder, 154, 255);
    CreateWindowW(L"BUTTON", L"浏览...", WS_CHILD | WS_VISIBLE, 375, 154, 75, 24, hwnd, reinterpret_cast<HMENU>(101), g_hInst, nullptr);

    CreateWindowW(L"BUTTON", L"保存并启用", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 260, 205, 95, 28, hwnd, reinterpret_cast<HMENU>(IDOK), g_hInst, nullptr);
    CreateWindowW(L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE, 365, 205, 85, 28, hwnd, reinterpret_cast<HMENU>(IDCANCEL), g_hInst, nullptr);

    EnableWindow(g_nppData._nppHandle, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    MSG msg{};
    while (!ctx.done && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    EnableWindow(g_nppData._nppHandle, TRUE);
    SetForegroundWindow(g_nppData._nppHandle);
}

void CmdSyncNow() {
    std::thread([] {
        RunSyncPass();
        MessageBoxW(g_nppData._nppHandle, L"同步检查完成。", kPluginName, MB_ICONINFORMATION);
    }).detach();
}

void CmdRestoreLatestHistory() {
    VaultConfig cfg;
    { std::lock_guard lk(g_cfgMutex); cfg = g_cfg; }
    std::wstring cur = GetCurrentNppFile();
    if (cfg.localFolder.empty() || cur.empty()) {
        MessageBoxW(g_nppData._nppHandle, L"请先绑定本地仓库并打开文件。", kPluginName, MB_ICONWARNING);
        return;
    }
    auto list = HistoryStore::ListHistory(cfg.localFolder, cur);
    if (list.size() < 2) {
        MessageBoxW(g_nppData._nppHandle, L"当前文件暂无可回滚的更早历史快照。", kPluginName, MB_ICONINFORMATION);
        return;
    }
    const auto& prev = list[list.size() - 2];
    std::wstring msg = L"是否回滚到上一历史版本？\n时间: " + ConfigStore::FromUtf8(prev.timestamp);
    if (MessageBoxW(g_nppData._nppHandle, msg.c_str(), kPluginName, MB_YESNO | MB_ICONQUESTION) == IDYES) {
        if (HistoryStore::RestoreSnapshot(prev, cur)) {
            SendMessageW(g_nppData._nppHandle, NPPM_RELOADFILE, FALSE, reinterpret_cast<LPARAM>(cur.c_str()));
        }
    }
}

void CmdToggleAutoSync() {
    std::lock_guard lk(g_cfgMutex);
    g_cfg.autoSync = !g_cfg.autoSync;
    ConfigStore::Save(g_cfgPath, g_cfg);
    MessageBoxW(g_nppData._nppHandle, g_cfg.autoSync ? L"已开启自动后台读取/同步" : L"已暂停自动后台读取/同步（仍保留离线保存备份）", kPluginName, MB_ICONINFORMATION);
}
} // namespace

BOOL APIENTRY DllMain(HINSTANCE hInst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) g_hInst = hInst;
    return TRUE;
}

extern "C" __declspec(dllexport) BOOL isUnicode() { return TRUE; }
extern "C" __declspec(dllexport) const wchar_t* getName() { return kPluginName; }

extern "C" __declspec(dllexport) void setInfo(NppData notpadPlusData) {
    g_nppData = notpadPlusData;
    wchar_t cfgDir[MAX_PATH]{};
    SendMessageW(g_nppData._nppHandle, NPPM_GETPLUGINSCONFIGDIR, MAX_PATH, reinterpret_cast<LPARAM>(cfgDir));
    g_cfgPath = std::filesystem::path(cfgDir) / L"NppVaultSync.cfg";
    {
        std::lock_guard lk(g_cfgMutex);
        g_cfg = ConfigStore::Load(g_cfgPath);
    }

    auto setMenu = [](int idx, const wchar_t* name, PFUNCPLUGINCMD fn) {
        wcsncpy_s(g_funcItems[idx]._itemName, name, _TRUNCATE);
        g_funcItems[idx]._pFunc = fn;
    };
    setMenu(0, L"登录账号与绑定仓库...", CmdOpenSettings);
    setMenu(1, L"立即同步当前仓库", CmdSyncNow);
    setMenu(2, L"回滚当前文件上一历史版本", CmdRestoreLatestHistory);
    setMenu(3, L"开启 / 暂停自动同步", CmdToggleAutoSync);
}

extern "C" __declspec(dllexport) FuncItem* getFuncsArray(int* nbF) {
    *nbF = kNbFunc;
    return g_funcItems;
}

extern "C" __declspec(dllexport) void beNotified(SCNotification* notifyCode) {
    switch (notifyCode->nmhdr.code) {
    case NPPN_READY:
        StartSyncWorker();
        break;
    case NPPN_FILESAVED: {
        wchar_t pathBuf[MAX_PATH]{};
        if (SendMessageW(g_nppData._nppHandle, NPPM_GETFULLPATHFROMBUFFERID,
                         notifyCode->nmhdr.idFrom, reinterpret_cast<LPARAM>(pathBuf))) {
            VaultConfig cfg;
            { std::lock_guard lk(g_cfgMutex); cfg = g_cfg; }
            if (!cfg.localFolder.empty()) {
                HistoryStore::RecordSnapshotIfChanged(cfg.localFolder, pathBuf);
            }
        }
        break;
    }
    case NPPN_SHUTDOWN:
        g_stopWorker = true;
        if (g_worker.joinable()) g_worker.join();
        break;
    default:
        break;
    }
}

extern "C" __declspec(dllexport) LRESULT messageProc(UINT, WPARAM, LPARAM) { return TRUE; }
