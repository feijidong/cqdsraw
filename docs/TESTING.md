# 1.0.0 测试记录

Windows x64 在 Apple 芯片 Mac 上的独立 CrossOver Windows 10 兼容环境验证。未在原生 Windows 电脑上实测。macOS 应用在 Apple 芯片 Mac 上构建和验证，Intel 架构已打包。界面配图为测试环境渲染预览。

使用 [raw.pixls.us](https://raw.pixls.us/) 提供的 CC0 样片。原片未包含在仓库或安装包。每份样片均已验证 Windows JPG 0%、JPG 100% 和 16 位 PNG，三种输出均可读取且尺寸一致。

| 样片编号 | 相机 | 格式 | Windows 有效输出尺寸 |
| --- | --- | --- | --- |
| 782 | Sony NEX-6 | ARW | 4920 × 3276 |
| 129 | Canon EOS 7D | CR2 | 2592 × 1728 |
| 2663 | Canon EOS M50 | CR3 | 6024 × 4020 |
| 743 | Nikon D3200 | NEF | 6034 × 4012 |
| 739 | Panasonic DMC-GF6 | RW2 | 4608 × 3464 |
| 745 | Fujifilm X-E2S | RAF | 4934 × 3296 |
| 1052 | DJI FC220 | DNG | 4000 × 3000 |

使用测试程序调用队列及安装后的 Windows 转换进程，验证自动导出 7 张、重复导入、重名编号、中文路径和三种保存位置。导入表中只有 Windows 系统库和系统 API 集。另以 tests/smoke.py 生成合成 DNG，核对 JPG 两端、16 位 PNG、输入保护、无效质量值和损坏文件。

GitHub Actions 在 Windows 运行器上解压便携包、静默安装、运行合成 DNG 测试和卸载。实际运行状态请查看仓库 Actions 页面。
