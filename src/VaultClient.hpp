#pragma once
#include <windows.h>
#include <winhttp.h>
#include <sstream>
#include <string>
#include <vector>
#include "ConfigStore.hpp"

#pragma comment(lib, "winhttp.lib")

struct RemoteDocMeta {
    std::string relPath;
    std::string sha256;
    long long mtime = 0;
};

class ScopedWinHttp {
public:
    explicit ScopedWinHttp(HINTERNET h = nullptr) : h_(h) {}
    ~ScopedWinHttp() { if (h_) WinHttpCloseHandle(h_); }
    ScopedWinHttp(const ScopedWinHttp&) = delete;
    ScopedWinHttp& operator=(const ScopedWinHttp&) = delete;
    HINTERNET get() const { return h_; }
    explicit operator bool() const { return h_ != nullptr; }
private:
    HINTERNET h_;
};

class VaultClient {
public:
    static bool HttpRequest(const std::wstring& baseUrl,
                            const std::wstring& method,
                            const std::wstring& pathAndQuery,
                            const std::wstring& bearerToken,
                            const std::string& body,
                            DWORD& outStatus,
                            std::string& outResp) {
        outStatus = 0;
        outResp.clear();

        URL_COMPONENTS uc{};
        uc.dwStructSize = sizeof(uc);
        wchar_t host[256]{};
        wchar_t basePath[512]{};
        uc.lpszHostName = host; uc.dwHostNameLength = _countof(host);
        uc.lpszUrlPath = basePath; uc.dwUrlPathLength = _countof(basePath);
        if (!WinHttpCrackUrl(baseUrl.c_str(), 0, 0, &uc)) return false;

        ScopedWinHttp session(WinHttpOpen(L"NppVaultSync/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                          WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
        if (!session) return false;

        ScopedWinHttp conn(WinHttpConnect(session.get(), host, uc.nPort, 0));
        if (!conn) return false;

        DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
        std::wstring fullPath = std::wstring(basePath);
        if (!fullPath.empty() && fullPath.back() == L'/') fullPath.pop_back();
        fullPath += pathAndQuery;

        ScopedWinHttp req(WinHttpOpenRequest(conn.get(), method.c_str(), fullPath.c_str(),
                                             nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags));
        if (!req) return false;

        std::wstring headers = L"Content-Type: application/octet-stream\r\n";
        if (!bearerToken.empty()) {
            headers += L"Authorization: Bearer " + bearerToken + L"\r\n";
        }
        WinHttpAddRequestHeaders(req.get(), headers.c_str(), static_cast<DWORD>(headers.size()), WINHTTP_ADDREQ_FLAG_ADD);

        LPVOID bodyPtr = body.empty() ? WINHTTP_NO_REQUEST_DATA : const_cast<char*>(body.data());
        if (!WinHttpSendRequest(req.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                bodyPtr, static_cast<DWORD>(body.size()),
                                static_cast<DWORD>(body.size()), 0)) {
            return false;
        }
        if (!WinHttpReceiveResponse(req.get(), nullptr)) return false;

        DWORD statusSize = sizeof(outStatus);
        WinHttpQueryHeaders(req.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &outStatus, &statusSize, WINHTTP_NO_HEADER_INDEX);

        DWORD avail = 0;
        while (WinHttpQueryDataAvailable(req.get(), &avail) && avail > 0) {
            std::string chunk(avail, '\0');
            DWORD read = 0;
            if (WinHttpReadData(req.get(), chunk.data(), avail, &read)) {
                chunk.resize(read);
                outResp.append(chunk);
            }
        }
        return true;
    }

    static bool VerifyAndListRepos(const VaultConfig& cfg, std::vector<std::wstring>& outRepos) {
        outRepos.clear();
        DWORD status = 0;
        std::string resp;
        std::string authPayload = ConfigStore::ToUtf8(cfg.username) + "\n" + ConfigStore::ToUtf8(cfg.apiKey);
        if (!HttpRequest(cfg.serverUrl, L"POST", L"/api/repos", cfg.apiKey, authPayload, status, resp)) {
            return false;
        }
        if (status != 200) return false;
        std::stringstream ss(resp);
        std::string line;
        while (std::getline(ss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) outRepos.push_back(ConfigStore::FromUtf8(line));
        }
        return true;
    }

    static bool ListRemoteDocs(const VaultConfig& cfg, std::vector<RemoteDocMeta>& outDocs) {
        outDocs.clear();
        DWORD status = 0;
        std::string resp;
        std::wstring path = L"/api/docs?repo=" + UrlEncode(cfg.selectedRepo) + L"&user=" + UrlEncode(cfg.username);
        if (!HttpRequest(cfg.serverUrl, L"GET", path, cfg.apiKey, {}, status, resp) || status != 200) {
            return false;
        }
        std::stringstream ss(resp);
        std::string line;
        while (std::getline(ss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::stringstream ls(line);
            RemoteDocMeta m;
            std::string mtimeStr;
            if (std::getline(ls, m.relPath, '\t') && std::getline(ls, m.sha256, '\t') && std::getline(ls, mtimeStr, '\t')) {
                try { m.mtime = std::stoll(mtimeStr); } catch (...) {}
                outDocs.push_back(std::move(m));
            }
        }
        return true;
    }

    static bool DownloadDoc(const VaultConfig& cfg, const std::string& relPath, std::string& outContent) {
        DWORD status = 0;
        std::wstring path = L"/api/doc?repo=" + UrlEncode(cfg.selectedRepo) +
                            L"&user=" + UrlEncode(cfg.username) +
                            L"&path=" + UrlEncode(ConfigStore::FromUtf8(relPath));
        return HttpRequest(cfg.serverUrl, L"GET", path, cfg.apiKey, {}, status, outContent) && status == 200;
    }

    static bool UploadDoc(const VaultConfig& cfg, const std::string& relPath, const std::string& content) {
        DWORD status = 0;
        std::string resp;
        std::wstring path = L"/api/doc?repo=" + UrlEncode(cfg.selectedRepo) +
                            L"&user=" + UrlEncode(cfg.username) +
                            L"&path=" + UrlEncode(ConfigStore::FromUtf8(relPath));
        return HttpRequest(cfg.serverUrl, L"PUT", path, cfg.apiKey, content, status, resp) && status == 200;
    }

private:
    static std::wstring UrlEncode(const std::wstring& w) {
        std::string u8 = ConfigStore::ToUtf8(w);
        std::wstring out;
        constexpr wchar_t kHex[] = L"0123456789ABCDEF";
        for (unsigned char c : u8) {
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                c == '-' || c == '_' || c == '.' || c == '~') {
                out.push_back(static_cast<wchar_t>(c));
            } else {
                out.push_back(L'%');
                out.push_back(kHex[(c >> 4) & 0xF]);
                out.push_back(kHex[c & 0xF]);
            }
        }
        return out;
    }
};
