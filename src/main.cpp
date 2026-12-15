#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <richedit.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "HistoryEngine.hpp"
#include "SessionEngine.hpp"

namespace fs = std::filesystem;

namespace {

// Control & Command IDs
constexpr int IDC_TAB = 1001;
constexpr int IDC_EDITOR = 1002;
constexpr int IDC_STATUS = 1003;
constexpr int IDC_HIST_LIST = 1004;
constexpr int IDC_HIST_PREVIEW = 1005;
constexpr int IDC_BTN_RESTORE = 1006;
constexpr int IDC_BTN_DIFF_MODE = 1007;
constexpr int IDC_BTN_SNAPSHOT = 1008;
constexpr int IDC_HIST_LABEL = 1009;
constexpr int IDC_TREE_VAULT = 1010;
constexpr int IDC_BTN_NEW_NOTE = 1011;
constexpr int IDC_BTN_NEW_FOLDER = 1012;
constexpr int IDC_BTN_OPEN_VAULT = 1013;
constexpr int IDC_BTN_REFRESH_TREE = 1014;
constexpr int IDC_SEARCH_BOX = 1015;
constexpr int IDC_BTN_FMT_BOLD = 1016;
constexpr int IDC_BTN_FMT_SIZE_UP = 1017;
constexpr int IDC_BTN_FMT_SIZE_DOWN = 1018;
constexpr int IDC_COMBO_FONTSIZE = 1019;
constexpr int IDC_BTN_ZOOM_IN = 1020;
constexpr int IDC_BTN_ZOOM_OUT = 1021;
constexpr int IDC_BTN_ZOOM_RESET = 1022;
constexpr int IDC_BTN_TOGGLE_HIST = 1023;
constexpr int IDC_BTN_VAULT_KEY = 1024;
constexpr int IDC_COMBO_LINESPACE = 1025;

constexpr int IDM_VIEW_SIDEBAR = 2303;
constexpr int IDM_CTX_NEW_NOTE = 2601;
constexpr int IDM_CTX_NEW_FOLDER = 2602;
constexpr int IDM_CTX_RENAME = 2603;
constexpr int IDM_CTX_DELETE = 2604;
constexpr int IDM_CTX_EXPLORE = 2605;

constexpr int IDM_FILE_NEW = 2001;
constexpr int IDM_FILE_OPEN = 2002;
constexpr int IDM_FILE_SAVE = 2003;
constexpr int IDM_FILE_SAVEAS = 2004;
constexpr int IDM_FILE_CLOSE = 2005;
constexpr int IDM_FILE_VAULT_KEY = 2007;
constexpr int IDM_FILE_EXIT = 2006;

constexpr int IDM_EDIT_UNDO = 2101;
constexpr int IDM_EDIT_REDO = 2102;
constexpr int IDM_EDIT_CUT = 2103;
constexpr int IDM_EDIT_COPY = 2104;
constexpr int IDM_EDIT_PASTE = 2105;
constexpr int IDM_EDIT_SELECTALL = 2106;

constexpr int IDM_SEARCH_FIND = 2201;
constexpr int IDM_SEARCH_NEXT = 2202;

constexpr int IDM_VIEW_WRAP = 2301;
constexpr int IDM_VIEW_HISTORY = 2302;
constexpr int IDM_HIST_SNAPSHOT = 2401;
constexpr int IDM_TAB_NEXT = 2501;
constexpr int IDM_FMT_BOLD = 2701;
constexpr int IDM_FMT_SIZE_UP = 2702;
constexpr int IDM_FMT_SIZE_DOWN = 2703;
constexpr int IDM_VIEW_ZOOM_IN = 2704;
constexpr int IDM_VIEW_ZOOM_OUT = 2705;
constexpr int IDM_VIEW_ZOOM_RESET = 2706;

constexpr UINT_PTR TIMER_AUTOSAVE = 1;

struct TabDoc {
    std::wstring docKey;
    std::wstring filePath;
    std::wstring title;
    std::wstring content;
    bool dirty = false;
    bool needsSnapshot = false;
    ULONGLONG lastEditTick = 0;
    ULONGLONG lastAutoSaveTick = 0;
};

HINSTANCE g_hInst = nullptr;
HWND g_hMain = nullptr;
HWND g_hTab = nullptr;
HWND g_hEditor = nullptr;
HWND g_hStatus = nullptr;
HWND g_hHistLabel = nullptr;
HWND g_hHistList = nullptr;
HWND g_hHistPreview = nullptr;
HWND g_hBtnRestore = nullptr;
HWND g_hBtnDiffMode = nullptr;
HWND g_hBtnSnapshot = nullptr;
HWND g_hSearchBox = nullptr;
std::wstring g_searchQuery;
HWND g_hBtnNewNote = nullptr;
HWND g_hBtnNewFolder = nullptr;
HWND g_hBtnOpenVault = nullptr;
HWND g_hBtnRefreshTree = nullptr;
HWND g_hTree = nullptr;
HWND g_hBtnBold = nullptr;
HWND g_hBtnSizeUp = nullptr;
HWND g_hBtnSizeDown = nullptr;
HWND g_hComboFontSize = nullptr;
HWND g_hBtnZoomIn = nullptr;
HWND g_hBtnZoomOut = nullptr;
HWND g_hBtnZoomReset = nullptr;
HWND g_hBtnToggleHist = nullptr;
HWND g_hBtnVaultKey = nullptr;
HWND g_hComboLineSpace = nullptr;
bool g_showSidebar = true;
fs::path g_vaultRoot;
std::unordered_map<HTREEITEM, fs::path> g_treePaths;
int g_folderIconIdx = 0;
int g_fileIconIdx = 0;
HTREEITEM g_ctxTargetItem = nullptr;
HFONT g_hUiFont = nullptr;
HFONT g_hCodeFont = nullptr;
HACCEL g_hAccel = nullptr;
HBRUSH g_brSidebar = nullptr;
HBRUSH g_brPanel = nullptr;
HBRUSH g_brWhite = nullptr;
HBRUSH g_brDivider = nullptr;

fs::path g_dataDir;
std::vector<TabDoc> g_tabs;
int g_activeTab = -1;
bool g_updatingEditor = false;
bool g_showHistory = false;
bool g_diffMode = true;
bool g_wordWrap = false;
int g_zoomPct = 100;
int g_untitledSeq = 1;
std::wstring g_lastSnapshotTime = L"待触发";
std::vector<RevisionEntry> g_currentRevisions;

// Find dialog state
UINT g_findMsg = 0;
HWND g_hFindDlg = nullptr;
FINDREPLACEW g_fr{};
wchar_t g_findBuf[256]{};

// 无限本 style Column Mode Selection (Alt+Shift+Arrows)
struct ColumnSel {
    bool active = false;
    int anchorLine = 0;
    int anchorCol = 0;
    int caretLine = 0;
    int caretCol = 0;
};
ColumnSel g_colSel;
void ClearColumnSelection(bool redraw = true);
void RefreshVaultTree(const fs::path& selectPath = fs::path());
bool WriteFileUtf8(const fs::path& p, const std::wstring& text);


void ResolveRepoDirs(fs::path& outRepoRoot, fs::path& outMetaDir) {
    wchar_t exePath[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    fs::path exeDir = fs::path(exePath).parent_path();
    fs::path candidate = exeDir / L"VaultRepo";
    std::error_code ec;
    fs::create_directories(candidate, ec);
    if (!ec) {
        fs::path probe = candidate / L".write_test";
        std::ofstream ofs(probe);
        if (ofs) {
            ofs.close();
            fs::remove(probe, ec);
            outRepoRoot = candidate;
            outMetaDir = candidate / L".vault_meta";
            fs::create_directories(outMetaDir, ec);
            return;
        }
    }
    PWSTR appData = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &appData)) && appData) {
        fs::path fallback = fs::path(appData) / L"无限本" / L"VaultRepo";
        CoTaskMemFree(appData);
        fs::create_directories(fallback, ec);
        outRepoRoot = fallback;
        outMetaDir = fallback / L".vault_meta";
        fs::create_directories(outMetaDir, ec);
        return;
    }
    outRepoRoot = candidate;
    outMetaDir = candidate / L".vault_meta";
}

std::wstring GetEditorText() {
    int len = GetWindowTextLengthW(g_hEditor);
    if (len <= 0) return L"";
    std::wstring buf(len + 1, L'\0');
    int copied = GetWindowTextW(g_hEditor, buf.data(), len + 1);
    buf.resize(copied);
    return buf;
}

void SetEditorText(HWND hEdit, const std::wstring& text) {
    g_updatingEditor = true;
    SetWindowTextW(hEdit, text.c_str());
    g_updatingEditor = false;
}

std::wstring MakeTabDisplayTitle(const TabDoc& t) {
    return (t.dirty ? L"* " : L"") + t.title;
}

void UpdateTabHeader(int idx) {
    if (idx < 0 || idx >= (int)g_tabs.size()) return;
    std::wstring txt = MakeTabDisplayTitle(g_tabs[idx]);
    TCITEMW tie{};
    tie.mask = TCIF_TEXT;
    tie.pszText = txt.data();
    TabCtrl_SetItem(g_hTab, idx, &tie);
}

void UpdateWindowTitle() {
    if (g_activeTab >= 0 && g_activeTab < (int)g_tabs.size()) {
        const auto& t = g_tabs[g_activeTab];
        std::wstring name = t.filePath.empty() ? t.title : t.filePath;
        std::wstring title = (t.dirty ? L"* " : L"") + name + L" - 无限本";
        SetWindowTextW(g_hMain, title.c_str());
    } else {
        SetWindowTextW(g_hMain, L"无限本");
    }
}

void UpdateStatusBar() {
    if (!g_hStatus || g_activeTab < 0 || g_activeTab >= (int)g_tabs.size()) return;
    DWORD selStart = 0, selEnd = 0;
    SendMessageW(g_hEditor, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd);
    LRESULT lineIdx = SendMessageW(g_hEditor, EM_LINEFROMCHAR, selStart, 0);
    LRESULT lineStart = SendMessageW(g_hEditor, EM_LINEINDEX, lineIdx, 0);
    LRESULT col = (LRESULT)selStart - lineStart + 1;
    int totalLen = GetWindowTextLengthW(g_hEditor);

    std::wostringstream oss;
    if (g_colSel.active) {
        int l0 = std::min(g_colSel.anchorLine, g_colSel.caretLine) + 1;
        int l1 = std::max(g_colSel.anchorLine, g_colSel.caretLine) + 1;
        int c0 = std::min(g_colSel.anchorCol, g_colSel.caretCol) + 1;
        int c1 = std::max(g_colSel.anchorCol, g_colSel.caretCol) + 1;
        oss << L" [列选模式] 行 " << l0 << L"-" << l1 << L" (" << (l1 - l0 + 1) << L"行), 列 " << c0 << L"-" << c1;
    } else {
        oss << L" Ln " << (lineIdx + 1) << L", Col " << col;
    }
    oss << L"   |   字符: " << totalLen
        << L"   |   UTF-8"
        << L"   |   历史版本数: " << g_currentRevisions.size()
        << L"   |   最近快照: " << g_lastSnapshotTime;
    SendMessageW(g_hStatus, SB_SETTEXTW, 0, (LPARAM)oss.str().c_str());
}

void RefreshRevisionPreview() {
    if (!g_hHistList || !g_hHistPreview) return;
    int sel = (int)SendMessageW(g_hHistList, LB_GETCURSEL, 0, 0);
    if (sel < 0 || sel >= (int)g_currentRevisions.size()) {
        SetWindowTextW(g_hHistPreview, L"选择上方任意历史版本即可预览内容或查看行级差异。\r\n\r\n提示：停止输入 30 秒或按 Ctrl+S 保存时，系统会自动去重生成历史快照。");
        return;
    }
    const auto& rev = g_currentRevisions[sel];
    std::wstring snap = HistoryEngine::LoadSnapshot(rev.snapshotPath);
    if (g_diffMode && g_activeTab >= 0 && g_activeTab < (int)g_tabs.size()) {
        std::wstring cur = GetEditorText();
        std::wstring diff = HistoryEngine::BuildLineDiff(snap, cur);
        SetWindowTextW(g_hHistPreview, diff.c_str());
    } else {
        SetWindowTextW(g_hHistPreview, snap.c_str());
    }
}

void RefreshHistoryPanel() {
    if (!g_hHistList || g_activeTab < 0 || g_activeTab >= (int)g_tabs.size()) return;
    const auto& doc = g_tabs[g_activeTab];
    g_currentRevisions = HistoryEngine::ListRevisions(g_dataDir, doc.docKey);
    SendMessageW(g_hHistList, LB_RESETCONTENT, 0, 0);
    for (const auto& r : g_currentRevisions) {
        std::wostringstream line;
        line << r.timestamp << L"  [" << r.trigger << L"]  (" << r.bytes << L" B)";
        SendMessageW(g_hHistList, LB_ADDSTRING, 0, (LPARAM)line.str().c_str());
    }
    if (!g_currentRevisions.empty()) {
        SendMessageW(g_hHistList, LB_SETCURSEL, 0, 0);
    }
    RefreshRevisionPreview();
    UpdateStatusBar();
}

void SyncCurrentTabFromEditor() {
    if (g_activeTab >= 0 && g_activeTab < (int)g_tabs.size()) {
        g_tabs[g_activeTab].content = GetEditorText();
    }
}


bool g_syncingTree = false;
void SyncTreeSelectionToActiveTab() {
    if (!g_hTree || g_activeTab < 0 || g_activeTab >= (int)g_tabs.size()) return;
    const auto& curPath = g_tabs[g_activeTab].filePath;
    if (curPath.empty()) return;
    for (const auto& [hItem, p] : g_treePaths) {
        if (_wcsicmp(p.c_str(), curPath.c_str()) == 0) {
            g_syncingTree = true;
            TreeView_EnsureVisible(g_hTree, hItem);
            TreeView_SelectItem(g_hTree, hItem);
            g_syncingTree = false;
            InvalidateRect(g_hTree, nullptr, TRUE);
            return;
        }
    }
}

