#pragma once
#include <windows.h>
#include <wincrypt.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#pragma comment(lib, "crypt32.lib")

struct VaultConfig {
    std::wstring serverUrl = L"http://127.0.0.1:8765";
    std::wstring username;
    std::wstring apiKey;
    std::wstring selectedRepo;
    std::wstring localFolder;
    int syncIntervalSec = 10;
    bool autoSync = true;
};

class ConfigStore {
public:
    static std::string ToUtf8(const std::wstring& w) {
        if (w.empty()) return {};
        int len = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
        std::string out(len, '\0');
        WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), len, nullptr, nullptr);
        return out;
    }

    static std::wstring FromUtf8(const std::string& s) {
        if (s.empty()) return {};
        int len = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
        std::wstring out(len, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), len);
        return out;
    }

    static bool Save(const std::filesystem::path& cfgPath, const VaultConfig& cfg) {
        std::error_code ec;
        std::filesystem::create_directories(cfgPath.parent_path(), ec);
        std::ofstream f(cfgPath, std::ios::binary | std::ios::trunc);
        if (!f) return false;

        f << "serverUrl=" << ToUtf8(cfg.serverUrl) << "\n"
          << "username=" << ToUtf8(cfg.username) << "\n"
          << "selectedRepo=" << ToUtf8(cfg.selectedRepo) << "\n"
          << "localFolder=" << ToUtf8(cfg.localFolder) << "\n"
          << "syncIntervalSec=" << cfg.syncIntervalSec << "\n"
          << "autoSync=" << (cfg.autoSync ? "1" : "0") << "\n"
          << "apiKeyHex=" << ProtectToHex(ToUtf8(cfg.apiKey)) << "\n";
        return true;
    }

    static VaultConfig Load(const std::filesystem::path& cfgPath) {
        VaultConfig cfg;
        std::ifstream f(cfgPath, std::ios::binary);
        if (!f) return cfg;

        std::string line;
        while (std::getline(f, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string k = line.substr(0, eq);
            std::string v = line.substr(eq + 1);
            if (k == "serverUrl") cfg.serverUrl = FromUtf8(v);
            else if (k == "username") cfg.username = FromUtf8(v);
            else if (k == "selectedRepo") cfg.selectedRepo = FromUtf8(v);
            else if (k == "localFolder") cfg.localFolder = FromUtf8(v);
            else if (k == "syncIntervalSec") {
                try { cfg.syncIntervalSec = std::max(3, std::stoi(v)); } catch (...) {}
            }
            else if (k == "autoSync") cfg.autoSync = (v == "1");
            else if (k == "apiKeyHex") cfg.apiKey = FromUtf8(UnprotectFromHex(v));
        }
        return cfg;
    }

private:
    static std::string ProtectToHex(const std::string& plain) {
        if (plain.empty()) return {};
        DATA_BLOB in{ static_cast<DWORD>(plain.size()), reinterpret_cast<BYTE*>(const_cast<char*>(plain.data())) };
        DATA_BLOB out{};
        if (!CryptProtectData(&in, L"NppVaultSync", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
            return {};
        }
        std::string hex;
        hex.reserve(out.cbData * 2);
        constexpr char kHex[] = "0123456789ABCDEF";
        for (DWORD i = 0; i < out.cbData; ++i) {
            hex.push_back(kHex[(out.pbData[i] >> 4) & 0xF]);
            hex.push_back(kHex[out.pbData[i] & 0xF]);
        }
        LocalFree(out.pbData);
        return hex;
    }

    static std::string UnprotectFromHex(const std::string& hex) {
        if (hex.size() < 2 || hex.size() % 2 != 0) return {};
        std::vector<BYTE> bytes(hex.size() / 2);
        auto hexVal = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'A' && c <= 'F') return c - 'A' + 10;
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            return -1;
        };
        for (size_t i = 0; i < bytes.size(); ++i) {
            int hi = hexVal(hex[2 * i]), lo = hexVal(hex[2 * i + 1]);
            if (hi < 0 || lo < 0) return {};
            bytes[i] = static_cast<BYTE>((hi << 4) | lo);
        }
        DATA_BLOB in{ static_cast<DWORD>(bytes.size()), bytes.data() };
        DATA_BLOB out{};
        if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) {
            return {};
        }
        std::string plain(reinterpret_cast<char*>(out.pbData), out.cbData);
        LocalFree(out.pbData);
        return plain;
    }
};
