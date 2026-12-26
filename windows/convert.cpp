#include "convert.h"
#include <libraw/libraw.h>
#include <jpeglib.h>
#include <zlib.h>
#include <windows.h>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <memory>
#include <csetjmp>
#include <ctime>
#include <io.h>

namespace {
using Bytes = std::vector<unsigned char>;
void be32(Bytes &b, unsigned v) {
    for (int i = 24; i >= 0; i -= 8)
        b.push_back((v >> i) & 255);
}
bool chunk(FILE *f, const char *type, const Bytes &buf) {
    Bytes header, tail;
    be32(header, (unsigned)buf.size());
    header.insert(header.end(), type, type + 4);
    auto crc = crc32(0, header.data() + 4, 4);
    if (!buf.empty())
        crc = crc32(crc, buf.data(), (unsigned)buf.size());
    be32(tail, crc);
    return fwrite(header.data(), 1, 8, f) == 8 &&
           (buf.empty() || fwrite(buf.data(), 1, buf.size(), f) == buf.size()) &&
           fwrite(tail.data(), 1, 4, f) == 4;
}
// Little-endian TIFF directory. No GPS, serial number, stale orientation or camera preview.
Bytes exif(const libraw_data_t &d) {
    Bytes b = {'I', 'I', 42, 0, 8, 0, 0, 0};
    auto u16 = [&](unsigned v) {
        b.push_back(v & 255);
        b.push_back((v >> 8) & 255);
    };
    auto u32 = [&](unsigned v) {
        u16(v);
        u16(v >> 16);
    };
    auto patch = [&](size_t n, unsigned v) {
        for (int i = 0; i < 4; ++i)
            b[n + i] = (v >> (8 * i)) & 255;
    };
    std::vector<std::pair<size_t, Bytes>> extra;
    auto tag = [&](unsigned id, unsigned type, unsigned count, unsigned value) {
        u16(id);
        u16(type);
        u32(count);
        u32(value);
    };
    auto text = [&](unsigned id, std::string s) {
        s.push_back(0);
        tag(id, 2, (unsigned)s.size(), 0);
        if (s.size() <= 4)
            std::copy(s.begin(), s.end(), b.end() - 4);
        else
            extra.emplace_back(b.size() - 4, Bytes(s.begin(), s.end()));
    };
    auto rational = [&](unsigned id, double value, unsigned scale) {
        tag(id, 5, 1, 0);
        auto offset = b.size() - 4;
        u32((unsigned)std::round(value * scale));
        u32(scale);
        extra.emplace_back(offset, Bytes(b.end() - 8, b.end()));
        b.resize(b.size() - 8);
    };
    u16(5);
    text(0x010F, d.idata.make);
    text(0x0110, d.idata.model);
    tag(0x0112, 3, 1, 1);
    text(0x0131, "cqdsraw");
    tag(0x8769, 4, 1, (unsigned)b.size() + 16);
    u32(0);
    const auto &m = d.other;
    const auto pos = b.size();
    u16(0);
    if (m.shutter > 0 && m.shutter < 4000)
        rational(0x829A, m.shutter, 1000000);
    if (m.aperture > 0 && m.aperture < 1000)
        rational(0x829D, m.aperture, 100);
    if (m.iso_speed > 0 && m.iso_speed < 65536)
        tag(0x8827, 3, 1, (unsigned)m.iso_speed);
    if (m.timestamp > 0) {
        tm t{};
        char time[32]{};
        if (localtime_s(&t, &m.timestamp) == 0 && strftime(time, sizeof(time), "%Y:%m:%d %H:%M:%S", &t))
            text(0x9003, time);
    }
    if (m.focal_len > 0 && m.focal_len < 100000)
        rational(0x920A, m.focal_len, 100);
    tag(0xA001, 3, 1, 1);
    b[pos] = (unsigned char)((b.size() - pos - 2) / 12);
    u32(0);
    for (auto &[idx, bytes] : extra) {
        patch(idx, (unsigned)b.size());
        b.insert(b.end(), bytes.begin(), bytes.end());
        if (b.size() % 2)
            b.push_back(0);
    }
    return b;
}

bool png(FILE *f, const libraw_processed_image_t &im, const Bytes &metadata) {
    const unsigned char signature[] = {137, 80, 78, 71, 13, 10, 26, 10};
    Bytes header;
    be32(header, im.width);
    be32(header, im.height);
    header.insert(header.end(), {16, 2, 0, 0, 0});
    if (fwrite(signature, 1, 8, f) != 8 || !chunk(f, "IHDR", header) || !chunk(f, "sRGB", {0}) ||
        !chunk(f, "eXIf", metadata))
        return false;
    const size_t stride = size_t(im.width) * 6;
    Bytes row(1 + stride), block(131072);
    z_stream s{};
    if (deflateInit(&s, 4) != Z_OK)
        return false;
    struct Guard {
        z_stream *s;
        ~Guard() { deflateEnd(s); }
    } guard{&s};
    row[0] = 1; // PNG Sub filter on big-endian samples
    for (unsigned y = 0; y < im.height; ++y) {
        auto src = im.data + y * stride;
        for (size_t x = 0; x < stride; x++)
            row[x + 1] = src[x ^ 1] - (x >= 6 ? src[(x - 6) ^ 1] : 0);
        s.next_in = row.data();
        s.avail_in = (unsigned)row.size();
        bool last = y + 1 == im.height;
        do {
            s.next_out = block.data();
            s.avail_out = (unsigned)block.size();
            int result = deflate(&s, last ? Z_FINISH : Z_NO_FLUSH);
            if (result != Z_OK && result != Z_STREAM_END)
                return false;
            size_t count = block.size() - s.avail_out;
            if (count && !chunk(f, "IDAT", Bytes(block.begin(), block.begin() + count)))
                return false;
            if (result == Z_STREAM_END)
                return chunk(f, "IEND", {});
        } while (last || s.avail_in);
    }
    return false;
}
struct JErr {
    jpeg_error_mgr base;
    jmp_buf jump;
};
bool jpg(FILE *f, const libraw_processed_image_t &im, int quality, const Bytes &metadata) {
    auto ctx = std::make_unique<jpeg_compress_struct>();
    auto &c = *ctx;
    JErr error{};
    Bytes marker = {'E', 'x', 'i', 'f', 0, 0};
    marker.insert(marker.end(), metadata.begin(), metadata.end());
    Bytes row(im.width * 3);
    c.err = jpeg_std_error(&error.base);
    error.base.error_exit = [](j_common_ptr p) { longjmp(reinterpret_cast<JErr *>(p->err)->jump, 1); };
    if (setjmp(error.jump)) {
        jpeg_destroy_compress(&c);
        return false;
    }
    jpeg_create_compress(&c);
    jpeg_stdio_dest(&c, f);
    c.image_width = im.width;
    c.image_height = im.height;
    c.input_components = 3;
    c.in_color_space = JCS_RGB;
    jpeg_set_defaults(&c);
    jpeg_set_quality(&c, quality, TRUE);
    if (quality >= 90)
        c.comp_info[0].h_samp_factor = c.comp_info[0].v_samp_factor = 1;
    jpeg_start_compress(&c, TRUE);
    jpeg_write_marker(&c, JPEG_APP0 + 1, marker.data(), (unsigned)marker.size());
    while (c.next_scanline < c.image_height) {
        auto p = im.data + size_t(c.next_scanline) * row.size() * 2;
        for (size_t x = 0; x < row.size(); ++x)
            row[x] = (p[2 * x] + 256u * p[2 * x + 1] + 128u) / 257u;
        JSAMPROW ptr = row.data();
        jpeg_write_scanlines(&c, &ptr, 1);
    }
    jpeg_finish_compress(&c);
    jpeg_destroy_compress(&c);
    return true;
}
} // namespace
int convert(const fs::path &src, const fs::path &dest, int quality) {
    bool isPNG = !_wcsicmp(dest.extension().c_str(), L".png");
    if (!isPNG && _wcsicmp(dest.extension().c_str(), L".jpg"))
        return 1;
    if (quality < 0 || quality > 100)
        return 1;
    if (GetFileAttributesW(dest.c_str()) != INVALID_FILE_ATTRIBUTES)
        return 4;
    try {
        auto raw = std::make_unique<LibRaw>();
        auto &p = raw->imgdata.params;
        p.use_camera_wb = 1;
        p.output_color = 1;
        p.output_bps = 16;
        p.gamm[0] = 1. / 2.4;
        p.gamm[1] = 12.92;
        p.half_size = 0;
        if (raw->open_file(src.c_str()) || raw->unpack() || raw->dcraw_process())
            return 2;
        auto metadata = exif(raw->imgdata);
        int code = 0;
        std::unique_ptr<libraw_processed_image_t, decltype(&LibRaw::dcraw_clear_mem)> image(
            raw->dcraw_make_mem_image(&code), LibRaw::dcraw_clear_mem);
        raw.reset();
        if (code || !image || image->type != LIBRAW_IMAGE_BITMAP || image->colors != 3 || image->bits != 16 ||
            image->data_size != size_t(image->width) * image->height * 6)
            return 2;
        FILE *f = _wfopen(dest.c_str(), L"wbx");
        if (!f)
            return errno == EEXIST ? 4 : 3;
        bool ok = false;
        try {
            ok = isPNG ? png(f, *image, metadata) : jpg(f, *image, quality, metadata);
        } catch (...) {
            ok = false;
        }
        if (fclose(f) || !ok) {
            DeleteFileW(dest.c_str());
            return 3;
        }
        return 0;
    } catch (...) {
        return 2;
    }
}