void SwitchToTab(int idx) {
    ClearColumnSelection(false);
    if (idx < 0 || idx >= (int)g_tabs.size()) return;
    if (g_activeTab != idx) {
        SyncCurrentTabFromEditor();
        g_activeTab = idx;
    }
    TabCtrl_SetCurSel(g_hTab, idx);
    SetEditorText(g_hEditor, g_tabs[idx].content);
    SendMessageW(g_hEditor, EM_EMPTYUNDOBUFFER, 0, 0);
    if (g_zoomPct != 100) SendMessageW(g_hEditor, EM_SETZOOM, (WPARAM)g_zoomPct, 100);
    UpdateWindowTitle();
    RefreshHistoryPanel();
    SyncTreeSelectionToActiveTab();
    SetFocus(g_hEditor);
}

fs::path NextAutoNotePath(const fs::path& dir) {
    std::error_code ec;
    fs::create_directories(dir, ec);
    for (int i = 1; i < 10000; ++i) {
        fs::path p = dir / (L"笔记 " + std::to_wstring(i) + L".txt");
        if (!fs::exists(p, ec)) return p;
    }
    return dir / (L"笔记_" + HistoryEngine::NowTimestamp(true) + L".txt");
}

void AddNewTab(const std::wstring& title, const std::wstring& filePath, const std::wstring& content, const std::wstring& docKey = L"", bool dirty = false) {
    SyncCurrentTabFromEditor();
    TabDoc t;
    if (filePath.empty() && !g_vaultRoot.empty()) {
        fs::path autoPath = NextAutoNotePath(g_vaultRoot);
        WriteFileUtf8(autoPath, content);
        t.filePath = autoPath.wstring();
        t.title = autoPath.filename().wstring();
        t.docKey = L"file:" + t.filePath;
    } else {
        t.filePath = filePath;
        t.title = title;
        t.docKey = !docKey.empty() ? docKey : (filePath.empty() ? L"untitled" : L"file:" + filePath);
    }
    t.content = content;
    t.dirty = dirty;

    g_tabs.push_back(std::move(t));
    int newIdx = (int)g_tabs.size() - 1;
    std::wstring disp = MakeTabDisplayTitle(g_tabs[newIdx]);
    TCITEMW tie{};
    tie.mask = TCIF_TEXT;
    tie.pszText = disp.data();
    TabCtrl_InsertItem(g_hTab, newIdx, &tie);
    SwitchToTab(newIdx);
    if (g_hTree && !g_tabs[newIdx].filePath.empty()) RefreshVaultTree(g_tabs[newIdx].filePath);
}

bool IsInsideRepo(const fs::path& p) {
    if (g_vaultRoot.empty()) return false;
    std::wstring ps = p.lexically_normal().wstring();
    std::wstring rs = g_vaultRoot.lexically_normal().wstring();
    if (ps.size() < rs.size()) return false;
    return _wcsnicmp(ps.c_str(), rs.c_str(), rs.size()) == 0;
}

bool ReadFileUtf8OrAnsi(const fs::path& p, std::wstring& outText) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) return false;
    std::string raw((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    if (CryptoEngine::IsAesEncrypted(raw)) {
        std::string plain;
        if (!CryptoEngine::DecryptAesGcm(raw, HistoryEngine::GetPassphraseUtf8(), plain)) {
            return false;
        }
        outText = HistoryEngine::FromUtf8(plain);
        return true;
    }
    if (raw.size() >= 3 && (unsigned char)raw[0] == 0xEF && (unsigned char)raw[1] == 0xBB && (unsigned char)raw[2] == 0xBF) {
        raw = raw.substr(3);
        outText = HistoryEngine::FromUtf8(raw);
        return true;
    }
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, raw.data(), (int)raw.size(), nullptr, 0);
    if (n > 0 || raw.empty()) {
        outText = HistoryEngine::FromUtf8(raw);
        return true;
    }
    int acpLen = MultiByteToWideChar(CP_ACP, 0, raw.data(), (int)raw.size(), nullptr, 0);
    std::wstring w(acpLen, L'\0');
    MultiByteToWideChar(CP_ACP, 0, raw.data(), (int)raw.size(), w.data(), acpLen);
    outText = std::move(w);
    return true;
}

bool WriteFileUtf8(const fs::path& p, const std::wstring& text) {
    std::string u8 = HistoryEngine::ToUtf8(text);
    if (IsInsideRepo(p) && !HistoryEngine::GetPassphraseUtf8().empty()) {
        std::string blob;
        if (!CryptoEngine::EncryptAesGcm(u8, HistoryEngine::GetPassphraseUtf8(), blob)) return false;
        return HistoryEngine::AtomicWriteBytes(p, blob);
    }
    return HistoryEngine::AtomicWriteBytes(p, u8);
}

void OpenFileFromPath(const std::wstring& path) {
    for (int i = 0; i < (int)g_tabs.size(); ++i) {
        if (_wcsicmp(g_tabs[i].filePath.c_str(), path.c_str()) == 0) {
            SwitchToTab(i);
            return;
        }
    }
    std::wstring text;
    if (!ReadFileUtf8OrAnsi(path, text)) {
        MessageBoxW(g_hMain, L"无法读取该文件。", L"无限本", MB_ICONERROR);
        return;
    }
    fs::path p(path);
    AddNewTab(p.filename().wstring(), path, text, L"file:" + path, false);
    std::wstring ts;
    if (HistoryEngine::RecordSnapshotIfChanged(g_dataDir, g_tabs[g_activeTab].docKey, text, L"打开基线", &ts)) {
        g_lastSnapshotTime = ts;
        RefreshHistoryPanel();
    }
}

void DoOpenFileDialog() {
    wchar_t buf[MAX_PATH]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_hMain;
    ofn.lpstrFilter = L"文本与代码文件 (*.txt;*.md;*.cpp;*.hpp;*.py;*.json;*.log)\0*.txt;*.md;*.cpp;*.hpp;*.py;*.json;*.log\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        OpenFileFromPath(buf);
    }
}

bool DoSaveTab(int idx, bool forceSaveAs) {
    if (idx < 0 || idx >= (int)g_tabs.size()) return false;
    if (idx == g_activeTab) SyncCurrentTabFromEditor();
    auto& tab = g_tabs[idx];

    if (!forceSaveAs && tab.filePath.empty() && !g_vaultRoot.empty()) {
        fs::path autoPath = NextAutoNotePath(g_vaultRoot);
        std::wstring oldKey = tab.docKey;
        tab.filePath = autoPath.wstring();
        tab.title = autoPath.filename().wstring();
        tab.docKey = L"file:" + tab.filePath;
        if (oldKey != tab.docKey) {
            auto oldRevs = HistoryEngine::ListRevisions(g_dataDir, oldKey);
            for (auto it = oldRevs.rbegin(); it != oldRevs.rend(); ++it) {
                std::wstring snap = HistoryEngine::LoadSnapshot(it->snapshotPath);
                HistoryEngine::RecordSnapshotIfChanged(g_dataDir, tab.docKey, snap, it->trigger);
            }
        }
    } else if (forceSaveAs || tab.filePath.empty()) {
        wchar_t buf[MAX_PATH]{};
        wcsncpy_s(buf, tab.title.c_str(), _TRUNCATE);
        OPENFILENAMEW ofn{};
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = g_hMain;
        ofn.lpstrFilter = L"文本文件 (*.txt)\0*.txt\0Markdown (*.md)\0*.md\0所有文件 (*.*)\0*.*\0";
        ofn.lpstrFile = buf;
        ofn.nMaxFile = MAX_PATH;
        ofn.lpstrDefExt = L"txt";
        ofn.Flags = OFN_OVERWRITEPROMPT;
        if (!GetSaveFileNameW(&ofn)) return false;

        std::wstring oldKey = tab.docKey;
        tab.filePath = buf;
        tab.title = fs::path(buf).filename().wstring();
        tab.docKey = L"file:" + tab.filePath;
        // Carry over untitled snapshots to file key if any
        if (oldKey != tab.docKey) {
            auto oldRevs = HistoryEngine::ListRevisions(g_dataDir, oldKey);
            for (auto it = oldRevs.rbegin(); it != oldRevs.rend(); ++it) {
                std::wstring snap = HistoryEngine::LoadSnapshot(it->snapshotPath);
                HistoryEngine::RecordSnapshotIfChanged(g_dataDir, tab.docKey, snap, it->trigger);
            }
        }
    }

    if (!WriteFileUtf8(tab.filePath, tab.content)) {
        MessageBoxW(g_hMain, L"保存文件失败，请检查写入权限。", L"无限本", MB_ICONERROR);
        return false;
    }

    tab.dirty = false;
    tab.needsSnapshot = false;
    std::wstring ts;
    if (HistoryEngine::RecordSnapshotIfChanged(g_dataDir, tab.docKey, tab.content, L"手动保存", &ts)) {
        g_lastSnapshotTime = ts;
    }
    UpdateTabHeader(idx);
    if (idx == g_activeTab) {
        UpdateWindowTitle();
        RefreshHistoryPanel();
    }
    if (g_hTree && !tab.filePath.empty()) {
        RefreshVaultTree(tab.filePath);
    }
    return true;
}

void DoCloseTab(int idx) {
    if (idx < 0 || idx >= (int)g_tabs.size()) return;
    if (idx == g_activeTab) SyncCurrentTabFromEditor();
    if (g_tabs[idx].dirty && !g_tabs[idx].filePath.empty()) {
        int res = MessageBoxW(g_hMain, L"当前文件有未保存修改，关闭前是否保存到磁盘？", L"无限本", MB_YESNOCANCEL | MB_ICONQUESTION);
        if (res == IDCANCEL) return;
        if (res == IDYES && !DoSaveTab(idx, false)) return;
    }

    g_tabs.erase(g_tabs.begin() + idx);
    TabCtrl_DeleteItem(g_hTab, idx);
    if (g_tabs.empty()) {
        g_activeTab = -1;
        AddNewTab(L"新建文档 " + std::to_wstring(g_untitledSeq++), L"", L"");
    } else {
        int next = std::min(idx, (int)g_tabs.size() - 1);
        g_activeTab = -1;
        SwitchToTab(next);
    }
}

void DoRestoreSelectedRevision() {
    if (g_activeTab < 0 || g_activeTab >= (int)g_tabs.size()) return;
    int sel = (int)SendMessageW(g_hHistList, LB_GETCURSEL, 0, 0);
    if (sel < 0 || sel >= (int)g_currentRevisions.size()) {
        MessageBoxW(g_hMain, L"请先在右侧列表选择一个历史版本。", L"无限本", MB_ICONINFORMATION);
        return;
    }
    const auto& rev = g_currentRevisions[sel];
    std::wstring msg = L"确定将当前文档恢复到版本 [" + rev.timestamp + L"] 吗？\n\n（系统会自动先将当前内容备份为一条“恢复前备份”记录）";
    if (MessageBoxW(g_hMain, msg.c_str(), L"恢复历史版本", MB_YESNO | MB_ICONQUESTION) != IDYES) return;

    SyncCurrentTabFromEditor();
    auto& tab = g_tabs[g_activeTab];
    HistoryEngine::RecordSnapshotIfChanged(g_dataDir, tab.docKey, tab.content, L"恢复前备份");

    std::wstring restored = HistoryEngine::LoadSnapshot(rev.snapshotPath);
    tab.content = restored;
    tab.dirty = true;
    SetEditorText(g_hEditor, restored);
    UpdateTabHeader(g_activeTab);
    UpdateWindowTitle();
    RefreshHistoryPanel();
}

void SaveCurrentSession() {
    SyncCurrentTabFromEditor();
    std::vector<SavedTabInfo> list;
    for (const auto& t : g_tabs) {
        SavedTabInfo s;
        s.docKey = t.docKey;
        s.filePath = t.filePath;
        s.title = t.title;
        s.dirty = t.dirty;
        s.draftContent = t.content;
        list.push_back(std::move(s));
    }
    SessionEngine::SaveSession(g_dataDir, list, std::max(0, g_activeTab));
}

