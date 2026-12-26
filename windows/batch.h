#pragma once
#include "convert.h"
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <algorithm>
#include <set>
#include <vector>
#include <thread>
#include <atomic>
#include <string>
#include <memory>
using std::to_wstring;
using std::wstring;
using Paths = std::vector<fs::path>;
struct Settings {
    bool png = false, automatic = false;
    int quality = 100, location = 1;
    wstring name = L"cqdsraw";
    fs::path other;
    bool valid() const {
        if (location == 2)
            return !other.empty();
        if (location != 1)
            return true;
        if (name.empty() || name.back() == L'.' || name.back() == L' ' ||
            name.find_first_of(L"<>:\"/\\|?*") != wstring::npos)
            return false;
        wstring base = name.substr(0, name.find(L'.'));
        for (auto &c : base)
            c = towupper(c);
        return base != L"NUL" && base != L"CON" && base != L"PRN" && base != L"AUX" &&
               !(base.size() == 4 && (base.starts_with(L"COM") || base.starts_with(L"LPT")) &&
                 iswdigit(base[3]));
    }
};
struct Row {
    fs::path file, output;
    wstring error;
    uintmax_t bytes = 0;
};
struct Scan {
    std::vector<Row> rows;
    int skipped = 0;
};
inline Scan scan(const Paths &paths, std::set<wstring> seen) {
    Scan result;
    auto add = [&](fs::path file) {
        static const std::set<wstring> extensions = {L".arw", L".sr2", L".srf", L".cr2", L".cr3", L".crw",
                                                     L".nef", L".nrw", L".raw", L".rw2", L".raf", L".dng"};
        wstring ext = file.extension();
        for (auto &c : ext)
            c = towlower(c);
        if (!extensions.count(ext))
            return;
        std::error_code ec;
        auto key = fs::weakly_canonical(file, ec);
        if (ec || !fs::is_regular_file(key, ec)) {
            ++result.skipped;
            return;
        }
        auto size = fs::file_size(key, ec);
        if (ec) {
            ++result.skipped;
            return;
        }
        auto id = key.wstring();
        CharLowerBuffW(id.data(), (DWORD)id.size());
        if (seen.insert(id).second)
            result.rows.push_back({key, {}, {}, size});
    };
    for (auto &path : paths) {
        std::error_code ec;
        if (!fs::is_directory(path, ec)) {
            add(path);
            continue;
        }
        fs::recursive_directory_iterator it(path, fs::directory_options::skip_permission_denied, ec), end;
        while (it != end) {
            auto flags = GetFileAttributesW(it->path().c_str());
            if (flags == INVALID_FILE_ATTRIBUTES ||
                flags & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_SYSTEM))
                it.disable_recursion_pending();
            else if (!(flags & FILE_ATTRIBUTE_DIRECTORY))
                add(it->path());
            it.increment(ec);
            if (ec)
                ++result.skipped;
        }
    }
    std::sort(result.rows.begin(), result.rows.end(),
              [](auto &a, auto &b) { return StrCmpLogicalW(a.file.c_str(), b.file.c_str()) < 0; });
    return result;
}
inline Paths pick(HWND window, bool folder, bool multi, const wchar_t *title) {
    Paths result;
    IFileOpenDialog *dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))))
        return result;
    DWORD options = 0;
    dlg->GetOptions(&options);
    dlg->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | (multi ? FOS_ALLOWMULTISELECT : 0) |
                    (folder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
    dlg->SetTitle(title);
    if (!folder) {
        COMDLG_FILTERSPEC filter = {
            L"RAW 照片", L"*.arw;*.sr2;*.srf;*.cr2;*.cr3;*.crw;*.nef;*.nrw;*.rw2;*.raw;*.raf;*.dng"};
        dlg->SetFileTypes(1, &filter);
    }
    IShellItemArray *files = nullptr;
    if (SUCCEEDED(dlg->Show(window)) && SUCCEEDED(dlg->GetResults(&files))) {
        DWORD count = 0;
        files->GetCount(&count);
        for (DWORD i = 0; i < count; i++) {
            IShellItem *item = nullptr;
            if (SUCCEEDED(files->GetItemAt(i, &item))) {
                PWSTR text = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &text))) {
                    result.emplace_back(text);
                    CoTaskMemFree(text);
                }
                item->Release();
            }
        }
        files->Release();
    }
    dlg->Release();
    return result;
}
struct Result {
    int index;
    fs::path output;
    wstring error;
};
inline Result process(const fs::path &exe, int index, const fs::path &input, const Settings &opt,
                      std::atomic<bool> &stop) {
    Result r{index, {}, {}};
    auto fail = [&](wstring msg) {
        r.error = msg;
        return r;
    };
    fs::path folder = opt.location == 2 ? opt.other : input.parent_path();
    if (opt.location == 1) {
        folder /= opt.name;
        std::error_code ec;
        fs::create_directory(folder, ec);
        if (ec || (GetFileAttributesW(folder.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT))
            return fail(L"无法创建子文件夹");
    }
    const wstring ext = opt.png ? L".png" : L".jpg";
    GUID guid{};
    CoCreateGuid(&guid);
    wchar_t id[48]{};
    StringFromGUID2(guid, id, 48);
    fs::path temp = folder / (wstring(L".cqdsraw-") + id + ext);
    wstring args = L"\"" + exe.wstring() + L"\" --convert \"" + input.wstring() + L"\" \"" + temp.wstring() +
                   L"\" " + to_wstring(opt.quality);
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), args.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr,
                        &si, &pi))
        return fail(L"无法启动转换进程");
    CloseHandle(pi.hThread);
    while (WaitForSingleObject(pi.hProcess, 80) == WAIT_TIMEOUT) {
        if (stop) {
            TerminateProcess(pi.hProcess, 5);
            WaitForSingleObject(pi.hProcess, INFINITE);
            break;
        }
    }
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    if (code == 4)
        return fail(L"临时文件重名，请重试");
    struct Cleanup {
        fs::path p;
        ~Cleanup() { DeleteFileW(p.c_str()); }
    } cleanup{temp};
    if (stop)
        return r;
    if (code == 3)
        return fail(L"检查空间和写入权限");
    if (code != 0)
        return fail(L"无法解码，请检查机型或文件");
    for (int n = 0; !stop; ++n) {
        auto dest = folder / (input.stem().wstring() + (n ? L"_" + to_wstring(n) : L"") + ext);
        if (MoveFileW(temp.c_str(), dest.c_str())) {
            r.output = dest;
            return r;
        }
        DWORD err = GetLastError();
        if (err != ERROR_ALREADY_EXISTS && err != ERROR_FILE_EXISTS)
            return fail(L"无法保存文件");
    }
    return r;
}
