# cqdsraw 1.0

macOS 14 及更高版本，支持 Apple 芯片与 Intel。界面使用 SwiftUI，照片在本地处理。

## 用法

1. 拖入 RAW 照片或文件夹，也可以用 ⌘O 选择照片，⇧⌘O 选择文件夹。会递归扫描子文件夹，忽略隐藏目录和重复路径。
2. 选择 JPG（默认 100%，可在 0–100% 间调节）或 PNG（16 位无损）。两者均按解码器给出的原始有效尺寸输出 sRGB。JPG 在 100% 时仍有损。PNG 保存的是显影结果，不能代替 RAW。
3. 默认在每张照片的目录下创建 cqdsraw 子文件夹，可改名、直接使用原目录或选其他位置。只读存储卡请选择其他位置。同名文件自动编号。
4. 点击导出全部或按 ⌘E。打开“导入后自动导出”后会在导入时处理新加入的照片。该开关不持续监控文件夹。点“已导出”可定位单张照片。
5. 导出中可停止，完成的照片保留。清空队列仅移除列表项。重新选择“导出全部”会再生成一份。

优先使用 CIRAWFilter，不可用时尝试 LibRaw。使用相机白平衡及解码器默认显影，照片颜色、裁边与机内直出的 JPG 可能不同。保留可读取的部分常用拍摄参数，不复制完整厂商元数据和 GPS。机型和压缩模式的实际支持范围受解码库影响。测试机为 Apple 芯片。此构建使用本地临时签名，未经过 Apple 公证。

## 编译与测试

安装 Xcode 命令行工具和 CMake，确保 cmake 在 PATH 中。解压到可写目录，在终端运行以下命令。第三方库源代码已放在上一级的 third_party 内，编译不需要下载相机解码库。

```sh
bash build.sh
open build/cqdsraw.app
```

如要运行回归测试，请在样片目录放入名为 Canon.CR2 的佳能 EOS 7D sRAW2 文件（2592 × 1728，来自 raw.pixls.us 的 CC0 样片 129）。使用以下命令，将最后一行的样片目录替换为实际路径。

```sh
swiftc Batch.swift Test.swift -o build/check
build/check "/样片目录" "$PWD/build/convert"
```

## 第三方软件

LibRaw 0.22.3 依 CDDL 1.0 分发，应用内含许可证和对应源码。libjpeg-turbo 3.1.3 的声明见应用内 Licenses 目录及上一级 third_party 下的源码包。
This software is based in part on the work of the Independent JPEG Group.