void LayoutChildren() {
    if (!g_hMain) return;
    RECT rc{};
    GetClientRect(g_hMain, &rc);
    int W = rc.right - rc.left;
    int H = rc.bottom - rc.top;

    SendMessageW(g_hStatus, WM_SIZE, 0, 0);
    RECT rcStatus{};
    GetWindowRect(g_hStatus, &rcStatus);
    int statusH = rcStatus.bottom - rcStatus.top;

    int sideW = g_showSidebar ? std::min(270, std::max(210, W / 5)) : 0;
    int sideGap = g_showSidebar ? 1 : 0;
    int totalBodyH = std::max(50, H - statusH);

    int showSide = g_showSidebar ? SW_SHOW : SW_HIDE;
    ShowWindow(g_hSearchBox, showSide);
    ShowWindow(g_hBtnNewNote, showSide);
    ShowWindow(g_hBtnNewFolder, showSide);
    ShowWindow(g_hBtnOpenVault, showSide);
    ShowWindow(g_hBtnRefreshTree, showSide);
    ShowWindow(g_hTree, showSide);

    if (g_showSidebar) {
        int pad = 5;
        int sw = sideW - pad * 2;
        MoveWindow(g_hSearchBox, pad, 4, sw, 24, TRUE);
        int bw = (sw - 9) / 4;
        MoveWindow(g_hBtnNewNote, pad, 32, bw, 26, TRUE);
        MoveWindow(g_hBtnNewFolder, pad + bw + 3, 32, bw, 26, TRUE);
        MoveWindow(g_hBtnOpenVault, pad + (bw + 3) * 2, 32, bw, 26, TRUE);
        MoveWindow(g_hBtnRefreshTree, pad + (bw + 3) * 3, 32, bw, 26, TRUE);
        MoveWindow(g_hTree, pad, 62, sw, std::max(50, totalBodyH - 66), TRUE);
    }

    int mainX = sideW + sideGap;
    int remW = std::max(150, W - mainX);
    ShowWindow(g_hTab, SW_HIDE);

    int bodyY = 0;
    int bodyH = std::max(50, H - statusH);
    int histW = g_showHistory ? std::min(360, std::max(260, remW / 3)) : 0;
    int editorW = std::max(100, remW - histW - (g_showHistory ? 1 : 0));

    int tbY = 4;
    int tbH = 26;
    int tx = mainX + 6;
    MoveWindow(g_hBtnBold, tx, tbY, 64, tbH, TRUE); tx += 68;
    MoveWindow(g_hBtnSizeUp, tx, tbY, 44, tbH, TRUE); tx += 48;
    MoveWindow(g_hBtnSizeDown, tx, tbY, 44, tbH, TRUE); tx += 48;
    MoveWindow(g_hComboFontSize, tx, tbY + 1, 68, 220, TRUE); tx += 76;
    MoveWindow(g_hBtnZoomIn, tx, tbY, 58, tbH, TRUE); tx += 62;
    MoveWindow(g_hBtnZoomOut, tx, tbY, 58, tbH, TRUE); tx += 62;
    MoveWindow(g_hComboLineSpace, tx, tbY + 1, 76, 220, TRUE); tx += 82;
    MoveWindow(g_hBtnZoomReset, tx, tbY, 50, tbH, TRUE); tx += 56;
    int histBtnW = 94;
    int keyBtnW = 52;
    int histBtnX = std::max(tx + keyBtnW + 6, mainX + editorW - histBtnW - 8);
    MoveWindow(g_hBtnVaultKey, histBtnX - keyBtnW - 6, tbY, keyBtnW, tbH, TRUE);
    MoveWindow(g_hBtnToggleHist, histBtnX, tbY, histBtnW, tbH, TRUE);
    InvalidateRect(g_hMain, nullptr, TRUE);

    int edY = tbY + tbH + 4;
    int edH = std::max(50, H - edY - statusH);
    MoveWindow(g_hEditor, mainX, edY, editorW, edH, TRUE);
    {
        RECT rcEd{};
        GetClientRect(g_hEditor, &rcEd);
        rcEd.left += 28;
        rcEd.top += 20;
        rcEd.right = std::max(rcEd.left + 40, rcEd.right - 28);
        rcEd.bottom = std::max(rcEd.top + 20, rcEd.bottom - 16);
        SendMessageW(g_hEditor, EM_SETRECT, 0, (LPARAM)&rcEd);
    }

    int showCmd = g_showHistory ? SW_SHOW : SW_HIDE;
    ShowWindow(g_hHistLabel, showCmd);
    ShowWindow(g_hHistList, showCmd);
    ShowWindow(g_hBtnRestore, showCmd);
    ShowWindow(g_hBtnDiffMode, showCmd);
    ShowWindow(g_hBtnSnapshot, showCmd);
    ShowWindow(g_hHistPreview, showCmd);

    if (g_showHistory) {
        int hx = mainX + editorW + 1;
        int pad = 6;
        int innerW = histW - pad * 2;
        MoveWindow(g_hHistLabel, hx + pad, bodyY + 6, innerW, 24, TRUE);
        int listH = std::max(100, (bodyH - 80) / 3);
        MoveWindow(g_hHistList, hx + pad, bodyY + 32, innerW, listH, TRUE);

        int btnY = bodyY + 34 + listH;
        int btnW = (innerW - 12) / 3;
        MoveWindow(g_hBtnRestore, hx + pad, btnY, btnW, 28, TRUE);
        MoveWindow(g_hBtnDiffMode, hx + pad + btnW + 6, btnY, btnW, 28, TRUE);
        MoveWindow(g_hBtnSnapshot, hx + pad + (btnW + 6) * 2, btnY, btnW, 28, TRUE);

        int prevY = btnY + 34;
        int prevH = std::max(60, bodyY + bodyH - prevY - 6);
        MoveWindow(g_hHistPreview, hx + pad, prevY, innerW, prevH, TRUE);
    }
}

void DoFindText(bool searchDown) {
    if (g_findBuf[0] == L'\0') return;
    DWORD selStart = 0, selEnd = 0;
    SendMessageW(g_hEditor, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd);

    FINDTEXTEXW ft{};
    ft.chrg.cpMin = searchDown ? (LONG)selEnd : (LONG)selStart;
    ft.chrg.cpMax = searchDown ? -1 : 0;
    ft.lpstrText = g_findBuf;
    DWORD flags = searchDown ? FR_DOWN : 0;
    if (g_fr.Flags & FR_MATCHCASE) flags |= FR_MATCHCASE;
    if (g_fr.Flags & FR_WHOLEWORD) flags |= FR_WHOLEWORD;

    LRESULT pos = SendMessageW(g_hEditor, EM_FINDTEXTEXW, flags, (LPARAM)&ft);
    if (pos == -1 && searchDown) {
        ft.chrg.cpMin = 0;
        ft.chrg.cpMax = -1;
        pos = SendMessageW(g_hEditor, EM_FINDTEXTEXW, flags, (LPARAM)&ft);
    }
    if (pos != -1) {
        SendMessageW(g_hEditor, EM_EXSETSEL, 0, (LPARAM)&ft.chrgText);
        SendMessageW(g_hEditor, EM_SCROLLCARET, 0, 0);
    } else {
        MessageBoxW(g_hMain, L"未找到匹配内容。", L"查找", MB_ICONINFORMATION);
    }
}

void OpenFindDialog() {
    if (g_hFindDlg && IsWindow(g_hFindDlg)) {
        SetFocus(g_hFindDlg);
        return;
    }
    ZeroMemory(&g_fr, sizeof(g_fr));
    g_fr.lStructSize = sizeof(g_fr);
    g_fr.hwndOwner = g_hMain;
    g_fr.lpstrFindWhat = g_findBuf;
    g_fr.wFindWhatLen = 256;
    g_fr.Flags = FR_DOWN;
    g_hFindDlg = FindTextW(&g_fr);
}


void ClearColumnSelection(bool redraw) {
    if (!g_colSel.active) return;
    g_colSel.active = false;
    if (!g_hEditor) return;

    DWORD s0 = 0, s1 = 0;
    SendMessageW(g_hEditor, EM_GETSEL, (WPARAM)&s0, (LPARAM)&s1);
    if (redraw) SendMessageW(g_hEditor, WM_SETREDRAW, FALSE, 0);

    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_BACKCOLOR;
    cf.dwEffects = CFE_AUTOBACKCOLOR;
    SendMessageW(g_hEditor, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
    SendMessageW(g_hEditor, EM_SETSEL, s0, s1);

    if (redraw) {
        SendMessageW(g_hEditor, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(g_hEditor, nullptr, FALSE);
        UpdateStatusBar();
    }
}

void ApplyColumnHighlight() {
    if (!g_colSel.active || !g_hEditor) return;
    SendMessageW(g_hEditor, WM_SETREDRAW, FALSE, 0);

    CHARFORMAT2W cfClear{};
    cfClear.cbSize = sizeof(cfClear);
    cfClear.dwMask = CFM_BACKCOLOR;
    cfClear.dwEffects = CFE_AUTOBACKCOLOR;
    SendMessageW(g_hEditor, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cfClear);

    int l0 = std::min(g_colSel.anchorLine, g_colSel.caretLine);
    int l1 = std::max(g_colSel.anchorLine, g_colSel.caretLine);
    int c0 = std::min(g_colSel.anchorCol, g_colSel.caretCol);
    int c1 = std::max(g_colSel.anchorCol, g_colSel.caretCol);

    if (c0 < c1) {
        CHARFORMAT2W cfHi{};
        cfHi.cbSize = sizeof(cfHi);
        cfHi.dwMask = CFM_BACKCOLOR;
        cfHi.dwEffects = 0;
        cfHi.crBackColor = RGB(153, 209, 255);

        for (int line = l0; line <= l1; ++line) {
            LRESULT lineStart = SendMessageW(g_hEditor, EM_LINEINDEX, line, 0);
            if (lineStart < 0) continue;
            LRESULT lineLen = SendMessageW(g_hEditor, EM_LINELENGTH, lineStart, 0);
            int a = std::min(c0, (int)lineLen);
            int b = std::min(c1, (int)lineLen);
            if (a < b) {
                SendMessageW(g_hEditor, EM_SETSEL, (WPARAM)(lineStart + a), (LPARAM)(lineStart + b));
                SendMessageW(g_hEditor, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cfHi);
            }
        }
    }

    LRESULT curLineStart = SendMessageW(g_hEditor, EM_LINEINDEX, g_colSel.caretLine, 0);
    LRESULT curLineLen = (curLineStart >= 0) ? SendMessageW(g_hEditor, EM_LINELENGTH, curLineStart, 0) : 0;
    LRESULT caretPos = std::max<LRESULT>(0, curLineStart) + std::min(g_colSel.caretCol, (int)curLineLen);
    SendMessageW(g_hEditor, EM_SETSEL, (WPARAM)caretPos, (LPARAM)caretPos);

    SendMessageW(g_hEditor, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_hEditor, nullptr, TRUE);
    UpdateStatusBar();
}

void StepColumnSelection(int dLine, int dCol) {
    int lineCount = (int)SendMessageW(g_hEditor, EM_GETLINECOUNT, 0, 0);
    if (!g_colSel.active) {
        DWORD s0 = 0, s1 = 0;
        SendMessageW(g_hEditor, EM_GETSEL, (WPARAM)&s0, (LPARAM)&s1);
        int curLine = (int)SendMessageW(g_hEditor, EM_LINEFROMCHAR, s0, 0);
        LRESULT lineStart = SendMessageW(g_hEditor, EM_LINEINDEX, curLine, 0);
        int curCol = (int)((LRESULT)s0 - lineStart);
        g_colSel.active = true;
        g_colSel.anchorLine = curLine;
        g_colSel.anchorCol = curCol;
        g_colSel.caretLine = curLine;
        g_colSel.caretCol = curCol;
    }
    g_colSel.caretLine = std::clamp(g_colSel.caretLine + dLine, 0, std::max(0, lineCount - 1));
    g_colSel.caretCol = std::max(0, g_colSel.caretCol + dCol);
    ApplyColumnHighlight();
}

std::vector<std::wstring> SplitEditorLines(const std::wstring& text) {
    std::vector<std::wstring> lines;
    std::wstring cur;
    for (wchar_t ch : text) {
        if (ch == L'\r') continue;
        if (ch == L'\n') {
            lines.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(ch);
        }
    }
    lines.push_back(cur);
    return lines;
}

std::wstring JoinEditorLines(const std::vector<std::wstring>& lines) {
    std::wstring out;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i > 0) out += L"\r\n";
        out += lines[i];
    }
    return out;
}

void ApplyColumnEdit(const std::wstring& insertText, bool isBackspace, bool isDelete) {
    if (!g_colSel.active || !g_hEditor) return;
    int lineCount = (int)SendMessageW(g_hEditor, EM_GETLINECOUNT, 0, 0);
    if (lineCount <= 0) return;

    int l0 = std::clamp(std::min(g_colSel.anchorLine, g_colSel.caretLine), 0, lineCount - 1);
    int l1 = std::clamp(std::max(g_colSel.anchorLine, g_colSel.caretLine), 0, lineCount - 1);
    int c0 = std::min(g_colSel.anchorCol, g_colSel.caretCol);
    int c1 = std::max(g_colSel.anchorCol, g_colSel.caretCol);

    int newCol = c0;
    if (!insertText.empty()) {
        newCol = c0 + (int)insertText.size();
    } else if (isBackspace) {
        newCol = (c0 < c1) ? c0 : std::max(0, c0 - 1);
    } else if (isDelete) {
        newCol = c0;
    }

    g_updatingEditor = true;
    SendMessageW(g_hEditor, WM_SETREDRAW, FALSE, 0);

    for (int i = l1; i >= l0; --i) {
        LRESULT lineStart = SendMessageW(g_hEditor, EM_LINEINDEX, i, 0);
        if (lineStart < 0) continue;
        LRESULT lineLen = SendMessageW(g_hEditor, EM_LINELENGTH, lineStart, 0);

        if (!insertText.empty()) {
            if ((int)lineLen < c0) {
                std::wstring pad((size_t)(c0 - (int)lineLen), L' ');
                SendMessageW(g_hEditor, EM_SETSEL, (WPARAM)(lineStart + lineLen), (LPARAM)(lineStart + lineLen));
                SendMessageW(g_hEditor, EM_REPLACESEL, TRUE, (LPARAM)pad.c_str());
                SendMessageW(g_hEditor, EM_SETSEL, (WPARAM)(lineStart + c0), (LPARAM)(lineStart + c0));
                SendMessageW(g_hEditor, EM_REPLACESEL, TRUE, (LPARAM)insertText.c_str());
            } else {
                int delLen = std::max(0, std::min(c1, (int)lineLen) - c0);
                SendMessageW(g_hEditor, EM_SETSEL, (WPARAM)(lineStart + c0), (LPARAM)(lineStart + c0 + delLen));
                SendMessageW(g_hEditor, EM_REPLACESEL, TRUE, (LPARAM)insertText.c_str());
            }
        } else if (isBackspace) {
            if (c0 < c1) {
                if ((int)lineLen > c0) {
                    int delLen = std::min(c1, (int)lineLen) - c0;
                    SendMessageW(g_hEditor, EM_SETSEL, (WPARAM)(lineStart + c0), (LPARAM)(lineStart + c0 + delLen));
                    SendMessageW(g_hEditor, EM_REPLACESEL, TRUE, (LPARAM)L"");
                }
            } else if (c0 > 0 && (int)lineLen >= c0) {
                SendMessageW(g_hEditor, EM_SETSEL, (WPARAM)(lineStart + c0 - 1), (LPARAM)(lineStart + c0));
                SendMessageW(g_hEditor, EM_REPLACESEL, TRUE, (LPARAM)L"");
            }
        } else if (isDelete) {
            if (c0 < c1) {
                if ((int)lineLen > c0) {
                    int delLen = std::min(c1, (int)lineLen) - c0;
                    SendMessageW(g_hEditor, EM_SETSEL, (WPARAM)(lineStart + c0), (LPARAM)(lineStart + c0 + delLen));
                    SendMessageW(g_hEditor, EM_REPLACESEL, TRUE, (LPARAM)L"");
                }
            } else if ((int)lineLen > c0) {
                SendMessageW(g_hEditor, EM_SETSEL, (WPARAM)(lineStart + c0), (LPARAM)(lineStart + c0 + 1));
                SendMessageW(g_hEditor, EM_REPLACESEL, TRUE, (LPARAM)L"");
            }
        }
    }

    g_updatingEditor = false;
    g_colSel.anchorCol = newCol;
    g_colSel.caretCol = newCol;
    ApplyColumnHighlight();

    if (g_activeTab >= 0 && g_activeTab < (int)g_tabs.size()) {
        auto& tab = g_tabs[g_activeTab];
        tab.content = GetEditorText();
        if (!tab.dirty) {
            tab.dirty = true;
            UpdateTabHeader(g_activeTab);
            UpdateWindowTitle();
        }
        tab.needsSnapshot = true;
        tab.lastEditTick = GetTickCount64();
        if (tab.lastAutoSaveTick == 0) tab.lastAutoSaveTick = tab.lastEditTick;
    }
}

