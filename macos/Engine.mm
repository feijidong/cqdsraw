// Each invocation processes one photo. The GUI publishes the temporary file after success.
#import <Foundation/Foundation.h>
#import <CoreImage/CoreImage.h>
#import <ImageIO/ImageIO.h>
#include <libraw/libraw.h>
#include <memory>

static CGImageRef appleRAW(NSURL *url, bool png, CGColorSpaceRef space) {
    CIRAWFilter *raw = [CIRAWFilter filterWithImageURL:url];
    if (!raw || raw.nativeSize.width < 1 || raw.nativeSize.height < 1) return nullptr;
    raw.draftModeEnabled = NO;
    raw.scaleFactor = 1;
    CIImage *image = raw.outputImage;
    if (!image || CGRectIsEmpty(image.extent) || CGRectIsInfinite(image.extent)) return nullptr;
    CIContext *ctx = [CIContext contextWithOptions:@{kCIContextCacheIntermediates:@NO,
                                    kCIContextWorkingFormat:@(kCIFormatRGBAh)}];
    return [ctx createCGImage:image fromRect:image.extent
                        format:png ? kCIFormatRGBA16 : kCIFormatRGBA8 colorSpace:space
                        deferred:NO];
}

static CGImageRef libRAW(NSURL *url, CGColorSpaceRef space) {
    auto raw = std::make_unique<LibRaw>();
    auto &p = raw->imgdata.params;
    p.use_camera_wb = 1;
    p.output_color = 1;
    p.output_bps = 16;
    p.gamm[0] = 1.0 / 2.4;
    p.gamm[1] = 12.92;
    p.half_size = 0;
    if (raw->open_file(url.fileSystemRepresentation) || raw->unpack() || raw->dcraw_process()) return nullptr;
    int err = 0;
    auto *data = raw->dcraw_make_mem_image(&err);
    if (!data) return nullptr;
    if (err || data->type != LIBRAW_IMAGE_BITMAP || data->colors != 3 || data->bits != 16) {
        LibRaw::dcraw_clear_mem(data);
        return nullptr;
    }
    CGDataProviderRef provider = CGDataProviderCreateWithData(data, data->data, data->data_size,
        [](void *info, const void *, size_t){ LibRaw::dcraw_clear_mem((libraw_processed_image_t*)info); });
    CGImageRef result = CGImageCreate(data->width,data->height,16,48,data->width*6,space,
                     kCGBitmapByteOrder16Host | (CGBitmapInfo)kCGImageAlphaNone,provider,nullptr,false,kCGRenderingIntentDefault);
    CGDataProviderRelease(provider);
    return result;
}

static NSDictionary *metadata(NSURL *url) {
    CGImageSourceRef src = CGImageSourceCreateWithURL((__bridge CFURLRef)url,nullptr);
    if (!src) return @{};
    NSDictionary *source = CFBridgingRelease(CGImageSourceCopyPropertiesAtIndex(src,0,nullptr));
    CFRelease(src);
    NSMutableDictionary *result = [NSMutableDictionary dictionary];
    NSDictionary *fields = @{@"{TIFF}":@[@"Make",@"Model",@"DateTime",@"Artist",@"Copyright"],
                    @"{Exif}":@[@"ExposureTime",@"FNumber",@"ISOSpeedRatings",@"DateTimeOriginal",
                    @"DateTimeDigitized",@"OffsetTimeOriginal",@"ExposureBiasValue",@"FocalLength",
                    @"LensMake",@"LensModel",@"FocalLenIn35mmFilm",@"Flash",@"WhiteBalance"]};
    for (NSString *section in fields) {
        NSMutableDictionary *dict = [NSMutableDictionary dictionary];
        for (NSString *key in fields[section]) {
            id value = source[section][key];
            if (value) dict[key] = value;
        }
        if (dict.count) result[section] = dict;
    }
    return result;
}

static int convert(NSURL *input, NSURL *output, bool png, int quality, bool forceLib) {
    if ([[NSFileManager defaultManager] fileExistsAtPath:output.path]) return 3;
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGImageRef image = nullptr;
    if (!forceLib) {
        @try { image = appleRAW(input, png, space); }
        @catch (NSException *e) { NSLog(@"%@", e.reason); }
    }
    bool apple = image;
    if (!image) image = libRAW(input,space);
    CGColorSpaceRelease(space);
    if (!image) return 2;
    CGImageDestinationRef dest = CGImageDestinationCreateWithURL((__bridge CFURLRef)output,
                                           png ? CFSTR("public.png") : CFSTR("public.jpeg"),1,nullptr);
    if (!dest) { CGImageRelease(image); return 3; }
    NSMutableDictionary *props = [metadata(input) mutableCopy];
    props[(__bridge NSString *)kCGImagePropertyOrientation] = @1;
    if (!png) props[(__bridge NSString *)kCGImageDestinationLossyCompressionQuality] = @(quality/100.0);
    CGImageDestinationAddImage(dest, image, (__bridge CFDictionaryRef)props);
    bool ok = CGImageDestinationFinalize(dest);
    CFRelease(dest);
    if (ok) printf("%s %zux%zu\n",apple ? "CoreImage" : "LibRaw",CGImageGetWidth(image), CGImageGetHeight(image));
    CGImageRelease(image);
    return ok ? 0 : 3;
}
int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc != 5 && argc != 6) return 1;
        NSURL *input = [NSURL fileURLWithPath:@(argv[1])];
        NSURL *output = [NSURL fileURLWithPath:@(argv[2])];
        try {
            return convert(input, output, !strcmp(argv[3],"png"), std::clamp(atoi(argv[4]),0,100), argc == 6);
        } catch (...) { return 2; }
    }
}
