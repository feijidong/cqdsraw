#pragma once
#include "batch.h"
#include <gdiplus.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <libraw/libraw.h>
#include <map>
#include <functional>

namespace gd = Gdiplus;
using Picture = std::unique_ptr<gd::Bitmap>;
inline Picture decode(const BYTE *data, UINT size, int maxWidth = 500) {
    IStream *stream = SHCreateMemStream(data, size);
    if (!stream)
        return {};
    Picture out;
    {
        gd::Bitmap source(stream);
        if (source.GetLastStatus() == gd::Ok && source.GetWidth() && source.GetHeight()) {
            float scale = std::min(1.f, maxWidth / float(source.GetWidth()));
            int w = std::max(1, int(source.GetWidth() * scale)),
                h = std::max(1, int(source.GetHeight() * scale));
            out = std::make_unique<gd::Bitmap>(w, h, PixelFormat32bppPARGB);
            gd::Graphics g(out.get());
            g.SetInterpolationMode(gd::InterpolationModeHighQualityBicubic);
            g.DrawImage(&source, 0, 0, w, h);
        }
    }
    stream->Release();
    return out;
}
inline Picture resource(int id) {
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
    return r ? decode((BYTE *)LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r)) : Picture{};
}
inline Picture preview(const fs::path &file) {
    try {
        auto raw = std::make_unique<LibRaw>();
        if (raw->open_file(file.c_str()) || raw->unpack_thumb())
            return {};
        auto &t = raw->imgdata.thumbnail;
        if (t.tformat == LIBRAW_THUMBNAIL_JPEG && t.tlength < 50000000)
            return decode((BYTE *)t.thumb, t.tlength, 135);
    } catch (...) {
    }
    return {};
}
constexpr unsigned bg = 0x14171b, panel = 0x1d2125, text = 0xeff3f4, muted = 0xadb5be, accent = 0x66e6c9,
                   ink = 0x092824, edge = 0x353c42, field = 0x2b3035, warn = 0xffb985;
inline gd::Color rgb(unsigned n) {
    return gd::Color(0xff000000 | n);
}
struct Canvas {
    gd::Graphics g;
    gd::FontFamily font{L"Microsoft YaHei UI"}, fallback{L"Microsoft YaHei"}, latin{L"Segoe UI"};
    Canvas(gd::Bitmap *bmp, float scale) : g(bmp) {
        g.ScaleTransform(scale, scale);
        g.SetSmoothingMode(gd::SmoothingModeAntiAlias);
        g.SetTextRenderingHint(gd::TextRenderingHintAntiAliasGridFit);
        g.SetInterpolationMode(gd::InterpolationModeHighQualityBicubic);
    }
    void box(int x, int y, int w, int h, unsigned color, int r = 0, bool border = false) {
        gd::SolidBrush brush(rgb(color));
        if (r == 0) {
            g.FillRectangle(&brush, x, y, w, h);
            return;
        }
        gd::GraphicsPath p;
        int d = r * 2;
        p.AddArc(x, y, d, d, 180, 90);
        p.AddArc(x + w - d, y, d, d, 270, 90);
        p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
        p.AddArc(x, y + h - d, d, d, 90, 90);
        p.CloseFigure();
        if (border) {
            gd::Pen pen(rgb(color), 1.2f);
            g.DrawPath(&pen, &p);
        } else
            g.FillPath(&brush, &p);
    }
    void label(wstring s, int x, int y, int w, int h, int size = 14, unsigned color = text, bool bold = false,
               int align = 0) {
        gd::SolidBrush brush(rgb(color));
        auto family = font.IsAvailable()       ? &font
                      : fallback.IsAvailable() ? &fallback
                      : latin.IsAvailable()    ? &latin
                                               : gd::FontFamily::GenericSansSerif();
        gd::Font f(family, (float)size, bold ? gd::FontStyleBold : gd::FontStyleRegular, gd::UnitPixel);
        gd::StringFormat fmt;
        fmt.SetAlignment((gd::StringAlignment)align);
        fmt.SetLineAlignment(gd::StringAlignmentCenter);
        fmt.SetFormatFlags(gd::StringFormatFlagsNoWrap);
        fmt.SetTrimming(gd::StringTrimmingEllipsisCharacter);
        g.DrawString(s.c_str(), -1, &f, gd::RectF((float)x, (float)y, (float)w, (float)h), &fmt, &brush);
    }
    void image(Picture &p, int x, int y, int w, int h) {
        if (!p)
            return;
        float scale = std::min(float(w) / p->GetWidth(), float(h) / p->GetHeight());
        int a = int(scale * p->GetWidth()), b = int(scale * p->GetHeight());
        g.DrawImage(p.get(), x + (w - a) / 2, y + (h - b) / 2, a, b);
    }
};
enum Action {
    None,
    AddFiles,
    AddDirs,
    Clear,
    Reset,
    Help,
    Jpg,
    Png,
    Slide,
    Here,
    Sub,
    Elsewhere,
    Choose,
    Auto,
    Export,
    Up,
    Down,
    Reveal,
    Retry,
    Remove,
    Show,
    Scroll
};
struct Hit {
    RECT r;
    Action what;
    int i;
};
enum : UINT { Scanned = WM_APP + 1, Progress, Done, Thumbnail };
struct Thumb {
    fs::path path;
    Picture image;
};