void CopyColumnSelection() {
    if (!g_colSel.active) return;
    auto lines = SplitEditorLines(GetEditorText());
    int l0 = std::clamp(std::min(g_colSel.anchorLine, g_colSel.caretLine), 0, (int)lines.size() - 1);
    int l1 = std::clamp(std::max(g_colSel.anchorLine, g_colSel.caretLine), 0, (int)lines.size() - 1);
    int c0 = std::min(g_colSel.anchorCol, g_colSel.caretCol);
    int c1 = std::max(g_colSel.anchorCol, g_colSel.caretCol);
    std::wstring clip;
    for (int i = l0; i <= l1; ++i) {
        if (i > l0) clip += L"\r\n";
        if (c0 < c1 && (int)lines[i].size() > c0) {
            clip += lines[i].substr(c0, std::min(c1, (int)lines[i].size()) - c0);
        }
    }
    if (OpenClipboard(g_hMain)) {
        EmptyClipboard();
        SIZE_T bytes = (clip.size() + 1) * sizeof(wchar_t);
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (hMem) {
            memcpy(GlobalLock(hMem), clip.c_str(), bytes);
            GlobalUnlock(hMem);
            SetClipboardData(CF_UNICODETEXT, hMem);
        }
        CloseClipboard();
    }
}


void DrawColumnCaretBars(HWND hwnd) {
    if (!g_colSel.active) return;
    HDC hdc = GetDC(hwnd);
    if (!hdc) return;

    RECT rcClip{};
    SendMessageW(hwnd, EM_GETRECT, 0, (LPARAM)&rcClip);
    if (rcClip.right <= rcClip.left || rcClip.bottom <= rcClip.top) {
        GetClientRect(hwnd, &rcClip);
    }
    SaveDC(hdc);
    IntersectClipRect(hdc, rcClip.left, rcClip.top, rcClip.right, rcClip.bottom);

    int dpiY = GetDeviceCaps(hdc, LOGPIXELSY);
    int caretH = std::max(14, MulDiv(12 * g_zoomPct, dpiY, 7200) + 3);
    int charW = std::max(7, MulDiv(6 * g_zoomPct, dpiY, 7200));

    bool hasFocus = (GetFocus() == hwnd);
    int yAdjust = 0;
    POINT nativePt{};
    if (hasFocus && GetCaretPos(&nativePt)) {
        LRESULT cLineStart = SendMessageW(hwnd, EM_LINEINDEX, g_colSel.caretLine, 0);
        if (cLineStart >= 0) {
            LRESULT cLineLen = SendMessageW(hwnd, EM_LINELENGTH, cLineStart, 0);
            LRESULT cCharIdx = cLineStart + std::min(g_colSel.caretCol, (int)cLineLen);
            POINTL cPt{};
            SendMessageW(hwnd, EM_POSFROMCHAR, (WPARAM)&cPt, cCharIdx);
            yAdjust = nativePt.y - cPt.y;
        }
    }

    int l0 = std::min(g_colSel.anchorLine, g_colSel.caretLine);
    int l1 = std::max(g_colSel.anchorLine, g_colSel.caretLine);
    HBRUSH hCaret = CreateSolidBrush(RGB(20, 20, 20));

    for (int line = l0; line <= l1; ++line) {
        LRESULT lineStart = SendMessageW(hwnd, EM_LINEINDEX, line, 0);
        if (lineStart < 0) continue;
        LRESULT lineLen = SendMessageW(hwnd, EM_LINELENGTH, lineStart, 0);
        int targetCol = g_colSel.caretCol;

        if (hasFocus && line == g_colSel.caretLine && targetCol <= (int)lineLen) {
            continue; // Native RichEdit blinking caret is already rendered here
        }

        POINTL pt{};
        if (targetCol <= (int)lineLen) {
            SendMessageW(hwnd, EM_POSFROMCHAR, (WPARAM)&pt, lineStart + targetCol);
        } else {
            SendMessageW(hwnd, EM_POSFROMCHAR, (WPARAM)&pt, lineStart + lineLen);
            pt.x += (targetCol - (int)lineLen) * charW;
        }

        int topY = pt.y + yAdjust;
        if (topY + caretH >= rcClip.top && topY <= rcClip.bottom) {
            RECT rBar{ pt.x, topY, pt.x + 1, topY + caretH };
            FillRect(hdc, &rBar, hCaret);
        }
    }

    DeleteObject(hCaret);
    RestoreDC(hdc, -1);
    ReleaseDC(hwnd, hdc);
}

LRESULT CALLBACK EditorSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR) {
    switch (msg) {
    case WM_SYSKEYDOWN:
    case WM_KEYDOWN: {
        bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
        bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        if (alt && shift) {
            if (wParam == VK_UP || wParam == VK_NUMPAD8) { StepColumnSelection(-1, 0); return 0; }
            if (wParam == VK_DOWN || wParam == VK_NUMPAD2) { StepColumnSelection(1, 0); return 0; }
            if (wParam == VK_LEFT || wParam == VK_NUMPAD4) { StepColumnSelection(0, -1); return 0; }
            if (wParam == VK_RIGHT || wParam == VK_NUMPAD6) { StepColumnSelection(0, 1); return 0; }
        }
        if (g_colSel.active) {
            if (wParam == VK_ESCAPE) { ClearColumnSelection(); return 0; }
            if (wParam == VK_BACK) { ApplyColumnEdit(L"", true, false); return 0; }
            if (wParam == VK_DELETE) { ApplyColumnEdit(L"", false, true); return 0; }
            if (!alt && (wParam == VK_UP || wParam == VK_DOWN || wParam == VK_LEFT || wParam == VK_RIGHT ||
                         wParam == VK_HOME || wParam == VK_END || wParam == VK_PRIOR || wParam == VK_NEXT)) {
                ClearColumnSelection();
            }
        }
        break;
    }
    case WM_SYSCHAR:
        if ((GetKeyState(VK_MENU) & 0x8000) != 0 && (GetKeyState(VK_SHIFT) & 0x8000) != 0) {
            return 0; // Suppress menu ding when Alt+Shift+Arrow is used
        }
        break;
    case WM_CHAR:
        if (!g_colSel.active && wParam == L'\r') {
            LRESULT r = DefSubclassProc(hwnd, msg, wParam, lParam);
            CHARFORMAT2W cfDef{};
            cfDef.cbSize = sizeof(cfDef);
            cfDef.dwMask = CFM_BOLD | CFM_SIZE | CFM_COLOR;
            SendMessageW(hwnd, EM_GETCHARFORMAT, SCF_DEFAULT, (LPARAM)&cfDef);
            cfDef.dwMask = CFM_BOLD | CFM_SIZE | CFM_COLOR;
            cfDef.dwEffects &= ~(CFE_BOLD | CFE_AUTOCOLOR);
            cfDef.crTextColor = RGB(68, 72, 78);
            if (cfDef.yHeight <= 0) cfDef.yHeight = 240;
            SendMessageW(hwnd, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cfDef);
            return r;
        }
        if (g_colSel.active) {
            if (wParam == 0x03) { // Ctrl+C
                CopyColumnSelection();
                return 0;
            }
            if (wParam >= 32) {
                std::wstring s(1, (wchar_t)wParam);
                ApplyColumnEdit(s, false, false);
                return 0;
            }
        }
        break;
    case WM_LBUTTONDOWN:
        if (g_colSel.active) ClearColumnSelection();
        break;
    case WM_VSCROLL:
    case WM_HSCROLL:
    case WM_MOUSEWHEEL: {
        LRESULT r = DefSubclassProc(hwnd, msg, wParam, lParam);
        if (g_colSel.active) InvalidateRect(hwnd, nullptr, FALSE);
        return r;
    }
    case WM_PAINT: {
        LRESULT r = DefSubclassProc(hwnd, msg, wParam, lParam);
        if (g_colSel.active) DrawColumnCaretBars(hwnd);
        return r;
    }
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}



bool ContainsInsensitive(const std::wstring& haystack, const std::wstring& needle) {
    if (needle.empty()) return true;
    auto toLower = [](wchar_t c) { return (wchar_t)towlower(c); };
    std::wstring h = haystack, n = needle;
    std::transform(h.begin(), h.end(), h.begin(), toLower);
    std::transform(n.begin(), n.end(), n.begin(), toLower);
    return h.find(n) != std::wstring::npos;
}

bool FileMatchesSearch(const fs::path& p, const std::wstring& query) {
    if (query.empty()) return true;
    if (ContainsInsensitive(p.filename().wstring(), query)) return true;
    std::wstring content;
    if (!ReadFileUtf8OrAnsi(p, content)) return false;
    return ContainsInsensitive(content, query);
}

void InitTreeIcons() {
    SHFILEINFOW sfi{};
    HIMAGELIST hSysImg = (HIMAGELIST)SHGetFileInfoW(
        L"C:\\", FILE_ATTRIBUTE_DIRECTORY, &sfi, sizeof(sfi),
        SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES);
    g_folderIconIdx = sfi.iIcon;
    SHGetFileInfoW(
        L"note.txt", FILE_ATTRIBUTE_NORMAL, &sfi, sizeof(sfi),
        SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES);
    g_fileIconIdx = sfi.iIcon;
    if (hSysImg && g_hTree) {
        TreeView_SetImageList(g_hTree, hSysImg, TVSIL_NORMAL);
    }
}

bool PopulateTreeDir(HTREEITEM hParent, const fs::path& dir) {
    std::error_code ec;
    std::vector<fs::directory_entry> dirs, files;
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (entry.is_directory(ec)) {
            auto fn = entry.path().filename();
            if (fn != L".npp_history" && fn != L".vault_meta") dirs.push_back(entry);
        } else if (entry.is_regular_file(ec)) {
            files.push_back(entry);
        }
    }
    auto byName = [](const fs::directory_entry& a, const fs::directory_entry& b) {
        return _wcsicmp(a.path().filename().c_str(), b.path().filename().c_str()) < 0;
    };
    std::sort(dirs.begin(), dirs.end(), byName);
    std::sort(files.begin(), files.end(), byName);

    bool anyAdded = false;
    for (const auto& d : dirs) {
        std::wstring name = d.path().filename().wstring();
        TVINSERTSTRUCTW tvis{};
        tvis.hParent = hParent;
        tvis.hInsertAfter = TVI_LAST;
        tvis.item.mask = TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
        tvis.item.pszText = name.data();
        tvis.item.iImage = g_folderIconIdx;
        tvis.item.iSelectedImage = g_folderIconIdx;
        HTREEITEM hItem = TreeView_InsertItem(g_hTree, &tvis);
        g_treePaths[hItem] = d.path();
        bool childHasMatch = PopulateTreeDir(hItem, d.path());
        if (!g_searchQuery.empty() && !childHasMatch && !ContainsInsensitive(name, g_searchQuery)) {
            g_treePaths.erase(hItem);
            TreeView_DeleteItem(g_hTree, hItem);
        } else {
            anyAdded = true;
            if (!g_searchQuery.empty()) TreeView_Expand(g_hTree, hItem, TVE_EXPAND);
        }
    }
    for (const auto& f : files) {
        if (!FileMatchesSearch(f.path(), g_searchQuery)) continue;
        std::wstring name = f.path().filename().wstring();
        TVINSERTSTRUCTW tvis{};
        tvis.hParent = hParent;
        tvis.hInsertAfter = TVI_LAST;
        tvis.item.mask = TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
        tvis.item.pszText = name.data();
        tvis.item.iImage = g_fileIconIdx;
        tvis.item.iSelectedImage = g_fileIconIdx;
        HTREEITEM hItem = TreeView_InsertItem(g_hTree, &tvis);
        g_treePaths[hItem] = f.path();
        anyAdded = true;
    }
    return anyAdded;
}

void RefreshVaultTree(const fs::path& selectPath) {
    if (!g_hTree) return;
    bool searchHadFocus = (GetFocus() == g_hSearchBox);
    bool prevSync = g_syncingTree;
    g_syncingTree = true;
    SendMessageW(g_hTree, WM_SETREDRAW, FALSE, 0);
    TreeView_DeleteAllItems(g_hTree);
    g_treePaths.clear();

    std::error_code ec;
    fs::create_directories(g_vaultRoot, ec);


    PopulateTreeDir(TVI_ROOT, g_vaultRoot);

    // Expand top-level folders by default
    HTREEITEM hRoot = TreeView_GetRoot(g_hTree);
    while (hRoot) {
        TreeView_Expand(g_hTree, hRoot, TVE_EXPAND);
        hRoot = TreeView_GetNextSibling(g_hTree, hRoot);
    }

    HTREEITEM toSelect = nullptr;
    if (!selectPath.empty()) {
        for (const auto& [hItem, p] : g_treePaths) {
            if (_wcsicmp(p.c_str(), selectPath.c_str()) == 0) {
                toSelect = hItem;
                break;
            }
        }
    }
    SendMessageW(g_hTree, WM_SETREDRAW, TRUE, 0);
    if (toSelect) {
        TreeView_EnsureVisible(g_hTree, toSelect);
        TreeView_SelectItem(g_hTree, toSelect);
    }
    g_syncingTree = prevSync;
    InvalidateRect(g_hTree, nullptr, TRUE);
    if (searchHadFocus && g_hSearchBox) {
        SetFocus(g_hSearchBox);
    }
}

fs::path GetTargetFolderForCreation(HTREEITEM hItem = nullptr) {
    if (!hItem) hItem = TreeView_GetSelection(g_hTree);
    if (hItem) {
        auto it = g_treePaths.find(hItem);
        if (it != g_treePaths.end()) {
            std::error_code ec;
            if (fs::is_directory(it->second, ec)) return it->second;
            return it->second.parent_path();
        }
    }
    return g_vaultRoot;
}

