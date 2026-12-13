#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#pragma comment(lib, "bcrypt.lib")

struct HistoryEntry {
    std::string timestamp;
    std::string sha256;
    std::string relPath;
    std::filesystem::path snapshotFile;
};

class HistoryStore {
public:
    static std::string ComputeSha256(const std::string& data) {
        BCRYPT_ALG_HANDLE hAlg = nullptr;
        BCRYPT_HASH_HANDLE hHash = nullptr;
        if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return {};
        DWORD hashLen = 0, cbData = 0;
        BCryptGetProperty(hAlg, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hashLen), sizeof(hashLen), &cbData, 0);
        std::vector<BYTE> hash(hashLen);
        std::string hex;
        if (BCryptCreateHash(hAlg, &hHash, nullptr, 0, nullptr, 0, 0) == 0) {
            BCryptHashData(hHash, reinterpret_cast<PUCHAR>(const_cast<char*>(data.data())), static_cast<ULONG>(data.size()), 0);
            if (BCryptFinishHash(hHash, hash.data(), hashLen, 0) == 0) {
                constexpr char kHex[] = "0123456789abcdef";
                hex.reserve(hashLen * 2);
                for (BYTE b : hash) {
                    hex.push_back(kHex[(b >> 4) & 0xF]);
                    hex.push_back(kHex[b & 0xF]);
                }
            }
            BCryptDestroyHash(hHash);
        }
        BCryptCloseAlgorithmProvider(hAlg, 0);
        return hex;
    }

    static std::string NowTimestamp() {
        SYSTEMTIME st{};
        GetLocalTime(&st);
        char buf[32]{};
        std::snprintf(buf, sizeof(buf), "%04d%02d%02d_%02d%02d%02d",
                      st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        return buf;
    }

    static bool RecordSnapshotIfChanged(const std::filesystem::path& repoRoot,
                                        const std::filesystem::path& targetFile) {
        std::error_code ec;
        auto rel = std::filesystem::relative(targetFile, repoRoot, ec);
        if (ec || rel.empty() || rel.wstring().starts_with(L"..") || rel.wstring().starts_with(L".npp_history")) {
            return false;
        }
        std::ifstream in(targetFile, std::ios::binary);
        if (!in) return false;
        std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::string sha = ComputeSha256(content);
        if (sha.empty()) return false;

        auto existing = ListHistory(repoRoot, targetFile);
        if (!existing.empty() && existing.back().sha256 == sha) {
            return false;
        }

        std::filesystem::path histDir = repoRoot / L".npp_history" / L"blobs";
        std::filesystem::create_directories(histDir, ec);

        std::string ts = NowTimestamp();
        std::filesystem::path blobPath = histDir / (ts + "_" + sha.substr(0, 12) + ".bak");
        {
            std::ofstream out(blobPath, std::ios::binary | std::ios::trunc);
            if (!out) return false;
            out.write(content.data(), static_cast<std::streamsize>(content.size()));
        }

        std::ofstream idx(repoRoot / L".npp_history" / L"index.tsv", std::ios::binary | std::ios::app);
        if (!idx) return false;
        auto u8 = rel.generic_u8string();
        std::string relUtf8(reinterpret_cast<const char*>(u8.data()), u8.size());
        idx << ts << "\t" << sha << "\t" << relUtf8 << "\t" << blobPath.filename().string() << "\n";
        return true;
    }

    static std::vector<HistoryEntry> ListHistory(const std::filesystem::path& repoRoot,
                                                 const std::filesystem::path& targetFile) {
        std::vector<HistoryEntry> result;
        std::error_code ec;
        auto rel = std::filesystem::relative(targetFile, repoRoot, ec);
        if (ec) return result;

        auto u8 = rel.generic_u8string();
        std::string targetRel(reinterpret_cast<const char*>(u8.data()), u8.size());

        std::ifstream idx(repoRoot / L".npp_history" / L"index.tsv", std::ios::binary);
        if (!idx) return result;

        std::string line;
        while (std::getline(idx, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::stringstream ss(line);
            std::string ts, sha, relPath, blobName;
            if (std::getline(ss, ts, '\t') && std::getline(ss, sha, '\t') &&
                std::getline(ss, relPath, '\t') && std::getline(ss, blobName, '\t')) {
                if (relPath == targetRel) {
                    result.push_back({ ts, sha, relPath, repoRoot / L".npp_history" / L"blobs" / blobName });
                }
            }
        }
        return result;
    }

    static bool RestoreSnapshot(const HistoryEntry& entry, const std::filesystem::path& targetFile) {
        std::error_code ec;
        return std::filesystem::copy_file(entry.snapshotFile, targetFile,
                                          std::filesystem::copy_options::overwrite_existing, ec);
    }
};
