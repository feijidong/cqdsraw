# Windows x64 构建

使用 C++20、Win32、GDI+、LibRaw、libjpeg-turbo 和 zlib。每张照片由独立子进程显影。界面在目标目录写入临时文件，再通过不覆盖的移动操作发布结果。程序支持 Windows 10/11 x64。

## 编译

保留仓库目录结构。Windows 界面图标与插画资源部分来自相邻的 macos 目录。依赖源码位于 third_party 目录，构建脚本会校验 SHA-256。

需要 Python 3.12+、CMake 3.22+、Ninja、NSIS 3 和 [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases/tag/20261215) 的 UCRT 工具链。请把对应的 bin 目录与 makensis 加入 PATH。已验证的交叉编译环境是 macOS + LLVM-MinGW 20261215，GitHub Actions 使用同一套流程。Windows 开发机可选择 ucrt-x86_64 工具包，并在 PowerShell 中使用 python 运行相同脚本。

在仓库根目录运行以下命令。

```sh
python3 windows/build.py
```

脚本输出到 windows/dist，包含 cqdsraw 文件夹、便携 ZIP 和 NSIS 安装程序。变更工具链时先移走 windows/build 和 windows/dist，再全量构建。只构建第三方库可加 --deps。

## 命令行与测试

Windows PowerShell 可用单文件转换入口。示例中请使用实际的输入路径与尚不存在的目标路径。

```powershell
$exe = ".\windows\dist\cqdsraw\cqdsraw.exe"
$p = Start-Process $exe -ArgumentList '--convert "D:\Photos\input.ARW" "D:\Photos\result.jpg" 100' -Wait -PassThru
$p.ExitCode
python tests/smoke.py $exe
```

最后一个参数为 0–100 整数，输出扩展名为 .jpg 或 .png。PNG 固定 16 位，质量参数不影响结果。输出目录需已存在。

| 退出码 | 含义 |
| --- | --- |
| 0 | 成功 |
| 1 | 参数无效 |
| 2 | 无法解码 |
| 3 | 无法写入 |
| 4 | 文件已存在 |

自动编号和临时文件管理由图形界面的队列负责。命令行遇到同名文件时直接返回 4。