void CreateNewVaultItem(bool isFolder, HTREEITEM hBaseItem = nullptr) {
    fs::path parentDir = GetTargetFolderForCreation(hBaseItem);
    std::error_code ec;
    fs::create_directories(parentDir, ec);

    fs::path newPath;
    for (int i = 1; i < 1000; ++i) {
        std::wstring candidate = isFolder
            ? (i == 1 ? L"新建文件夹" : L"新建文件夹 " + std::to_wstring(i))
            : (i == 1 ? L"新建笔记.txt" : L"新建笔记 " + std::to_wstring(i) + L".txt");
        fs::path p = parentDir / candidate;
        if (!fs::exists(p, ec)) {
            newPath = p;
            break;
        }
    }
    if (newPath.empty()) return;

    if (isFolder) {
        fs::create_directory(newPath, ec);
    } else {
        WriteFileUtf8(newPath, L"");
        OpenFileFromPath(newPath.wstring());
    }

    RefreshVaultTree(newPath);
    HTREEITEM hSel = TreeView_GetSelection(g_hTree);
    if (hSel) {
        SetFocus(g_hTree);
        TreeView_EditLabel(g_hTree, hSel);
    }
}

void ChooseVaultRootFolder() {
    BROWSEINFOW bi{};
    bi.hwndOwner = g_hMain;
    bi.lpszTitle = L"选择工作区/笔记根目录";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (pidl) {
        wchar_t path[MAX_PATH]{};
        if (SHGetPathFromIDListW(pidl, path)) {
            g_vaultRoot = path;
            RefreshVaultTree();
        }
        CoTaskMemFree(pidl);
    }
}


