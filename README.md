# cqdsraw

一款中文界面的桌面 RAW 批量转换工具。拖入照片或文件夹，选择 JPG 或 16 位 PNG，在本机完成导出。支持 Windows 10/11 x64 与 macOS 14 及以上版本。

![Windows 版队列预览](docs/windows-batch.png)

## 下载安装

在 GitHub 仓库的 **Releases** 页面选择对应的附件。GitHub 自动生成的 Source code 压缩包供开发者使用。

| 平台 | 文件 | 使用方法 |
| --- | --- | --- |
| Windows 10/11 x64 | `cqdsraw-1.0.0-windows-x64-setup.exe` | 双击安装到当前用户的应用目录，从开始菜单启动 |
| Windows 10/11 x64 | `cqdsraw-1.0.0-windows-x64-portable.zip` | 完整解压，双击文件夹中的 `cqdsraw.exe` |
| macOS 14+，Apple 芯片及 Intel | `cqdsraw-1.0.0-macos-universal.dmg` | 打开镜像，将应用拖入「应用程序」 |

Windows 程序静态链接 LibRaw、libjpeg-turbo 和 zlib。无需安装 Microsoft RAW 图像扩展、厂商软件、Python、.NET 或额外的 Visual C++ 运行库。安装和转换均可离线完成。Windows 包未做商业代码签名，macOS 包为本地签名，未公证。请从可信来源下载并核对校验值。

## 使用

1. 拖入照片或文件夹。应用会递归扫描子目录，跳过已在队列中的同路径文件。
2. 在右侧选择格式。JPG 默认为 **100%**，可拖动滑块或输入 0–100 的整数。PNG 采用 16 位无损编码。
3. 选择原目录、原目录内的新子文件夹或指定的其他位置。默认在每张原片旁创建名为 `cqdsraw` 的文件夹。存储卡只读时，请选其他位置。
4. 点击「导出全部」。同名文件自动增加编号，保留原片与已有结果。点击「已导出」定位文件。可中途停止，或重试失败项。

「导入后自动导出」默认关闭。开启后仅处理新加入队列的照片，不持续监控磁盘。再次点击「导出全部」会为整个队列生成新副本。

| 操作 | Windows | macOS |
| --- | --- | --- |
| 添加照片 | Ctrl+O | ⌘O |
| 添加文件夹 | Ctrl+Shift+O | ⇧⌘O |
| 导出全部 | Ctrl+E | ⌘E |

## 相机与画质

| 品牌 | 识别的扩展名 | 验证过的样片机型 |
| --- | --- | --- |
| 索尼 | ARW、SR2、SRF | NEX-6 |
| 佳能 | CR2、CR3、CRW | EOS 7D、EOS M50 |
| 尼康 | NEF、NRW | D3200 |
| 松下 | RW2、RAW | DMC-GF6 |
| 富士 | RAF | X-E2S |
| 大疆 | DNG | FC220 |

实际兼容性取决于机型与压缩方式。Windows 使用 LibRaw 0.22.3，macOS 优先使用 Core Image，无法解码时尝试 LibRaw。两端按解码器提供的有效尺寸输出 sRGB，白平衡、色彩、边缘裁切可能与机内 JPEG 或另一平台不同。预览缩略图可能来自相机内嵌图像，导出使用 RAW 显影结果。

100% JPG 仍有损。16 位 PNG 可无损保存显影结果，文件通常更大。导出会尽量保留可读取的常用拍摄参数，不复制完整原始元数据。请保留 RAW 以便重新显影。

[Windows 界面](docs/windows.png) · [macOS 界面](docs/macos.png) · [测试记录](docs/TESTING.md)

## 开发

- [Windows 构建方法](windows/README.md) 包括图形界面、命令行转换、依赖审计和 NSIS 安装包。
- [macOS 构建方法](macos/README.md) 包括 SwiftUI 应用和转换进程。
- [构建工作流](.github/workflows/build.yml) 支持手动运行、拉取请求和 v 开头的标签。生成的安装包位于 Actions 的 cqdsraw-packages 构建产物中，发布前请确认 Windows 测试通过。
- [变更记录](CHANGELOG.md) · [第三方声明](third_party/NOTICE.txt) · [第三方源码校验值](third_party/SHA256SUMS)

第三方组件遵循各自许可证。此仓库未为 cqdsraw 自有代码指定开源许可证。
