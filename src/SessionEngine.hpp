#pragma once
#include "HistoryEngine.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

struct SavedTabInfo {
    std::wstring docKey;
    std::wstring filePath; // empty if untitled
    std::wstring title;
    bool dirty = false;
    std::wstring draftContent;
};

class SessionEngine {
public:
    static void SaveSession(const fs::path& baseDataDir, const std::vector<SavedTabInfo>& tabs, int activeIdx) {
        fs::path sessDir = baseDataDir / L"session";
        std::error_code ec;
        fs::create_directories(sessDir, ec);

        std::ostringstream idxBuf;
        idxBuf << activeIdx << '\n';
        for (size_t i = 0; i < tabs.size(); ++i) {
            const auto& t = tabs[i];
            std::wstring draftName = L"tab_" + std::to_wstring(i) + L".draft";
            std::string encrypted = HistoryEngine::EncryptForVault(HistoryEngine::ToUtf8(t.draftContent));
            HistoryEngine::AtomicWriteBytes(sessDir / draftName, encrypted);

            idxBuf << HistoryEngine::EscapeField(HistoryEngine::ToUtf8(t.docKey)) << '\t'
                   << HistoryEngine::EscapeField(HistoryEngine::ToUtf8(t.filePath)) << '\t'
                   << HistoryEngine::EscapeField(HistoryEngine::ToUtf8(t.title)) << '\t'
                   << (t.dirty ? "1" : "0") << '\t'
                   << HistoryEngine::EscapeField(HistoryEngine::ToUtf8(draftName)) << '\n';
        }
        HistoryEngine::AtomicWriteBytes(sessDir / L"session.tsv", idxBuf.str());

        // Clean up leftover old draft files beyond current tab count
        for (const auto& entry : fs::directory_iterator(sessDir, ec)) {
            if (entry.path().extension() == L".draft") {
                std::wstring stem = entry.path().stem().wstring();
                if (stem.rfind(L"tab_", 0) == 0) {
                    try {
                        size_t idx = std::stoull(stem.substr(4));
                        if (idx >= tabs.size()) fs::remove(entry.path(), ec);
                    } catch (...) {}
                }
            }
        }
    }

    static bool LoadSession(const fs::path& baseDataDir, std::vector<SavedTabInfo>& outTabs, int& outActiveIdx) {
        outTabs.clear();
        outActiveIdx = 0;
        fs::path sessDir = baseDataDir / L"session";
        fs::path idx = sessDir / L"session.tsv";
        if (!fs::exists(idx)) return false;

        std::ifstream ifs(idx, std::ios::binary);
        std::string line;
        if (std::getline(ifs, line)) {
            try { outActiveIdx = std::stoi(line); } catch (...) { outActiveIdx = 0; }
        }
        while (std::getline(ifs, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            std::vector<std::string> cols;
            std::stringstream ss(line);
            std::string item;
            while (std::getline(ss, item, '\t')) cols.push_back(item);
            if (cols.size() >= 5) {
                SavedTabInfo t;
                t.docKey = HistoryEngine::FromUtf8(HistoryEngine::UnescapeField(cols[0]));
                t.filePath = HistoryEngine::FromUtf8(HistoryEngine::UnescapeField(cols[1]));
                t.title = HistoryEngine::FromUtf8(HistoryEngine::UnescapeField(cols[2]));
                t.dirty = (cols[3] == "1");
                fs::path dp = sessDir / HistoryEngine::FromUtf8(HistoryEngine::UnescapeField(cols[4]));
                t.draftContent = HistoryEngine::LoadSnapshot(dp);
                outTabs.push_back(std::move(t));
            }
        }
        return !outTabs.empty();
    }
};