void ToggleSelectionBold() {
    if (!g_hEditor) return;
    CHARRANGE cr{};
    SendMessageW(g_hEditor, EM_EXGETSEL, 0, (LPARAM)&cr);
    if (cr.cpMin == cr.cpMax) {
        if (g_hStatus) SendMessageW(g_hStatus, SB_SETTEXTW, 0, (LPARAM)L" 请先鼠标或键盘选中要加粗的文字（未选中内容不会被修改）");
        SetFocus(g_hEditor);
        return;
    }
    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_BOLD;
    SendMessageW(g_hEditor, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    bool isBold = (cf.dwEffects & CFE_BOLD) != 0;
    cf.dwMask = CFM_BOLD | CFM_COLOR;
    cf.dwEffects = isBold ? 0 : CFE_BOLD;
    cf.crTextColor = isBold ? RGB(68, 72, 78) : RGB(0, 0, 0);
    SendMessageW(g_hEditor, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    SetFocus(g_hEditor);
}

void SetSelectionFontSizePt(int pt) {
    if (!g_hEditor) return;
    CHARRANGE cr{};
    SendMessageW(g_hEditor, EM_EXGETSEL, 0, (LPARAM)&cr);
    if (cr.cpMin == cr.cpMax) {
        if (g_hStatus) SendMessageW(g_hStatus, SB_SETTEXTW, 0, (LPARAM)L" 请先选中要调整字号的文字（整体缩放请用右侧 放大+/缩小- 或 Ctrl+滚轮）");
        SetFocus(g_hEditor);
        return;
    }
    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_SIZE;
    cf.yHeight = std::clamp(pt, 7, 72) * 20;
    SendMessageW(g_hEditor, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    SetFocus(g_hEditor);
}

void AdjustSelectionFontSize(int deltaPt) {
    if (!g_hEditor) return;
    CHARRANGE cr{};
    SendMessageW(g_hEditor, EM_EXGETSEL, 0, (LPARAM)&cr);
    if (cr.cpMin == cr.cpMax) {
        if (g_hStatus) SendMessageW(g_hStatus, SB_SETTEXTW, 0, (LPARAM)L" 请先选中要调整字号的文字（整体缩放请用右侧 放大+/缩小- 或 Ctrl+滚轮）");
        SetFocus(g_hEditor);
        return;
    }
    CHARFORMAT2W cf{};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_SIZE;
    SendMessageW(g_hEditor, EM_GETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    LONG curTwips = (cf.yHeight > 0) ? cf.yHeight : 240; // default 12pt = 240 twips
    LONG nextTwips = std::clamp<LONG>(curTwips + deltaPt * 20, 140, 1440); // 7pt ~ 72pt
    cf.dwMask = CFM_SIZE;
    cf.yHeight = nextTwips;
    SendMessageW(g_hEditor, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    SetFocus(g_hEditor);
}


void SetEditorLineSpacing(int ruleVal20) {
    if (!g_hEditor) return;
    PARAFORMAT2 pf{};
    pf.cbSize = sizeof(pf);
    pf.dwMask = PFM_LINESPACING;
    pf.bLineSpacingRule = 5;
    pf.dyLineSpacing = ruleVal20;
    SendMessageW(g_hEditor, EM_SETPARAFORMAT, 0, (LPARAM)&pf);
    SetFocus(g_hEditor);
}

void ApplyEditorZoom(int newPct) {
    if (!g_hEditor) return;
    g_zoomPct = std::clamp(newPct, 50, 300);
    SendMessageW(g_hEditor, EM_SETZOOM, (WPARAM)g_zoomPct, 100);
    UpdateStatusBar();
}


LRESULT CALLBACK SearchBoxSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR) {
    if (msg == WM_KEYDOWN && (GetKeyState(VK_CONTROL) & 0x8000) != 0) {
        switch (wParam) {
        case 'A': SendMessageW(hwnd, EM_SETSEL, 0, -1); return 0;
        case 'X': SendMessageW(hwnd, WM_CUT, 0, 0); return 0;
        case 'C': SendMessageW(hwnd, WM_COPY, 0, 0); return 0;
        case 'V': SendMessageW(hwnd, WM_PASTE, 0, 0); return 0;
        case 'Z': SendMessageW(hwnd, EM_UNDO, 0, 0); return 0;
        }
    } else if (msg == WM_KEYDOWN && wParam == VK_ESCAPE) {
        SetWindowTextW(hwnd, L"");
        return 0;
    } else if (msg == WM_CHAR && (wParam == 0x01 || wParam == 0x18 || wParam == 0x03 || wParam == 0x16 || wParam == 0x1A)) {
        return 0; // suppress beep from Ctrl+A/X/C/V/Z
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}


fs::path LocalKeyCachePath() {
    PWSTR appData = nullptr;
    fs::path dir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &appData)) && appData) {
        dir = fs::path(appData) / L"无限本" / L"local_keys";
        CoTaskMemFree(appData);
    } else {
        dir = g_dataDir;
    }
    std::wstring repoId = HistoryEngine::Sha256Hex(HistoryEngine::ToUtf8(g_vaultRoot.wstring())).substr(0, 16);
    return dir / (repoId + L".dpapi");
}

bool VerifyLockWithPassphrase(const fs::path& lockPath, const std::string& passUtf8) {
    std::ifstream ifs(lockPath, std::ios::binary);
    if (!ifs) return false;
    std::string raw((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    std::string plain;
    return CryptoEngine::DecryptAesGcm(raw, passUtf8, plain) && plain == "WUXIANBEN_LOCK_OK";
}

bool WriteVaultLock(const fs::path& lockPath, const std::string& passUtf8) {
    std::string blob;
    if (!CryptoEngine::EncryptAesGcm("WUXIANBEN_LOCK_OK", passUtf8, blob)) return false;
    return HistoryEngine::AtomicWriteBytes(lockPath, blob);
}

void SaveLocalKeyCache(const std::string& passUtf8) {
    HistoryEngine::AtomicWriteBytes(LocalKeyCachePath(), HistoryEngine::EncryptDpapi(passUtf8));
}

bool TryLoadLocalKeyCache(const fs::path& lockPath, std::string& outPassUtf8) {
    std::ifstream ifs(LocalKeyCachePath(), std::ios::binary);
    if (!ifs) return false;
    std::string raw((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    std::string p = HistoryEngine::DecryptDpapiOrPlain(raw);
    if (!p.empty() && VerifyLockWithPassphrase(lockPath, p)) {
        outPassUtf8 = p;
        return true;
    }
    return false;
}

struct KeyDlgState {
    bool isSetup = false;
    bool accepted = false;
    bool rememberLocal = true;
    HWND hEdit = nullptr;
    HWND hChk = nullptr;
    std::wstring passphrase;
};

LRESULT CALLBACK KeyDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<KeyDlgState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
    case WM_CREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        st = reinterpret_cast<KeyDlgState*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);

        const wchar_t* desc = st->isSetup
            ? L"设置仓库同步密钥（设置后所有笔记与历史将用 AES-256 加密，换电脑同步需输入此密钥）："
            : L"检测到加密仓库，请输入同步密钥以解锁当前笔记与历史版本：";
        HWND hLbl = CreateWindowExW(0, L"STATIC", desc, WS_CHILD | WS_VISIBLE,
                                    16, 14, 388, 36, hwnd, nullptr, g_hInst, nullptr);
        st->hEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_PASSWORD | ES_AUTOHSCROLL,
                                    16, 54, 388, 26, hwnd, (HMENU)101, g_hInst, nullptr);
        st->hChk = CreateWindowExW(0, L"BUTTON", L"在本机记住密钥（下次免输入，换电脑同步仍需输入）",
                                   WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                   16, 88, 388, 22, hwnd, (HMENU)102, g_hInst, nullptr);
        SendMessageW(st->hChk, BM_SETCHECK, BST_CHECKED, 0);

        HWND hOk = CreateWindowExW(0, L"BUTTON", L"确定", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
                                   230, 122, 82, 28, hwnd, (HMENU)IDOK, g_hInst, nullptr);
        HWND hCancel = CreateWindowExW(0, L"BUTTON", L"取消", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                       322, 122, 82, 28, hwnd, (HMENU)IDCANCEL, g_hInst, nullptr);
        SendMessageW(hLbl, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(st->hEdit, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(st->hChk, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(hOk, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(hCancel, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SetFocus(st->hEdit);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK && st) {
            int len = GetWindowTextLengthW(st->hEdit);
            std::wstring buf(len + 1, L'\0');
            int n = GetWindowTextW(st->hEdit, buf.data(), len + 1);
            buf.resize(n);
            if (buf.empty()) {
                MessageBoxW(hwnd, L"密钥不能为空。", L"无限本", MB_ICONWARNING);
                SetFocus(st->hEdit);
                return 0;
            }
            st->passphrase = buf;
            st->rememberLocal = (SendMessageW(st->hChk, BM_GETCHECK, 0, 0) == BST_CHECKED);
            st->accepted = true;
            DestroyWindow(hwnd);
            return 0;
        }
        if (LOWORD(wParam) == IDCANCEL && st) {
            st->accepted = false;
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_CLOSE:
        if (st) st->accepted = false;
        DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool PromptVaultKeyDialog(HWND parent, bool isSetup, std::string& outPassUtf8, bool& outRemember) {
    static bool reg = false;
    if (!reg) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = KeyDlgProc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = L"WuxianbenKeyDlg";
        RegisterClassExW(&wc);
        reg = true;
    }
    KeyDlgState st;
    st.isSetup = isSetup;
    if (parent) {
        KillTimer(parent, TIMER_AUTOSAVE);
        EnableWindow(parent, FALSE);
    }

    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int dw = 436, dh = 196;
    HWND hDlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"WuxianbenKeyDlg",
                                isSetup ? L"设置仓库同步密钥" : L"解锁加密仓库",
                                WS_POPUP | WS_CAPTION | WS_SYSMENU,
                                (sw - dw) / 2, (sh - dh) / 2, dw, dh,
                                parent, nullptr, g_hInst, &st);
    ShowWindow(hDlg, SW_SHOW);
    UpdateWindow(hDlg);

    MSG msg;
    BOOL gm = 0;
    while (IsWindow(hDlg) && (gm = GetMessageW(&msg, nullptr, 0, 0)) > 0) {
        if (!IsDialogMessageW(hDlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (gm == 0) PostQuitMessage((int)msg.wParam);
    if (parent) {
        EnableWindow(parent, TRUE);
        SetForegroundWindow(parent);
        SetTimer(parent, TIMER_AUTOSAVE, 1000, nullptr);
    }
    if (!st.accepted) return false;
    outPassUtf8 = HistoryEngine::ToUtf8(st.passphrase);
    outRemember = st.rememberLocal;
    return true;
}

void ReEncryptAllRepoData(const std::string& oldPassUtf8, const std::string& newPassUtf8) {
    std::error_code ec;
    // 1. Collect note paths first, then re-encrypt safely
    std::vector<fs::path> noteFiles;
    if (fs::exists(g_vaultRoot, ec)) {
        for (auto it = fs::recursive_directory_iterator(g_vaultRoot, ec); it != fs::recursive_directory_iterator(); ++it) {
            if (it->is_directory(ec)) {
                auto fn = it->path().filename();
                if (fn == L".vault_meta" || fn == L".npp_history") it.disable_recursion_pending();
                continue;
            }
            if (it->is_regular_file(ec)) noteFiles.push_back(it->path());
        }
    }
    for (const auto& nf : noteFiles) {
        std::ifstream ifs(nf, std::ios::binary);
        if (!ifs) continue;
        std::string raw((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        ifs.close();
        std::string plain = raw;
        if (CryptoEngine::IsAesEncrypted(raw)) {
            if (!CryptoEngine::DecryptAesGcm(raw, oldPassUtf8, plain)) continue;
        }
        std::string newBlob;
        if (CryptoEngine::EncryptAesGcm(plain, newPassUtf8, newBlob)) {
            HistoryEngine::AtomicWriteBytes(nf, newBlob);
        }
    }
    // 2. Collect .vsnap paths first, then re-encrypt safely
    std::vector<fs::path> snapFiles;
    fs::path histRoot = g_dataDir / L"history";
    if (fs::exists(histRoot, ec)) {
        for (auto it = fs::recursive_directory_iterator(histRoot, ec); it != fs::recursive_directory_iterator(); ++it) {
            if (it->is_regular_file(ec) && it->path().extension() == L".vsnap") {
                snapFiles.push_back(it->path());
            }
        }
    }
    for (const auto& sf : snapFiles) {
        HistoryEngine::SetPassphraseUtf8(oldPassUtf8);
        std::wstring content = HistoryEngine::LoadSnapshot(sf);
        HistoryEngine::SetPassphraseUtf8(newPassUtf8);
        std::string newBlob = HistoryEngine::EncryptForVault(HistoryEngine::ToUtf8(content));
        HistoryEngine::AtomicWriteBytes(sf, newBlob);
    }
    HistoryEngine::SetPassphraseUtf8(newPassUtf8);
}

void ConfigureVaultKeyInteractive() {
    fs::path lockPath = g_dataDir / L"vault.lock";
    std::string oldPass = HistoryEngine::GetPassphraseUtf8();
    std::string newPass;
    bool remember = true;
    if (!PromptVaultKeyDialog(g_hMain, true, newPass, remember)) return;

    WriteVaultLock(lockPath, newPass);
    ReEncryptAllRepoData(oldPass, newPass);
    if (remember) {
        SaveLocalKeyCache(newPass);
    } else {
        std::error_code ec;
        fs::remove(LocalKeyCachePath(), ec);
    }
    SaveCurrentSession();
    MessageBoxW(g_hMain, L"仓库密钥已启用并完成全量加密！\n其他电脑同步该目录后，打开时输入此密钥即可解密。", L"无限本", MB_ICONINFORMATION);
}

void BuildMainMenu(HWND hwnd) {
    HMENU hMenu = CreateMenu();

    HMENU hFile = CreatePopupMenu();
    AppendMenuW(hFile, MF_STRING, IDM_FILE_NEW, L"新建标签页 (&N)\tCtrl+N");
    AppendMenuW(hFile, MF_STRING, IDM_FILE_OPEN, L"打开文件 (&O)...\tCtrl+O");
    AppendMenuW(hFile, MF_STRING, IDM_FILE_SAVE, L"保存 (&S)\tCtrl+S");
    AppendMenuW(hFile, MF_STRING, IDM_FILE_SAVEAS, L"另存为 (&A)...\tCtrl+Shift+S");
    AppendMenuW(hFile, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hFile, MF_STRING, IDM_FILE_VAULT_KEY, L"设置 / 更换仓库密钥 (&K)...");
    AppendMenuW(hFile, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hFile, MF_STRING, IDM_FILE_CLOSE, L"关闭当前标签页 (&W)\tCtrl+W");
    AppendMenuW(hFile, MF_STRING, IDM_FILE_EXIT, L"退出 (&X)\tAlt+F4");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hFile, L"文件(&F)");

    HMENU hEdit = CreatePopupMenu();
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_UNDO, L"撤销\tCtrl+Z");
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_REDO, L"重做\tCtrl+Y");
    AppendMenuW(hEdit, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_CUT, L"剪切\tCtrl+X");
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_COPY, L"复制\tCtrl+C");
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_PASTE, L"粘贴\tCtrl+V");
    AppendMenuW(hEdit, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hEdit, MF_STRING, IDM_EDIT_SELECTALL, L"全选\tCtrl+A");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hEdit, L"编辑(&E)");

    HMENU hFmt = CreatePopupMenu();
    AppendMenuW(hFmt, MF_STRING, IDM_FMT_BOLD, L"粗体 / 取消粗体\tCtrl+B");
    AppendMenuW(hFmt, MF_STRING, IDM_FMT_SIZE_UP, L"增大选中字号\tCtrl+Shift+>");
    AppendMenuW(hFmt, MF_STRING, IDM_FMT_SIZE_DOWN, L"减小选中字号\tCtrl+Shift+<");
    AppendMenuW(hFmt, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hFmt, MF_STRING, IDM_VIEW_ZOOM_IN, L"放大编辑区字体\tCtrl+=");
    AppendMenuW(hFmt, MF_STRING, IDM_VIEW_ZOOM_OUT, L"缩小编辑区字体\tCtrl+-");
    AppendMenuW(hFmt, MF_STRING, IDM_VIEW_ZOOM_RESET, L"恢复默认字体大小\tCtrl+0");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hFmt, L"格式(&O)");

    HMENU hSearch = CreatePopupMenu();
    AppendMenuW(hSearch, MF_STRING, IDM_SEARCH_FIND, L"查找...\tCtrl+F");
    AppendMenuW(hSearch, MF_STRING, IDM_SEARCH_NEXT, L"查找下一个\tF3");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hSearch, L"搜索(&S)");

    HMENU hView = CreatePopupMenu();
    AppendMenuW(hView, MF_STRING, IDM_VIEW_SIDEBAR, L"左侧目录管理栏\tCtrl+\\");
    AppendMenuW(hView, MF_STRING, IDM_VIEW_HISTORY, L"历史版本时间轴面板\tCtrl+H");
    AppendMenuW(hView, MF_STRING, IDM_VIEW_WRAP, L"自动换行");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hView, L"视图(&V)");

    HMENU hHist = CreatePopupMenu();
    AppendMenuW(hHist, MF_STRING, IDM_HIST_SNAPSHOT, L"立即生成历史快照\tF2");
    AppendMenuW(hHist, MF_STRING, IDM_VIEW_HISTORY, L"展开 / 收起历史面板\tCtrl+H");
    AppendMenuW(hHist, MF_STRING, IDC_BTN_RESTORE, L"恢复当前选中版本");
    AppendMenuW(hMenu, MF_POPUP, (UINT_PTR)hHist, L"历史记录(&H)");

    SetMenu(hwnd, hMenu);
    CheckMenuItem(hMenu, IDM_VIEW_SIDEBAR, MF_BYCOMMAND | (g_showSidebar ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(hMenu, IDM_VIEW_HISTORY, MF_BYCOMMAND | (g_showHistory ? MF_CHECKED : MF_UNCHECKED));
}

LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == g_findMsg && g_findMsg != 0) {
        auto* pfr = reinterpret_cast<LPFINDREPLACEW>(lParam);
        if (pfr->Flags & FR_DIALOGTERM) {
            g_hFindDlg = nullptr;
        } else if (pfr->Flags & FR_FINDNEXT) {
            DoFindText((pfr->Flags & FR_DOWN) != 0);
        }
        return 0;
    }

    switch (msg) {
    case WM_CREATE: {
        g_hMain = hwnd;
        g_hUiFont = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
        g_hCodeFont = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");

        // g_vaultRoot initialized in wWinMain
        g_hSearchBox = CreateWindowExW(0, L"EDIT", L"",
                                       WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                                       0, 0, 200, 24, hwnd, (HMENU)IDC_SEARCH_BOX, g_hInst, nullptr);
        SendMessageW(g_hSearchBox, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(g_hSearchBox, EM_SETCUEBANNER, TRUE, (LPARAM)L"搜索笔记名称或内容...");
        SetWindowSubclass(g_hSearchBox, SearchBoxSubclassProc, 2, 0);

        g_hBtnNewNote = CreateWindowExW(0, L"BUTTON", L"+文本", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
                                        0, 0, 50, 26, hwnd, (HMENU)IDC_BTN_NEW_NOTE, g_hInst, nullptr);
        g_hBtnNewFolder = CreateWindowExW(0, L"BUTTON", L"+目录", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
                                          0, 0, 50, 26, hwnd, (HMENU)IDC_BTN_NEW_FOLDER, g_hInst, nullptr);
        g_hBtnOpenVault = CreateWindowExW(0, L"BUTTON", L"打开", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
                                          0, 0, 50, 26, hwnd, (HMENU)IDC_BTN_OPEN_VAULT, g_hInst, nullptr);
        g_hBtnRefreshTree = CreateWindowExW(0, L"BUTTON", L"刷新", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
                                            0, 0, 50, 26, hwnd, (HMENU)IDC_BTN_REFRESH_TREE, g_hInst, nullptr);
        SendMessageW(g_hBtnNewNote, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(g_hBtnNewFolder, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(g_hBtnOpenVault, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(g_hBtnRefreshTree, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);

        g_hTree = CreateWindowExW(0, WC_TREEVIEWW, L"",
                                  WS_CHILD | WS_VISIBLE | TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT | TVS_SHOWSELALWAYS | TVS_EDITLABELS,
                                  0, 0, 200, 400, hwnd, (HMENU)IDC_TREE_VAULT, g_hInst, nullptr);
        SendMessageW(g_hTree, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        InitTreeIcons();
        TreeView_SetBkColor(g_hTree, RGB(243, 243, 243));
        TreeView_SetTextColor(g_hTree, RGB(36, 36, 36));
        RefreshVaultTree();

        g_hTab = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | TCS_TABS | TCS_FOCUSNEVER,
                                 0, 0, 100, 30, hwnd, (HMENU)IDC_TAB, g_hInst, nullptr);
        SendMessageW(g_hTab, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);

        DWORD edStyle = WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_NOHIDESEL;
        g_hEditor = CreateWindowExW(0, MSFTEDIT_CLASS, L"", edStyle,
                                    0, 30, 400, 300, hwnd, (HMENU)IDC_EDITOR, g_hInst, nullptr);
        g_hBtnBold = CreateWindowExW(0, L"BUTTON", L"B 加粗", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
                                     0, 0, 64, 26, hwnd, (HMENU)IDC_BTN_FMT_BOLD, g_hInst, nullptr);
        g_hBtnSizeUp = CreateWindowExW(0, L"BUTTON", L"A+", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
                                       0, 0, 44, 26, hwnd, (HMENU)IDC_BTN_FMT_SIZE_UP, g_hInst, nullptr);
        g_hBtnSizeDown = CreateWindowExW(0, L"BUTTON", L"A-", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
                                         0, 0, 44, 26, hwnd, (HMENU)IDC_BTN_FMT_SIZE_DOWN, g_hInst, nullptr);
        g_hComboFontSize = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                           0, 0, 68, 220, hwnd, (HMENU)IDC_COMBO_FONTSIZE, g_hInst, nullptr);
        g_hBtnZoomIn = CreateWindowExW(0, L"BUTTON", L"放大+", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
                                       0, 0, 58, 26, hwnd, (HMENU)IDC_BTN_ZOOM_IN, g_hInst, nullptr);
        g_hBtnZoomOut = CreateWindowExW(0, L"BUTTON", L"缩小-", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
                                        0, 0, 58, 26, hwnd, (HMENU)IDC_BTN_ZOOM_OUT, g_hInst, nullptr);
        g_hBtnZoomReset = CreateWindowExW(0, L"BUTTON", L"100%", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
                                          0, 0, 50, 26, hwnd, (HMENU)IDC_BTN_ZOOM_RESET, g_hInst, nullptr);
        g_hBtnVaultKey = CreateWindowExW(0, L"BUTTON", L"密钥", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
                                         0, 0, 52, 26, hwnd, (HMENU)IDC_BTN_VAULT_KEY, g_hInst, nullptr);
        SendMessageW(g_hBtnVaultKey, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        g_hBtnToggleHist = CreateWindowExW(0, L"BUTTON", L"历史记录", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                           0, 0, 96, 26, hwnd, (HMENU)IDC_BTN_TOGGLE_HIST, g_hInst, nullptr);
        SendMessageW(g_hBtnBold, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(g_hBtnSizeUp, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(g_hBtnSizeDown, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(g_hComboFontSize, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(g_hBtnZoomIn, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(g_hBtnZoomOut, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(g_hBtnZoomReset, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);

        const wchar_t* sizes[] = {L"9 pt", L"10 pt", L"11 pt", L"12 pt", L"14 pt", L"16 pt", L"18 pt", L"20 pt", L"24 pt", L"28 pt", L"36 pt"};
        for (const auto* sz : sizes) SendMessageW(g_hComboFontSize, CB_ADDSTRING, 0, (LPARAM)sz);
        SendMessageW(g_hComboFontSize, CB_SETCURSEL, 3, 0); // 12 pt

        g_hComboLineSpace = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                            0, 0, 74, 220, hwnd, (HMENU)IDC_COMBO_LINESPACE, g_hInst, nullptr);
        SendMessageW(g_hComboLineSpace, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        const wchar_t* lsItems[] = {L"行距 1.0", L"行距 1.15", L"行距 1.3", L"行距 1.5", L"行距 2.0"};
        for (const auto* ls : lsItems) SendMessageW(g_hComboLineSpace, CB_ADDSTRING, 0, (LPARAM)ls);
        SendMessageW(g_hComboLineSpace, CB_SETCURSEL, 0, 0);

        SendMessageW(g_hEditor, EM_SETTEXTMODE, TM_RICHTEXT, 0);
        SendMessageW(g_hEditor, WM_SETFONT, (WPARAM)g_hCodeFont, TRUE);
        {
            CHARFORMAT2W cfInit{};
            cfInit.cbSize = sizeof(cfInit);
            cfInit.dwMask = CFM_SIZE | CFM_FACE | CFM_BOLD | CFM_COLOR;
            cfInit.yHeight = 240; // 12 pt
            cfInit.dwEffects = 0;
            cfInit.crTextColor = RGB(68, 72, 78); // soft charcoal for normal text
            wcscpy_s(cfInit.szFaceName, L"Microsoft YaHei UI");
            SendMessageW(g_hEditor, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&cfInit);

            PARAFORMAT2 pf{};
            pf.cbSize = sizeof(pf);
            pf.dwMask = PFM_LINESPACING;
            pf.bLineSpacingRule = 5; // multiple of 20
            pf.dyLineSpacing = 20;   // 1.0x clean selection height
            SendMessageW(g_hEditor, EM_SETPARAFORMAT, 0, (LPARAM)&pf);
        }
        SendMessageW(g_hEditor, EM_EXLIMITTEXT, 0, 16 * 1024 * 1024);
        SendMessageW(g_hEditor, EM_SETEVENTMASK, 0, ENM_CHANGE | ENM_SELCHANGE);
        SendMessageW(g_hEditor, EM_SETBKGNDCOLOR, 0, RGB(255, 255, 255));
        SendMessageW(g_hEditor, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(24, 24));
        SetWindowSubclass(g_hEditor, EditorSubclassProc, 1, 0);

        g_hStatus = CreateWindowExW(0, STATUSCLASSNAMEW, L"", WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                                    0, 0, 0, 0, hwnd, (HMENU)IDC_STATUS, g_hInst, nullptr);
        SendMessageW(g_hStatus, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);

        g_hHistLabel = CreateWindowExW(0, L"STATIC", L"历史版本时间轴",
                                       WS_CHILD | WS_VISIBLE, 0, 0, 200, 22, hwnd, (HMENU)IDC_HIST_LABEL, g_hInst, nullptr);
        SendMessageW(g_hHistLabel, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);

        g_hHistList = CreateWindowExW(0, L"LISTBOX", L"",
                                      WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                                      0, 0, 200, 150, hwnd, (HMENU)IDC_HIST_LIST, g_hInst, nullptr);
        SendMessageW(g_hHistList, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);

        g_hBtnRestore = CreateWindowExW(0, L"BUTTON", L"恢复此版本", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
                                        0, 0, 90, 28, hwnd, (HMENU)IDC_BTN_RESTORE, g_hInst, nullptr);
        g_hBtnDiffMode = CreateWindowExW(0, L"BUTTON", L"差异 / 全文", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
                                         0, 0, 90, 28, hwnd, (HMENU)IDC_BTN_DIFF_MODE, g_hInst, nullptr);
        g_hBtnSnapshot = CreateWindowExW(0, L"BUTTON", L"立即快照", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_FLAT,
                                         0, 0, 90, 28, hwnd, (HMENU)IDC_BTN_SNAPSHOT, g_hInst, nullptr);
        SendMessageW(g_hBtnRestore, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(g_hBtnDiffMode, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);
        SendMessageW(g_hBtnSnapshot, WM_SETFONT, (WPARAM)g_hUiFont, TRUE);

        g_hHistPreview = CreateWindowExW(0, MSFTEDIT_CLASS, L"",
                                         WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL,
                                         0, 0, 200, 200, hwnd, (HMENU)IDC_HIST_PREVIEW, g_hInst, nullptr);
        SendMessageW(g_hHistPreview, WM_SETFONT, (WPARAM)g_hCodeFont, TRUE);
        SendMessageW(g_hHistPreview, EM_SETBKGNDCOLOR, 0, RGB(250, 250, 252));
        SendMessageW(g_hHistPreview, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(10, 10));

        BuildMainMenu(hwnd);
        DragAcceptFiles(hwnd, TRUE);
        SetTimer(hwnd, TIMER_AUTOSAVE, 1000, nullptr);

        // Restore previous 无限本-style session or open first tab
        std::vector<SavedTabInfo> saved;
        int activeIdx = 0;
        if (SessionEngine::LoadSession(g_dataDir, saved, activeIdx)) {
            for (const auto& s : saved) {
                AddNewTab(s.title, s.filePath, s.draftContent, s.docKey, s.dirty);
            }
            if (activeIdx >= 0 && activeIdx < (int)g_tabs.size()) {
                SwitchToTab(activeIdx);
            }
        } else {
            AddNewTab(L"新建文档 1", L"", L"");
            ++g_untitledSeq;
        }
        LayoutChildren();
        return 0;
    }

    case WM_DRAWITEM: {
        auto* dis = reinterpret_cast<LPDRAWITEMSTRUCT>(lParam);
        if (dis && dis->CtlID == IDC_BTN_TOGGLE_HIST) {
            HDC hdc = dis->hDC;
            RECT rc = dis->rcItem;
            bool pressed = (dis->itemState & ODS_SELECTED) != 0;
            COLORREF bg = g_showHistory ? RGB(224, 238, 252) : (pressed ? RGB(225, 225, 225) : RGB(242, 245, 242));
            COLORREF border = g_showHistory ? RGB(140, 185, 230) : RGB(210, 215, 210);
            HBRUSH hBr = CreateSolidBrush(bg);
            HPEN hPenBorder = CreatePen(PS_SOLID, 1, border);
            HGDIOBJ oldBr = SelectObject(hdc, hBr);
            HGDIOBJ oldPen = SelectObject(hdc, hPenBorder);
            RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 6, 6);
            SelectObject(hdc, oldPen);
            SelectObject(hdc, oldBr);
            DeleteObject(hPenBorder);
            DeleteObject(hBr);

            int cx = rc.left + 17;
            int cy = (rc.top + rc.bottom) / 2;
            int r = 6;
            HPEN hIconPen = CreatePen(PS_SOLID, 1, RGB(45, 45, 45));
            oldPen = SelectObject(hdc, hIconPen);
            Arc(hdc, cx - r, cy - r, cx + r + 1, cy + r + 1, cx - 3, cy - 5, cx - 5, cy - 2);
            MoveToEx(hdc, cx - 5, cy - 2, nullptr); LineTo(hdc, cx - 6, cy - 6);
            MoveToEx(hdc, cx - 5, cy - 2, nullptr); LineTo(hdc, cx - 1, cy - 2);
            MoveToEx(hdc, cx, cy - 4, nullptr); LineTo(hdc, cx, cy); LineTo(hdc, cx + 3, cy + 2);
            SelectObject(hdc, oldPen);
            DeleteObject(hIconPen);

            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(35, 35, 35));
            HGDIOBJ oldF = SelectObject(hdc, g_hUiFont);
            RECT tr{ rc.left + 28, rc.top, rc.right - 4, rc.bottom };
            DrawTextW(hdc, L"历史记录", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            SelectObject(hdc, oldF);
            return TRUE;
        }
        break;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        HWND hCtl = (HWND)lParam;
        SetTextColor(hdc, RGB(55, 55, 55));

        SetBkColor(hdc, RGB(247, 248, 250));
        return (LRESULT)g_brPanel;
    }
    case WM_CTLCOLORLISTBOX: {
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, RGB(40, 40, 40));
        SetBkColor(hdc, RGB(255, 255, 255));
        return (LRESULT)g_brWhite;
    }
    case WM_SIZE:
        LayoutChildren();
        return 0;

    case WM_DROPFILES: {
        HDROP hDrop = (HDROP)wParam;
        UINT count = DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
        for (UINT i = 0; i < count; ++i) {
            wchar_t path[MAX_PATH]{};
            if (DragQueryFileW(hDrop, i, path, MAX_PATH)) {
                OpenFileFromPath(path);
            }
        }
        DragFinish(hDrop);
        return 0;
    }

    case WM_TIMER:
        if (wParam == TIMER_AUTOSAVE && g_activeTab >= 0 && g_activeTab < (int)g_tabs.size()) {
            auto& tab = g_tabs[g_activeTab];
            ULONGLONG nowTick = GetTickCount64();
            bool idleReady = tab.needsSnapshot && (nowTick - tab.lastEditTick >= 30000);
            bool continuousFlush = (tab.dirty || tab.needsSnapshot) &&
                                   (tab.lastAutoSaveTick != 0 && nowTick - tab.lastAutoSaveTick >= 10000);
            if (idleReady || continuousFlush) {
                tab.lastAutoSaveTick = nowTick;
                SyncCurrentTabFromEditor();
                if (!tab.filePath.empty() && WriteFileUtf8(tab.filePath, tab.content)) {
                    tab.dirty = false;
                    UpdateTabHeader(g_activeTab);
                    UpdateWindowTitle();
                }
                if (idleReady) {
                    tab.needsSnapshot = false;
                    std::wstring ts;
                    if (HistoryEngine::RecordSnapshotIfChanged(g_dataDir, tab.docKey, tab.content, L"自动保存", &ts)) {
                        g_lastSnapshotTime = ts;
                        RefreshHistoryPanel();
                    } else {
                        UpdateStatusBar();
                    }
                }
                SaveCurrentSession();
            }
        }
        return 0;

    case WM_NOTIFY: {
        auto* nm = reinterpret_cast<NMHDR*>(lParam);
        if (nm->idFrom == IDC_TAB && nm->code == TCN_SELCHANGE) {
            int sel = TabCtrl_GetCurSel(g_hTab);
            if (sel >= 0) SwitchToTab(sel);
        } else if (nm->idFrom == IDC_EDITOR && nm->code == EN_SELCHANGE) {
            UpdateStatusBar();
        } else if (nm->idFrom == IDC_TREE_VAULT) {
            if (nm->code == TVN_SELCHANGEDW && !g_syncingTree) {
                auto* nmtv = reinterpret_cast<NMTREEVIEWW*>(lParam);
                auto it = g_treePaths.find(nmtv->itemNew.hItem);
                if (it != g_treePaths.end()) {
                    std::error_code ec;
                    if (fs::is_regular_file(it->second, ec)) {
                        OpenFileFromPath(it->second.wstring());
                    }
                }
            } else if (nm->code == TVN_ENDLABELEDITW) {
                auto* pdi = reinterpret_cast<NMTVDISPINFO*>(lParam);
                if (pdi->item.pszText && pdi->item.pszText[0] != L'\0') {
                    auto it = g_treePaths.find(pdi->item.hItem);
                    if (it != g_treePaths.end()) {
                        fs::path oldP = it->second;
                        fs::path newP = oldP.parent_path() / pdi->item.pszText;
                        if (oldP != newP) {
                            std::error_code ec;
                            fs::rename(oldP, newP, ec);
                            if (!ec) {
                                for (int ti = 0; ti < (int)g_tabs.size(); ++ti) {
                                    if (_wcsicmp(g_tabs[ti].filePath.c_str(), oldP.c_str()) == 0) {
                                        g_tabs[ti].filePath = newP.wstring();
                                        g_tabs[ti].title = newP.filename().wstring();
                                        g_tabs[ti].docKey = L"file:" + g_tabs[ti].filePath;
                                        UpdateTabHeader(ti);
                                        if (ti == g_activeTab) UpdateWindowTitle();
                                    }
                                }
                                it->second = newP;
                                return TRUE;
                            }
                        }
                    }
                }
                return FALSE;
            } else if (nm->code == NM_CUSTOMDRAW) {
                auto* pcd = reinterpret_cast<LPNMTVCUSTOMDRAW>(lParam);
                if (pcd->nmcd.dwDrawStage == CDDS_PREPAINT) {
                    return CDRF_NOTIFYITEMDRAW;
                }
                if (pcd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                    HTREEITEM hItem = reinterpret_cast<HTREEITEM>(pcd->nmcd.dwItemSpec);
                    bool isCurrentNote = false;
                    if (g_activeTab >= 0 && g_activeTab < (int)g_tabs.size() && !g_tabs[g_activeTab].filePath.empty()) {
                        auto it = g_treePaths.find(hItem);
                        if (it != g_treePaths.end() &&
                            _wcsicmp(it->second.c_str(), g_tabs[g_activeTab].filePath.c_str()) == 0) {
                            isCurrentNote = true;
                        }
                    }
                    if (isCurrentNote) {
                        pcd->clrText = RGB(255, 255, 255);
                        pcd->clrTextBk = RGB(0, 120, 215);
                        return CDRF_NEWFONT;
                    }
                }
                return CDRF_DODEFAULT;
            } else if (nm->code == NM_RCLICK) {
                POINT pt{};
                GetCursorPos(&pt);
                POINT clientPt = pt;
                ScreenToClient(g_hTree, &clientPt);
                TVHITTESTINFO ht{};
                ht.pt = clientPt;
                HTREEITEM hHit = TreeView_HitTest(g_hTree, &ht);
                if (hHit) TreeView_SelectItem(g_hTree, hHit);
                g_ctxTargetItem = hHit;

                HMENU hPop = CreatePopupMenu();
                AppendMenuW(hPop, MF_STRING, IDM_CTX_NEW_NOTE, L"新建文本");
                AppendMenuW(hPop, MF_STRING, IDM_CTX_NEW_FOLDER, L"新建文件夹");
                if (hHit) {
                    AppendMenuW(hPop, MF_SEPARATOR, 0, nullptr);
                    AppendMenuW(hPop, MF_STRING, IDM_CTX_RENAME, L"重命名");
                    AppendMenuW(hPop, MF_STRING, IDM_CTX_DELETE, L"删除");
                    AppendMenuW(hPop, MF_STRING, IDM_CTX_EXPLORE, L"在资源管理器中打开");
                }
                TrackPopupMenu(hPop, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
                DestroyMenu(hPop);
            }
        }
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wParam);
        int code = HIWORD(wParam);

        if (id == IDC_EDITOR && code == EN_CHANGE && !g_updatingEditor) {
            if (g_activeTab >= 0 && g_activeTab < (int)g_tabs.size()) {
                auto& tab = g_tabs[g_activeTab];
                if (!tab.dirty) {
                    tab.dirty = true;
                    UpdateTabHeader(g_activeTab);
                    UpdateWindowTitle();
                }
                tab.needsSnapshot = true;
                tab.lastEditTick = GetTickCount64();
        if (tab.lastAutoSaveTick == 0) tab.lastAutoSaveTick = tab.lastEditTick;
                UpdateStatusBar();
            }
            return 0;
        }

        if (id == IDC_SEARCH_BOX && code == EN_CHANGE) {
            int len = GetWindowTextLengthW(g_hSearchBox);
            std::wstring q(len + 1, L'\0');
            int n = GetWindowTextW(g_hSearchBox, q.data(), len + 1);
            q.resize(n);
            g_searchQuery = q;
            RefreshVaultTree();
            if (!g_searchQuery.empty() && g_treePaths.empty() && g_hStatus) {
                SendMessageW(g_hStatus, SB_SETTEXTW, 0, (LPARAM)L" 未找到匹配的笔记（清空搜索框可恢复显示全部）");
            } else {
                UpdateStatusBar();
            }
            if (GetFocus() != g_hSearchBox) SetFocus(g_hSearchBox);
            return 0;
        }

        if (id == IDC_HIST_LIST && code == LBN_SELCHANGE) {
            RefreshRevisionPreview();
            return 0;
        }

        switch (id) {
        case IDM_FILE_NEW:
            AddNewTab(L"新建文档 " + std::to_wstring(g_untitledSeq++), L"", L"");
            break;
        case IDM_FILE_OPEN:
            DoOpenFileDialog();
            break;
        case IDM_FILE_SAVE:
            DoSaveTab(g_activeTab, false);
            break;
        case IDM_FILE_SAVEAS:
            DoSaveTab(g_activeTab, true);
            break;
        case IDM_FILE_CLOSE:
            DoCloseTab(g_activeTab);
            break;
        case IDC_BTN_VAULT_KEY:
        case IDM_FILE_VAULT_KEY:
            ConfigureVaultKeyInteractive();
            break;
        case IDM_FILE_EXIT:
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
            break;

        case IDM_EDIT_UNDO: SendMessageW((GetFocus() == g_hSearchBox) ? g_hSearchBox : g_hEditor, EM_UNDO, 0, 0); break;
        case IDM_EDIT_REDO: SendMessageW(g_hEditor, EM_REDO, 0, 0); break;
        case IDM_EDIT_CUT: SendMessageW((GetFocus() == g_hSearchBox) ? g_hSearchBox : g_hEditor, WM_CUT, 0, 0); break;
        case IDM_EDIT_COPY: SendMessageW((GetFocus() == g_hSearchBox) ? g_hSearchBox : g_hEditor, WM_COPY, 0, 0); break;
        case IDM_EDIT_PASTE: SendMessageW((GetFocus() == g_hSearchBox) ? g_hSearchBox : g_hEditor, WM_PASTE, 0, 0); break;
        case IDM_EDIT_SELECTALL: SendMessageW((GetFocus() == g_hSearchBox) ? g_hSearchBox : g_hEditor, EM_SETSEL, 0, -1); break;

        case IDM_SEARCH_FIND:
            OpenFindDialog();
            break;
        case IDM_SEARCH_NEXT:
            if (g_findBuf[0] == L'\0') OpenFindDialog();
            else DoFindText(true);
            break;

        case IDM_VIEW_WRAP: {
            g_wordWrap = !g_wordWrap;
            SendMessageW(g_hEditor, EM_SETTARGETDEVICE, 0, g_wordWrap ? 0 : 1);
            CheckMenuItem(GetMenu(hwnd), IDM_VIEW_WRAP, MF_BYCOMMAND | (g_wordWrap ? MF_CHECKED : MF_UNCHECKED));
            break;
        }
        case IDC_BTN_NEW_NOTE:
            CreateNewVaultItem(false);
            break;
        case IDC_BTN_NEW_FOLDER:
            CreateNewVaultItem(true);
            break;
        case IDC_BTN_OPEN_VAULT:
            ChooseVaultRootFolder();
            break;
        case IDC_BTN_REFRESH_TREE:
            RefreshVaultTree();
            break;
        case IDM_CTX_NEW_NOTE:
            CreateNewVaultItem(false, g_ctxTargetItem);
            break;
        case IDM_CTX_NEW_FOLDER:
            CreateNewVaultItem(true, g_ctxTargetItem);
            break;
        case IDM_CTX_RENAME:
            if (g_ctxTargetItem) {
                SetFocus(g_hTree);
                TreeView_EditLabel(g_hTree, g_ctxTargetItem);
            }
            break;
        case IDM_CTX_DELETE:
            if (g_ctxTargetItem) {
                auto it = g_treePaths.find(g_ctxTargetItem);
                if (it != g_treePaths.end()) {
                    fs::path target = it->second;
                    std::wstring msg = L"确定要永久删除 "" + target.filename().wstring() + L"" 吗？";
                    if (MessageBoxW(hwnd, msg.c_str(), L"删除确认", MB_YESNO | MB_ICONWARNING) == IDYES) {
                        std::error_code ec;
                        fs::remove_all(target, ec);
                        RefreshVaultTree();
                    }
                }
            }
            break;
        case IDM_CTX_EXPLORE:
            if (g_ctxTargetItem) {
                auto it = g_treePaths.find(g_ctxTargetItem);
                if (it != g_treePaths.end()) {
                    fs::path folder = fs::is_directory(it->second) ? it->second : it->second.parent_path();
                    ShellExecuteW(hwnd, L"explore", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                }
            }
            break;
        case IDC_COMBO_LINESPACE:
            if (code == CBN_SELCHANGE) {
                int sel = (int)SendMessageW(g_hComboLineSpace, CB_GETCURSEL, 0, 0);
                const int lsVals[] = {20, 23, 26, 30, 40};
                if (sel >= 0 && sel < (int)(sizeof(lsVals)/sizeof(lsVals[0]))) {
                    SetEditorLineSpacing(lsVals[sel]);
                }
            }
            break;
        case IDC_COMBO_FONTSIZE:
            if (code == CBN_SELCHANGE) {
                int sel = (int)SendMessageW(g_hComboFontSize, CB_GETCURSEL, 0, 0);
                const int ptVals[] = {9, 10, 11, 12, 14, 16, 18, 20, 24, 28, 36};
                if (sel >= 0 && sel < (int)(sizeof(ptVals)/sizeof(ptVals[0]))) {
                    SetSelectionFontSizePt(ptVals[sel]);
                }
            }
            break;
        case IDC_BTN_FMT_BOLD:
        case IDM_FMT_BOLD:
            ToggleSelectionBold();
            break;
        case IDC_BTN_FMT_SIZE_UP:
        case IDM_FMT_SIZE_UP:
            AdjustSelectionFontSize(2);
            break;
        case IDC_BTN_FMT_SIZE_DOWN:
        case IDM_FMT_SIZE_DOWN:
            AdjustSelectionFontSize(-2);
            break;
        case IDC_BTN_ZOOM_IN:
        case IDM_VIEW_ZOOM_IN:
            ApplyEditorZoom(g_zoomPct + 15);
            break;
        case IDC_BTN_ZOOM_OUT:
        case IDM_VIEW_ZOOM_OUT:
            ApplyEditorZoom(g_zoomPct - 15);
            break;
        case IDC_BTN_ZOOM_RESET:
        case IDM_VIEW_ZOOM_RESET:
            ApplyEditorZoom(100);
            break;
        case IDM_VIEW_SIDEBAR:
            g_showSidebar = !g_showSidebar;
            CheckMenuItem(GetMenu(hwnd), IDM_VIEW_SIDEBAR, MF_BYCOMMAND | (g_showSidebar ? MF_CHECKED : MF_UNCHECKED));
            LayoutChildren();
            break;
        case IDC_BTN_TOGGLE_HIST:
        case IDM_VIEW_HISTORY:
            g_showHistory = !g_showHistory;
            CheckMenuItem(GetMenu(hwnd), IDM_VIEW_HISTORY, MF_BYCOMMAND | (g_showHistory ? MF_CHECKED : MF_UNCHECKED));
            LayoutChildren();
            if (g_showHistory) RefreshHistoryPanel();
            if (g_hBtnToggleHist) InvalidateRect(g_hBtnToggleHist, nullptr, TRUE);
            break;

        case IDM_HIST_SNAPSHOT:
        case IDC_BTN_SNAPSHOT:
            if (g_activeTab >= 0 && g_activeTab < (int)g_tabs.size()) {
                SyncCurrentTabFromEditor();
                std::wstring ts;
                if (HistoryEngine::RecordSnapshotIfChanged(g_dataDir, g_tabs[g_activeTab].docKey, g_tabs[g_activeTab].content, L"手动快照", &ts)) {
                    g_lastSnapshotTime = ts;
                    RefreshHistoryPanel();
                } else {
                    MessageBoxW(hwnd, L"当前内容与最近一次历史快照完全一致，无需重复记录。", L"无限本", MB_ICONINFORMATION);
                }
            }
            break;

        case IDC_BTN_DIFF_MODE:
            g_diffMode = !g_diffMode;
            SetWindowTextW(g_hBtnDiffMode, g_diffMode ? L"差异 / 全文" : L"全文 / 差异");
            RefreshRevisionPreview();
            break;

        case IDC_BTN_RESTORE:
            DoRestoreSelectedRevision();
            break;

        case IDM_TAB_NEXT:
            if (!g_tabs.empty()) {
                SwitchToTab((g_activeTab + 1) % (int)g_tabs.size());
            }
            break;
        }
        return 0;
    }

    case WM_QUERYENDSESSION:
        SaveCurrentSession();
        for (auto& t : g_tabs) {
            if (t.dirty && !t.filePath.empty()) {
                if (WriteFileUtf8(t.filePath, t.content)) t.dirty = false;
            }
        }
        if (g_activeTab >= 0 && g_activeTab < (int)g_tabs.size()) {
            HistoryEngine::RecordSnapshotIfChanged(g_dataDir, g_tabs[g_activeTab].docKey, g_tabs[g_activeTab].content, L"系统关机保存");
        }
        return TRUE;

    case WM_ENDSESSION:
        if (wParam) {
            SaveCurrentSession();
            for (auto& t : g_tabs) {
                if (t.dirty && !t.filePath.empty()) {
                    if (WriteFileUtf8(t.filePath, t.content)) t.dirty = false;
                }
            }
        }
        return 0;

    case WM_CLOSE:
        SaveCurrentSession();
        for (auto& t : g_tabs) {
            if (t.dirty && !t.filePath.empty()) {
                if (WriteFileUtf8(t.filePath, t.content)) t.dirty = false;
            }
        }
        // Also snapshot active tab on exit if changed
        if (g_activeTab >= 0 && g_activeTab < (int)g_tabs.size()) {
            HistoryEngine::RecordSnapshotIfChanged(g_dataDir, g_tabs[g_activeTab].docKey, g_tabs[g_activeTab].content, L"退出自动保存");
        }
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, TIMER_AUTOSAVE);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR lpCmdLine, int nCmdShow) {
    SetProcessDPIAware();
    g_hInst = hInst;
    ResolveRepoDirs(g_vaultRoot, g_dataDir);
    g_brSidebar = CreateSolidBrush(RGB(243, 243, 243));
    g_brPanel = CreateSolidBrush(RGB(247, 248, 250));
    g_brWhite = CreateSolidBrush(RGB(255, 255, 255));
    g_brDivider = CreateSolidBrush(RGB(224, 224, 224));

    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_TAB_CLASSES | ICC_BAR_CLASSES};
    InitCommonControlsEx(&icc);
    LoadLibraryW(L"msftedit.dll");
    g_findMsg = RegisterWindowMessageW(FINDMSGSTRINGW);

    ACCEL accels[] = {
        {FCONTROL | FVIRTKEY, 'N', IDM_FILE_NEW},
        {FCONTROL | FVIRTKEY, 'O', IDM_FILE_OPEN},
        {FCONTROL | FVIRTKEY, 'S', IDM_FILE_SAVE},
        {FCONTROL | FSHIFT | FVIRTKEY, 'S', IDM_FILE_SAVEAS},
        {FCONTROL | FVIRTKEY, 'W', IDM_FILE_CLOSE},
        {FCONTROL | FVIRTKEY, 'F', IDM_SEARCH_FIND},
        {FVIRTKEY, VK_F3, IDM_SEARCH_NEXT},
        {FCONTROL | FVIRTKEY, 'B', IDM_FMT_BOLD},
        {FCONTROL | FVIRTKEY, VK_OEM_5, IDM_VIEW_SIDEBAR},
        {FCONTROL | FSHIFT | FVIRTKEY, VK_OEM_PERIOD, IDM_FMT_SIZE_UP},
        {FCONTROL | FSHIFT | FVIRTKEY, VK_OEM_COMMA, IDM_FMT_SIZE_DOWN},
        {FCONTROL | FVIRTKEY, VK_OEM_PLUS, IDM_VIEW_ZOOM_IN},
        {FCONTROL | FVIRTKEY, VK_ADD, IDM_VIEW_ZOOM_IN},
        {FCONTROL | FVIRTKEY, VK_OEM_MINUS, IDM_VIEW_ZOOM_OUT},
        {FCONTROL | FVIRTKEY, VK_SUBTRACT, IDM_VIEW_ZOOM_OUT},
        {FCONTROL | FVIRTKEY, '0', IDM_VIEW_ZOOM_RESET},
        {FCONTROL | FVIRTKEY, VK_NUMPAD0, IDM_VIEW_ZOOM_RESET},
        {FCONTROL | FVIRTKEY, 'H', IDM_VIEW_HISTORY},
        {FVIRTKEY, VK_F2, IDM_HIST_SNAPSHOT},
        {FCONTROL | FVIRTKEY, VK_TAB, IDM_TAB_NEXT},
    };
    g_hAccel = CreateAcceleratorTableW(accels, (int)(sizeof(accels) / sizeof(accels[0])));

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = g_brDivider;
    wc.lpszClassName = L"WuxianbenMainWnd";
    wc.hIcon = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(101), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR);
    if (!wc.hIcon) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hIconSm = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(101), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
    if (!wc.hIconSm) wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);

    {
        fs::path lockPath = g_dataDir / L"vault.lock";
        if (fs::exists(lockPath)) {
            std::string passUtf8;
            if (TryLoadLocalKeyCache(lockPath, passUtf8)) {
                HistoryEngine::SetPassphraseUtf8(passUtf8);
            } else {
                while (true) {
                    bool remember = true;
                    if (!PromptVaultKeyDialog(nullptr, false, passUtf8, remember)) {
                        return 0;
                    }
                    if (VerifyLockWithPassphrase(lockPath, passUtf8)) {
                        HistoryEngine::SetPassphraseUtf8(passUtf8);
                        if (remember) SaveLocalKeyCache(passUtf8);
                        break;
                    }
                    MessageBoxW(nullptr, L"仓库密钥错误，请重试。", L"无限本", MB_ICONERROR);
                }
            }
        }
    }

    HWND hwnd = CreateWindowExW(
        0, wc.lpszClassName, L"无限本",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 1240, 780,
        nullptr, nullptr, hInst, nullptr);

    if (lpCmdLine && lpCmdLine[0] != L'\0') {
        std::wstring arg = lpCmdLine;
        if (arg.size() >= 2 && arg.front() == L'"' && arg.back() == L'"') {
            arg = arg.substr(1, arg.size() - 2);
        }
        if (fs::exists(arg)) OpenFileFromPath(arg);
    }

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    bool suppressMenuKey = false;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE && !(g_hFindDlg && IsWindow(g_hFindDlg))) {
            if (g_colSel.active) {
                ClearColumnSelection();
                continue;
            }
            if (GetFocus() == g_hSearchBox) {
                SetWindowTextW(g_hSearchBox, L"");
                continue;
            }
            // Otherwise swallow Esc so it never accidentally closes or triggers WM_CLOSE
            continue;
        }
        if ((msg.message == WM_SYSKEYDOWN || msg.message == WM_KEYDOWN) && GetFocus() == g_hEditor) {
            bool alt = ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0) || ((msg.lParam & (1 << 29)) != 0);
            bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
            if (alt && shift) {
                WPARAM vk = msg.wParam;
                if (vk == VK_UP || vk == VK_NUMPAD8) { suppressMenuKey = true; StepColumnSelection(-1, 0); continue; }
                if (vk == VK_DOWN || vk == VK_NUMPAD2) { suppressMenuKey = true; StepColumnSelection(1, 0); continue; }
                if (vk == VK_LEFT || vk == VK_NUMPAD4) { suppressMenuKey = true; StepColumnSelection(0, -1); continue; }
                if (vk == VK_RIGHT || vk == VK_NUMPAD6) { suppressMenuKey = true; StepColumnSelection(0, 1); continue; }
            }
        }
        if (msg.message == WM_SYSKEYUP && suppressMenuKey && msg.wParam == VK_MENU) {
            suppressMenuKey = false;
            continue;
        }
        if (g_hFindDlg && IsDialogMessageW(g_hFindDlg, &msg)) continue;
        if (TranslateAcceleratorW(hwnd, g_hAccel, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
