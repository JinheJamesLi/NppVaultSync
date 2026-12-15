#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include "CryptoEngine.hpp"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

struct RevisionEntry {
    std::wstring timestamp;   // e.g. 2026-12-15 03:10:22
    std::wstring trigger;     // 手动保存 / 自动保存 / 恢复前备份
    std::wstring sha256;
    size_t bytes = 0;
    fs::path snapshotPath;
};

class HistoryEngine {
public:
    static constexpr size_t kMaxRevisionsPerDoc = 100;

    static std::string ToUtf8(const std::wstring& w) {
        if (w.empty()) return {};
        int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
        std::string out(n, '\0');
        WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), out.data(), n, nullptr, nullptr);
        return out;
    }

    static std::wstring FromUtf8(const std::string& s) {
        if (s.empty()) return {};
        int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
        std::wstring out(n, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n);
        return out;
    }

    // Escape %, \t, \r, \n for safe TSV storage
    static std::string EscapeField(const std::string& s) {
        std::string out;
        out.reserve(s.size());
        for (unsigned char c : s) {
            if (c == '%' || c == '\t' || c == '\r' || c == '\n') {
                char buf[4]{};
                snprintf(buf, sizeof(buf), "%%%02X", c);
                out += buf;
            } else {
                out.push_back((char)c);
            }
        }
        return out;
    }

    static std::string UnescapeField(const std::string& s) {
        std::string out;
        out.reserve(s.size());
        for (size_t i = 0; i < s.size(); ++i) {
            if (s[i] == '%' && i + 2 < s.size()) {
                auto hexVal = [](char ch) -> int {
                    if (ch >= '0' && ch <= '9') return ch - '0';
                    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
                    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
                    return -1;
                };
                int hi = hexVal(s[i + 1]);
                int lo = hexVal(s[i + 2]);
                if (hi >= 0 && lo >= 0) {
                    out.push_back((char)((hi << 4) | lo));
                    i += 2;
                    continue;
                }
            }
            out.push_back(s[i]);
        }
        return out;
    }

    // Atomic file write via temp file + MoveFileExW(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)
    static bool AtomicWriteBytes(const fs::path& target, const std::string& bytes) {
        std::error_code ec;
        fs::create_directories(target.parent_path(), ec);
        fs::path tmp = target;
        tmp += L".tmp";
        {
            std::ofstream ofs(tmp, std::ios::binary | std::ios::trunc);
            if (!ofs) return false;
            if (!bytes.empty()) {
                ofs.write(bytes.data(), (std::streamsize)bytes.size());
            }
            ofs.flush();
            if (!ofs) return false;
        }
        if (MoveFileExW(tmp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            return true;
        }
        fs::remove(tmp, ec);
        return false;
    }

    static inline std::string s_passphraseUtf8;

    static void SetPassphraseUtf8(const std::string& p) { s_passphraseUtf8 = p; }
    static const std::string& GetPassphraseUtf8() { return s_passphraseUtf8; }

    static std::string EncryptForVault(const std::string& plain) {
        if (!s_passphraseUtf8.empty()) {
            std::string blob;
            if (CryptoEngine::EncryptAesGcm(plain, s_passphraseUtf8, blob)) return blob;
        }
        return EncryptDpapi(plain);
    }

    static std::string DecryptFromVault(const std::string& raw, bool* outOk = nullptr) {
        if (CryptoEngine::IsAesEncrypted(raw)) {
            std::string plain;
            bool ok = CryptoEngine::DecryptAesGcm(raw, s_passphraseUtf8, plain);
            if (outOk) *outOk = ok;
            return ok ? plain : std::string();
        }
        if (outOk) *outOk = true;
        return DecryptDpapiOrPlain(raw);
    }

    // Windows DPAPI fallback encryption
    static std::string EncryptDpapi(const std::string& plain) {
        DATA_BLOB inBlob{ (DWORD)plain.size(), (BYTE*)(plain.empty() ? "" : plain.data()) };
        DATA_BLOB outBlob{};
        if (!CryptProtectData(&inBlob, L"Wuxianben", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &outBlob)) {
            return plain;
        }
        std::string out = "WXDP1";
        out.append(reinterpret_cast<const char*>(outBlob.pbData), outBlob.cbData);
        LocalFree(outBlob.pbData);
        return out;
    }

    static std::string DecryptDpapiOrPlain(const std::string& raw) {
        if (raw.size() >= 5 && raw.compare(0, 5, "WXDP1") == 0) {
            DATA_BLOB inBlob{ (DWORD)(raw.size() - 5), (BYTE*)(raw.data() + 5) };
            DATA_BLOB outBlob{};
            if (CryptUnprotectData(&inBlob, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &outBlob)) {
                std::string plain(reinterpret_cast<const char*>(outBlob.pbData), outBlob.cbData);
                LocalFree(outBlob.pbData);
                return plain;
            }
            return {};
        }
        return raw; // Backward compatible with legacy plaintext snapshots
    }

    static std::wstring Sha256Hex(const std::string& data) {
        BCRYPT_ALG_HANDLE hAlg = nullptr;
        BCRYPT_HASH_HANDLE hHash = nullptr;
        std::wstring hex;
        if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0) {
            DWORD objLen = 0, cbData = 0;
            BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&objLen, sizeof(objLen), &cbData, 0);
            std::vector<UCHAR> hashObj(objLen);
            UCHAR digest[32]{};
            if (BCryptCreateHash(hAlg, &hHash, hashObj.data(), objLen, nullptr, 0, 0) == 0) {
                BCryptHashData(hHash, (PUCHAR)data.data(), (ULONG)data.size(), 0);
                BCryptFinishHash(hHash, digest, sizeof(digest), 0);
                std::wostringstream oss;
                for (UCHAR b : digest) {
                    oss << std::hex << std::setw(2) << std::setfill(L'0') << (int)b;
                }
                hex = oss.str();
                BCryptDestroyHash(hHash);
            }
            BCryptCloseAlgorithmProvider(hAlg, 0);
        }
        return hex;
    }

    static std::wstring NowTimestamp(bool compact = false) {
        auto now = std::chrono::system_clock::now();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
        std::time_t t = std::chrono::system_clock::to_time_t(now);
        std::tm tmLocal{};
        localtime_s(&tmLocal, &t);
        wchar_t buf[48]{};
        if (compact) {
            wcsftime(buf, 32, L"%Y%m%d_%H%M%S", &tmLocal);
            std::wostringstream oss;
            oss << buf << L'_' << std::setw(3) << std::setfill(L'0') << ms;
            return oss.str();
        } else {
            wcsftime(buf, 32, L"%Y-%m-%d %H:%M:%S", &tmLocal);
            return buf;
        }
    }

    static fs::path DocHistoryDir(const fs::path& baseDataDir, const std::wstring& docKey) {
        std::wstring id = Sha256Hex(ToUtf8(docKey)).substr(0, 16);
        return baseDataDir / L"history" / id;
    }

    static std::vector<RevisionEntry> ListRevisions(const fs::path& baseDataDir, const std::wstring& docKey) {
        std::vector<RevisionEntry> result;
        fs::path dir = DocHistoryDir(baseDataDir, docKey);
        fs::path idx = dir / L"index.tsv";
        if (!fs::exists(idx)) return result;

        std::ifstream ifs(idx, std::ios::binary);
        std::string line;
        while (std::getline(ifs, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            std::vector<std::string> cols;
            std::stringstream ss(line);
            std::string item;
            while (std::getline(ss, item, '\t')) cols.push_back(item);
            if (cols.size() >= 5) {
                RevisionEntry e;
                e.timestamp = FromUtf8(UnescapeField(cols[0]));
                e.trigger = FromUtf8(UnescapeField(cols[1]));
                e.sha256 = FromUtf8(UnescapeField(cols[2]));
                try {
                    e.bytes = (size_t)std::stoull(cols[3]);
                } catch (...) {
                    continue; // Skip corrupted index row safely
                }
                e.snapshotPath = dir / FromUtf8(UnescapeField(cols[4]));
                result.push_back(std::move(e));
            }
        }
        std::reverse(result.begin(), result.end()); // newest first
        return result;
    }

    static bool RecordSnapshotIfChanged(const fs::path& baseDataDir,
                                        const std::wstring& docKey,
                                        const std::wstring& content,
                                        const std::wstring& trigger,
                                        std::wstring* outTime = nullptr) {
        std::string utf8 = ToUtf8(content);
        std::wstring hash = Sha256Hex(utf8);
        if (hash.empty()) return false;

        // existing is newest-first
        auto existing = ListRevisions(baseDataDir, docKey);
        if (!existing.empty() && existing.front().sha256 == hash) {
            return false; // Deduplicated: content unchanged
        }

        fs::path dir = DocHistoryDir(baseDataDir, docKey);
        std::error_code ec;
        fs::create_directories(dir, ec);

        std::wstring ts = NowTimestamp(false);
        std::wstring tsCompact = NowTimestamp(true);
        std::wstring baseName = tsCompact + L"_" + hash.substr(0, 16);
        std::wstring fname = baseName + L".vsnap";
        fs::path snapPath = dir / fname;
        for (int seq = 1; fs::exists(snapPath, ec) && seq < 1000; ++seq) {
            fname = baseName + L"_" + std::to_wstring(seq) + L".vsnap";
            snapPath = dir / fname;
        }

        // Encrypt snapshot with DPAPI and write atomically
        if (!AtomicWriteBytes(snapPath, EncryptForVault(utf8))) {
            return false;
        }

        // Convert existing back to chronological (oldest-first), append new, and enforce retention limit
        std::reverse(existing.begin(), existing.end());
        RevisionEntry newest;
        newest.timestamp = ts;
        newest.trigger = trigger;
        newest.sha256 = hash;
        newest.bytes = utf8.size();
        newest.snapshotPath = snapPath;
        existing.push_back(std::move(newest));

        while (existing.size() > kMaxRevisionsPerDoc) {
            fs::remove(existing.front().snapshotPath, ec);
            existing.erase(existing.begin());
        }

        std::ostringstream idxBuf;
        for (const auto& e : existing) {
            idxBuf << EscapeField(ToUtf8(e.timestamp)) << '\t'
                   << EscapeField(ToUtf8(e.trigger)) << '\t'
                   << EscapeField(ToUtf8(e.sha256)) << '\t'
                   << e.bytes << '\t'
                   << EscapeField(ToUtf8(e.snapshotPath.filename().wstring())) << '\n';
        }
        if (!AtomicWriteBytes(dir / L"index.tsv", idxBuf.str())) {
            return false;
        }

        if (outTime) *outTime = ts;
        return true;
    }

    static std::wstring LoadSnapshot(const fs::path& snapPath) {
        std::ifstream ifs(snapPath, std::ios::binary);
        if (!ifs) return L"";
        std::string raw((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
        return FromUtf8(DecryptFromVault(raw));
    }

    // Simple line-level diff preview between historical snapshot and current text
    static std::wstring BuildLineDiff(const std::wstring& oldText, const std::wstring& newText) {
        auto splitLines = [](const std::wstring& s) {
            std::vector<std::wstring> lines;
            std::wstring cur;
            for (wchar_t ch : s) {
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
        };

        auto a = splitLines(oldText);
        auto b = splitLines(newText);
        size_t m = a.size(), n = b.size();
        if (m * n > 250000) {
            return L"[文件较大，直接展示历史快照全文]\r\n----------------------------------------\r\n" + oldText;
        }

        std::vector<std::vector<int>> dp(m + 1, std::vector<int>(n + 1, 0));
        for (size_t i = m; i-- > 0;) {
            for (size_t j = n; j-- > 0;) {
                if (a[i] == b[j]) dp[i][j] = 1 + dp[i + 1][j + 1];
                else dp[i][j] = std::max(dp[i + 1][j], dp[i][j + 1]);
            }
        }

        std::wostringstream out;
        size_t i = 0, j = 0;
        int added = 0, removed = 0;
        std::vector<std::wstring> diffLines;
        while (i < m && j < n) {
            if (a[i] == b[j]) {
                diffLines.push_back(L"  " + a[i]);
                ++i; ++j;
            } else if (dp[i + 1][j] >= dp[i][j + 1]) {
                diffLines.push_back(L"- " + a[i]);
                ++removed; ++i;
            } else {
                diffLines.push_back(L"+ " + b[j]);
                ++added; ++j;
            }
        }
        while (i < m) { diffLines.push_back(L"- " + a[i++]); ++removed; }
        while (j < n) { diffLines.push_back(L"+ " + b[j++]); ++added; }

        out << L"差异对比 (历史版本 -> 当前内容): -" << removed << L" 行 / +" << added << L" 行\r\n"
            << L"--------------------------------------------------\r\n";
        for (const auto& l : diffLines) out << l << L"\r\n";
        return out.str();
    }
};
