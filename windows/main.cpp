#include <cmath>
#include <winsock2.h>
#include "ui.h"

namespace {
HWND window, quality, nameBox;
HFONT editorFont;
HBRUSH editorBg;
fs::path exe, last;
Settings opt;
std::vector<Row> rows;
std::vector<Hit> hits;
Picture art, logo;
std::map<fs::path, Picture> thumbs;
std::atomic<bool> stop = false, quitThumbs = false;
std::thread loader;
float scale = 1;
int width = 1040, height = 700, first = 0, count = 0, total = 0, bad = 0, active = -1;
bool running = false, scanning = false, sliding = false, updating = false, closing = false;
wstring message;
bool busy() {
    return running || scanning;
}
int sidebar() {
    return width - 308;
}
int visible() {
    return std::max(1, (height - 174) / 70);
}
void redraw() {
    InvalidateRect(window, nullptr, FALSE);
}
int px(int i) {
    return int(i * scale + 0.5f);
}
int bottom() {
    return height - 68;
}
void layout() {
    if (!quality)
        return;
    int x = sidebar();
    MoveWindow(quality, px(x + 211), px(209), px(44), px(23), TRUE);
    MoveWindow(nameBox, px(x + 57), px(419), px(215), px(22), TRUE);
    ShowWindow(quality, opt.png ? SW_HIDE : SW_SHOWNA);
    ShowWindow(nameBox, opt.location == 1 ? SW_SHOWNA : SW_HIDE);
    EnableWindow(quality, !busy());
    EnableWindow(nameBox, !busy());
}
void setQuality(int n) {
    opt.quality = std::clamp(n, 0, 100);
    updating = true;
    SetWindowTextW(quality, to_wstring(opt.quality).c_str());
    updating = false;
    redraw();
}
void setFont() {
    auto f = CreateFontW(-px(14), 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0,
                         CLEARTYPE_QUALITY, 0, L"Microsoft YaHei UI");
    SendMessageW(quality, WM_SETFONT, (WPARAM)f, TRUE);
    SendMessageW(nameBox, WM_SETFONT, (WPARAM)f, TRUE);
    if (editorFont)
        DeleteObject(editorFont);
    editorFont = f;
}
void draw(Canvas &c) {
    hits.clear();
    int side = sidebar(), x = side + 22, w = 264;
    c.g.Clear(rgb(bg));
    c.box(side, 0, 308, height, panel);
    c.box(0, 0, width, 55, panel);
    c.box(0, 54, width, 1, edge);
    c.box(side, 55, 1, height - 55, edge);
    c.image(logo, 23, 13, 28, 28);
    c.label(L"cqdsraw", 60, 6, 175, 40, 22, text, true);
    auto hot = [&](Action action, int a, int b, int W, int H, int index = 0) {
        if (!busy() || (action == Export && running) || action == Help || action == Up || action == Down ||
            action == Scroll)
            hits.push_back({{a, b, a + W, b + H}, action, index});
    };
    auto button = [&](Action action, wstring t, int a, int b, int W, int H, bool primary = false,
                      bool enabled = true) {
        c.box(a, b, W, H, enabled ? (primary ? accent : field) : 0x335d56, 9);
        c.label(t, a, b, W, H, 14, primary ? ink : text, true, 1);
        if (enabled)
            hot(action, a, b, W, H);
    };
    c.label(L"使用说明", width - 112, 0, 90, 54, 13, muted, false, 2);
    hot(Help, width - 112, 0, 90, 54);
    c.label(L"照片队列", 22, 55, 103, 62, 18, text, true);
    c.box(120, 75, 55, 23, field, 11);
    c.label(to_wstring(rows.size()), 120, 75, 55, 23, 12, muted, true, 1);
    if (rows.empty()) {
        c.box(24, 117, side - 48, height - 169, 0x191e22, 16);
        c.box(24, 117, side - 48, height - 169, edge, 16, true);
        int mid = side / 2, y = (height + 65) / 2 - 165;
        c.image(art, mid - 109, y, 218, 154);
        c.label(L"拖入 RAW 照片或文件夹", 35, y + 159, side - 70, 39, 23, text, true, 1);
        c.label(L"支持批量转换，自动扫描子文件夹", 35, y + 202, side - 70, 23, 14, muted, false, 1);
        button(AddFiles, L"＋  添加照片", mid - 139, y + 247, 132, 41, true);
        button(AddDirs, L"添加文件夹", mid + 7, y + 247, 132, 41);
        const wchar_t *brands[] = {L"索尼", L"佳能", L"尼康", L"松下", L"富士", L"大疆"};
        const wchar_t *types[] = {L"ARW", L"CR2 / CR3", L"NEF", L"RW2", L"RAF", L"DNG"};
        for (int k = 0; k < 6; ++k) {
            int col = (side - 80) / 6;
            c.label(brands[k], 40 + k * col, height - 119, col, 22, 13, muted, true, 1);
            c.label(types[k], 40 + k * col, height - 96, col, 20, 11, muted, false, 1);
        }
    } else {
        c.label(L"＋ 添加照片", side - 297, 55, 100, 62, 14, accent, false, 1);
        hot(AddFiles, side - 297, 66, 100, 40);
        c.label(L"添加文件夹", side - 192, 55, 95, 62, 14, accent, false, 1);
        hot(AddDirs, side - 192, 66, 95, 40);
        c.label(L"清空", side - 84, 55, 60, 62, 14, muted, false, 1);
        hot(Clear, side - 84, 66, 60, 40);
        first = std::clamp(first, 0, std::max(0, (int)rows.size() - visible()));
        int end = std::min((int)rows.size(), first + visible());
        c.box(22, 117, side - 48, 70 * (end - first), 0x191e22, 12);
        for (int i = first; i < end; ++i) {
            auto &row = rows[i];
            int y = 117 + (i - first) * 70;
            c.box(35, y + 10, 72, 50, bg, 6);
            if (thumbs.count(row.file) && thumbs[row.file])
                c.image(thumbs[row.file], 35, y + 10, 72, 50);
            else
                c.label(row.file.extension().wstring(), 35, y + 10, 72, 50, 12, muted, true, 1);
            c.label(row.file.filename(), 121, y + 9, side - 350, 26, 14, text, true);
            wchar_t size[48];
            swprintf(size, 48, L"%.1f MB   ·   ", row.bytes / 1048576.0);
            c.label(size + row.file.parent_path().filename().wstring(), 121, y + 35, side - 350, 23, 12,
                    muted);
            wstring status = i == active          ? L"转换中…"
                             : !row.error.empty() ? row.error
                             : row.output.empty() ? L"待导出"
                                                  : L"已导出  ›";
            c.label(status, side - 235, y, 156, 70, 12,
                    !row.error.empty()                  ? warn
                    : row.output.empty() && i != active ? muted
                                                        : accent,
                    false, 2);
            if (!row.output.empty())
                hot(Show, side - 230, y, 152, 70, i);
            c.label(L"×", side - 71, y, 36, 70, 19, muted, false, 1);
            hot(Remove, side - 71, y + 12, 36, 46, i);
            if (i + 1 < end)
                c.box(34, y + 69, side - 75, 1, edge);
        }
        if ((int)rows.size() > visible()) {
            int track = visible() * 70;
            int len = std::max(18, track * visible() / (int)rows.size());
            c.box(side - 18, 117, 5, track, edge, 2);
            c.box(side - 18, 117 + (track - len) * first / ((int)rows.size() - visible()), 5, len, muted, 2);
            hot(Scroll, side - 25, 117, 22, track);
        }
    }
    if (running) {
        c.box(24, height - 20, side - 48, 4, edge, 2);
        c.box(24, height - 20, (side - 48) * count / std::max(1, total), 4, accent);
    }
    wstring summary =
        scanning  ? L"正在扫描照片…"
        : running ? (L"正在导出  " + to_wstring(std::min(count + 1, total)) + L" / " + to_wstring(total))
        : !message.empty() ? message
        : rows.empty()     ? L"本地处理，保留 RAW 原片"
                           : L"共 " + to_wstring(rows.size()) + L" 张    ·    可继续拖入照片或文件夹";
    c.label(summary, 24, height - 52, side - 222, 44, 13, muted);
    if (!busy() && !last.empty()) {
        c.label(L"查看文件", side - 105, height - 52, 80, 44, 13, accent, false, 1);
        hot(Reveal, side - 105, height - 52, 80, 44);
    }
    if (!busy() && std::any_of(rows.begin(), rows.end(), [](auto &r) { return !r.error.empty(); })) {
        c.label(L"重试失败项", side - 201, height - 52, 91, 44, 13, accent, false, 1);
        hot(Retry, side - 201, height - 52, 91, 44);
    }
    c.label(L"导出设置", x, 55, w, 62, 18, text, true);
    c.label(L"恢复默认", x + 170, 55, 94, 62, 12, muted, false, 2);
    hot(Reset, x + 170, 66, 94, 40);
    c.label(L"导出格式", x, 109, w, 30, 14);
    for (int k = 0; k < 2; k++) {
        int a = x + 136 * k;
        c.box(a, 145, 128, 39, opt.png == k ? 0x234440 : field, 8);
        if (opt.png == k)
            c.box(a, 145, 128, 39, 0x498977, 8, true);
        c.label(k ? L"PNG" : L"JPG", a, 145, 128, 39, 14, opt.png == k ? accent : muted, true, 1);
        hot(k ? Png : Jpg, a, 145, 128, 39);
    }
    c.label(L"导出质量", x, 200, 130, 36);
    if (opt.png) {
        c.label(L"16 位无损", x + 140, 200, 124, 36, 14, accent, true, 2);
        c.label(L"保留显影后的色彩细节，文件较大。", x, 239, w, 36, 13, muted);
    } else {
        c.box(x + 186, 203, 78, 30, field, 6);
        c.label(L"%", x + 239, 203, 24, 30, 14, accent);
        c.box(x + 7, 251, 250, 5, edge, 2);
        int t = (opt.quality * 250 + 50) / 100;
        c.box(x + 7, 251, t, 5, accent);
        c.box(x + t - 1, 245, 17, 17, text, 8);
        hot(Slide, x - 3, 239, w + 6, 29);
        c.label(L"较小文件", x, 266, 104, 23, 12, muted);
        c.label(L"最佳画质", x + 158, 266, 106, 23, 12, muted, false, 2);
    }
    c.box(x, 302, w, 1, edge);
    c.label(L"导出位置", x, 312, w, 30, 14);
    int y = 347;
    for (int k = 0; k < 3; k++) {
        bool on = opt.location == k;
        c.box(x + 2, y + 9, 15, 15, on ? accent : muted, 7, true);
        if (on)
            c.box(x + 6, y + 13, 7, 7, accent, 3);
        c.label(k == 0 ? L"原目录" : k == 1 ? L"在原目录下新建文件夹" : L"其他位置", x + 26, y, 238, 33);
        hot(Action(Here + k), x, y, w, 33);
        y += 33;
        if (on && k == 1) {
            c.box(x + 26, y, 238, 34, field, 7);
            y += 40;
        }
        if (on && k == 2) {
            c.box(x + 26, y, 238, 34, field, 7);
            c.label(opt.other.filename().empty() ? opt.other.wstring() : opt.other.filename().wstring(),
                    x + 34, y, 165, 34, 13);
            c.label(L"更改", x + 201, y, 56, 34, 13, accent, false, 1);
            hot(Choose, x + 26, y, 238, 34);
            y += 40;
        }
    }
    int bottomY = bottom();
    c.box(x, bottomY - 88, w, 1, edge);
    c.label(L"导入后自动导出", x, bottomY - 81, w, 35, 14);
    c.box(x + 220, bottomY - 74, 43, 22, opt.automatic ? accent : 0x464d54, 11);
    c.box(x + (opt.automatic ? 244 : 223), bottomY - 71, 16, 16, opt.automatic ? ink : text, 8);
    hot(Auto, x, bottomY - 81, w, 35);
    c.label(opt.valid() ? L"原尺寸导出  ·  同名文件自动编号" : L"请输入有效的文件夹名称", x, bottomY - 43, w,
            36, 12, opt.valid() ? muted : warn);
    button(Export,
           running        ? (stop ? L"正在停止…" : L"停止导出")
           : rows.empty() ? L"开始导出"
                          : L"导出全部  (" + to_wstring(rows.size()) + L")",
           x, bottomY, w, 45, true, running || (!scanning && !rows.empty() && opt.valid()));
}

void start(int begin = 0, bool retry = false) {
    if (busy() || !opt.valid() || rows.empty())
        return;
    std::vector<std::pair<int, fs::path>> jobs;
    for (int i = begin; i < (int)rows.size(); ++i) {
        if (retry && rows[i].error.empty())
            continue;
        jobs.emplace_back(i, rows[i].file);
        rows[i].output.clear();
        rows[i].error.clear();
    }
    if (jobs.empty())
        return;
    last.clear();
    stop = false;
    running = true;
    count = bad = 0;
    total = (int)jobs.size();
    active = jobs.front().first;
    first = active;
    message.clear();
    layout();
    redraw();
    std::thread([jobs = std::move(jobs), settings = opt] {
        for (auto &[index, file] : jobs) {
            if (stop)
                break;
            PostMessageW(window, Progress, index, 0);
            Result result{index, {}, {}};
            try {
                result = process(exe, index, file, settings, stop);
            } catch (...) {
                result.error = L"转换失败";
            }
            if (!result.output.empty() || !result.error.empty())
                PostMessageW(window, Progress, index, (LPARAM) new Result(std::move(result)));
        }
        PostMessageW(window, Done, 0, 0);
    }).detach();
}
void add(Paths paths) {
    if (busy() || paths.empty())
        return;
    scanning = true;
    message.clear();
    layout();
    redraw();
    std::set<wstring> seen;
    for (auto &r : rows) {
        auto key = r.file.wstring();
        CharLowerBuffW(key.data(), (DWORD)key.size());
        seen.insert(key);
    }
    std::thread([paths = std::move(paths), seen = std::move(seen)] {
        auto s = new Scan;
        try {
            *s = scan(paths, seen);
        } catch (...) {
            ++s->skipped;
        }
        PostMessageW(window, Scanned, 0, (LPARAM)s);
    }).detach();
}
void loadThumbs() {
    quitThumbs = true;
    if (loader.joinable())
        loader.join();
    quitThumbs = false;
    Paths files;
    for (auto &r : rows)
        if (!thumbs.count(r.file))
            files.push_back(r.file);
    loader = std::thread([files = std::move(files)] {
        for (auto &f : files) {
            if (quitThumbs)
                return;
            auto t = new Thumb{f, preview(f)};
            if (quitThumbs || !PostMessageW(window, Thumbnail, 0, (LPARAM)t))
                delete t;
        }
    });
}
void reveal(fs::path path) {
    if (!path.empty()) {
        auto pid = ILCreateFromPathW(path.c_str());
        if (pid) {
            SHOpenFolderAndSelectItems(pid, 0, nullptr, 0);
            ILFree(pid);
        }
    }
}
void doAction(Action a, int i, int x, int y) {
    if (busy() && a != Help && a != Scroll && !(running && a == Export))
        return;
    switch (a) {
    case AddFiles:
        add(pick(window, false, true, L"添加 RAW 照片"));
        break;
    case AddDirs:
        add(pick(window, true, true, L"添加文件夹（含子文件夹）"));
        break;
    case Clear:
        quitThumbs = true;
        rows.clear();
        thumbs.clear();
        last.clear();
        message.clear();
        first = 0;
        break;
    case Remove:
        if (i >= 0 && i < (int)rows.size()) {
            thumbs.erase(rows[i].file);
            rows.erase(rows.begin() + i);
            message.clear();
            last.clear();
        }
        break;
    case Reveal:
        reveal(last);
        break;
    case Show:
        if (i >= 0 && i < (int)rows.size())
            reveal(rows[i].output);
        break;
    case Reset:
        opt = {};
        setQuality(100);
        SetWindowTextW(nameBox, L"cqdsraw");
        break;
    case Jpg:
    case Png:
        opt.png = a == Png;
        break;
    case Slide:
        sliding = true;
        SetCapture(window);
        setQuality(int(std::round((x - sidebar() - 29) / 2.5)));
        break;
    case Here:
    case Sub:
        opt.location = a - Here;
        break;
    case Elsewhere:
    case Choose: {
        if (a == Elsewhere && !opt.other.empty()) {
            opt.location = 2;
            break;
        }
        auto dest = pick(window, true, false, L"选择导出位置");
        if (!dest.empty()) {
            opt.location = 2;
            opt.other = dest.front();
        }
        break;
    }
    case Auto:
        opt.automatic = !opt.automatic;
        break;
    case Retry:
        start(0, true);
        break;
    case Export:
        if (running)
            stop = true;
        else
            start();
        break;
    case Scroll:
        first = std::max(0, (y - 117) * (int)rows.size() / (visible() * 70) - visible() / 2);
        break;
    case Help:
        MessageBoxW(window,
                    L"拖入照片或文件夹，或按 Ctrl+O 选择照片、Ctrl+Shift+O 选择文件夹。\n按 Ctrl+E "
                    L"导出全部。开启自动导出后，只会自动处理新加入的照片。\n\nJPG 可选 0–100%，默认 "
                    L"100%，仍为有损格式。PNG 保存 16 位无损显影结果。\n按原尺寸输出 "
                    L"sRGB，不修改原片。遇到重名会添加编号。\n\n内置 LibRaw 0.22.3，具体兼容性取决于机型和 "
                    L"RAW 压缩方式。\n点“已导出”可显示文件。清空队列不会删除照片。",
                    L"cqdsraw 1.0  ·  使用说明", MB_OK | MB_ICONINFORMATION);
        break;
    default:
        break;
    }
    layout();
    redraw();
}
LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        window = hwnd;
        scale = GetDpiForWindow(hwnd) / 96.f;
        editorBg = CreateSolidBrush(RGB(43, 48, 53));
        auto edit = [&](DWORD style, const wchar_t *value) {
            return CreateWindowExW(0, L"EDIT", value,
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | style, 0, 0, 1, 1,
                                   hwnd, nullptr, nullptr, nullptr);
        };
        quality = edit(ES_RIGHT | ES_NUMBER, L"100");
        nameBox = edit(ES_LEFT, L"cqdsraw");
        SendMessageW(quality, EM_SETLIMITTEXT, 3, 0);
        SendMessageW(nameBox, EM_SETLIMITTEXT, 180, 0);
        setFont();
        BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
        DragAcceptFiles(hwnd, TRUE);
        return 0;
    }
    case WM_GETMINMAXINFO: {
        auto p = (MINMAXINFO *)lp;
        p->ptMinTrackSize = {px(910), px(690)};
        return 0;
    }
    case WM_DPICHANGED: {
        scale = HIWORD(wp) / 96.f;
        auto r = (RECT *)lp;
        setFont();
        SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        layout();
        redraw();
        return 0;
    }
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) {
            width = int(LOWORD(lp) / scale);
            height = int(HIWORD(lp) / scale);
            layout();
            redraw();
        }
        return 0;
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        SetTextColor(dc, (HWND)lp == quality ? RGB(102, 230, 201) : RGB(239, 243, 244));
        SetBkColor(dc, RGB(43, 48, 53));
        return (LRESULT)editorBg;
    }
    case WM_COMMAND:
        if (!updating && HIWORD(wp) == EN_CHANGE) {
            wchar_t buf[256]{};
            GetWindowTextW((HWND)lp, buf, 256);
            if ((HWND)lp == quality) {
                opt.quality = std::clamp(_wtoi(buf), 0, 100);
                if (*buf && (wcsspn(buf, L"0123456789") != wcslen(buf) || _wtoi(buf) > 100))
                    setQuality(opt.quality);
            } else if ((HWND)lp == nameBox)
                opt.name = buf;
            redraw();
        }
        if (HIWORD(wp) == EN_KILLFOCUS && (HWND)lp == quality)
            setQuality(opt.quality);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        auto dc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        if (rc.right && rc.bottom) {
            gd::Bitmap bmp(rc.right, rc.bottom, PixelFormat32bppPARGB);
            {
                Canvas canvas(&bmp, scale);
                draw(canvas);
            }
            gd::Graphics(dc).DrawImage(&bmp, 0, 0, rc.right, rc.bottom);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DROPFILES: {
        auto drop = (HDROP)wp;
        UINT n = DragQueryFileW(drop, 0xffffffff, nullptr, 0);
        Paths paths;
        for (UINT i = 0; i < n; ++i) {
            std::vector<wchar_t> path(DragQueryFileW(drop, i, nullptr, 0) + 1);
            DragQueryFileW(drop, i, path.data(), (UINT)path.size());
            paths.emplace_back(path.data());
        }
        DragFinish(drop);
        add(paths);
        return 0;
    }
    case Scanned: {
        std::unique_ptr<Scan> result((Scan *)lp);
        scanning = false;
        if (closing) {
            DestroyWindow(hwnd);
            return 0;
        }
        auto old = rows.size();
        for (auto &r : result->rows)
            rows.push_back(std::move(r));
        if (result->skipped)
            message = L"部分项目无法读取，请检查权限";
        else if (old == rows.size())
            message = L"未发现新的 RAW 照片，已跳过重复或不支持的文件";
        if (old != rows.size()) {
            loadThumbs();
            if (opt.automatic)
                start((int)old);
        }
        layout();
        redraw();
        return 0;
    }
    case Thumbnail: {
        std::unique_ptr<Thumb> thumb((Thumb *)lp);
        if (!rows.empty())
            thumbs[thumb->path] = std::move(thumb->image);
        redraw();
        return 0;
    }
    case Progress:
        if (lp) {
            std::unique_ptr<Result> r((Result *)lp);
            rows[r->index].output = r->output;
            rows[r->index].error = r->error;
            if (!r->error.empty())
                ++bad;
            else
                last = r->output;
            count++;
            active = -1;
        } else {
            active = (int)wp;
            if (active < first || active >= first + visible())
                first = active;
        }
        redraw();
        return 0;
    case Done:
        active = -1;
        running = false;
        message =
            (stop ? L"已停止" : L"导出完成") + wstring(L"  ·  成功 ") + to_wstring(count - bad) + L" 张";
        if (bad)
            message += L"  ·  失败 " + to_wstring(bad) + L" 张";
        layout();
        redraw();
        if (closing)
            DestroyWindow(hwnd);
        return 0;
    case WM_MOUSEWHEEL:
        first -= GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA * 3;
        redraw();
        return 0;
    case WM_LBUTTONDOWN: {
        SetFocus(hwnd);
        POINT p{(LONG)(GET_X_LPARAM(lp) / scale), (LONG)(GET_Y_LPARAM(lp) / scale)};
        for (auto h : hits)
            if (PtInRect(&h.r, p)) {
                doAction(h.what, h.i, p.x, p.y);
                break;
            }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (sliding)
            setQuality(int(std::round((GET_X_LPARAM(lp) / scale - sidebar() - 29) / 2.5)));
        return 0;
    case WM_LBUTTONUP:
        if (sliding) {
            sliding = false;
            ReleaseCapture();
        }
        return 0;
    case WM_CAPTURECHANGED:
        sliding = false;
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
            POINT p;
            GetCursorPos(&p);
            ScreenToClient(hwnd, &p);
            p.x = LONG(p.x / scale);
            p.y = LONG(p.y / scale);
            for (auto h : hits)
                if (PtInRect(&h.r, p)) {
                    SetCursor(LoadCursor(nullptr, IDC_HAND));
                    return TRUE;
                }
        }
        break;
    case WM_CLOSE:
        if (busy()) {
            if (MessageBoxW(hwnd, L"停止当前任务并退出？已导出的照片会保留。", L"cqdsraw",
                            MB_YESNO | MB_DEFBUTTON2) == IDYES) {
                if (!busy())
                    DestroyWindow(hwnd);
                else {
                    closing = true;
                    stop = true;
                }
            }
        } else
            DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        quitThumbs = true;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
} // namespace
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    int argc = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argc > 1 && wstring(argv[1]) == L"--convert") {
        SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
        if (argc != 5 || !*argv[4] || wcslen(argv[4]) > 3 ||
            wcsspn(argv[4], L"0123456789") != wcslen(argv[4]))
            return 1;
        return convert(argv[2], argv[3], _wtoi(argv[4]));
    }
    wchar_t path[32768];
    GetModuleFileNameW(nullptr, path, 32768);
    exe = path;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ULONG_PTR token{};
    gd::GdiplusStartupInput startup;
    gd::GdiplusStartup(&token, &startup, nullptr);
    art = resource(10);
    logo = resource(11);
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"cqdsraw.main";
    RegisterClassW(&wc);
    scale = GetDpiForSystem() / 96.f;
    RECT desktop{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &desktop, 0);
    int W = std::min(px(1056), int(desktop.right - desktop.left));
    int H = std::min(px(746), int(desktop.bottom - desktop.top));
    HWND h = CreateWindowExW(0, wc.lpszClassName, L"cqdsraw", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             desktop.left + (desktop.right - desktop.left - W) / 2,
                             desktop.top + (desktop.bottom - desktop.top - H) / 2, W, H, nullptr, nullptr,
                             instance, nullptr);
    if (!h)
        return 1;
    ShowWindow(h, show);
    UpdateWindow(h);
    if (argc > 1)
        add(Paths(argv + 1, argv + argc));
    LocalFree(argv);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (m.message == WM_KEYDOWN) {
            if (m.wParam == VK_RETURN) {
                SetFocus(h);
                continue;
            }
            if (m.wParam == VK_F1) {
                doAction(Help, 0, 0, 0);
                continue;
            }
            if (GetKeyState(VK_CONTROL) < 0) {
                if (m.wParam == 'O') {
                    doAction(GetKeyState(VK_SHIFT) < 0 ? AddDirs : AddFiles, 0, 0, 0);
                    continue;
                }
                if (m.wParam == 'E' && !busy()) {
                    doAction(Export, 0, 0, 0);
                    continue;
                }
                if (m.wParam == 'A' && (m.hwnd == quality || m.hwnd == nameBox)) {
                    SendMessageW(m.hwnd, EM_SETSEL, 0, -1);
                    continue;
                }
            }
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    quitThumbs = true;
    if (loader.joinable())
        loader.join();
    art.reset();
    logo.reset();
    thumbs.clear();
    DeleteObject(editorFont);
    DeleteObject(editorBg);
    gd::GdiplusShutdown(token);
    CoUninitialize();
    return 0;
}
