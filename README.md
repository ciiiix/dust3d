# Dust3D（简体中文汉化版）

Dust3D is a cross-platform 3D modeling software that makes it easy to create 3D models for video games, 3D printing, and more. It features built-in rigging, procedural animation and UV unwrapping, with export to GLB and FBX formats.

## 简体中文汉化说明

本分支基于 [huxingyi/dust3d](https://github.com/huxingyi/dust3d) 添加了完整的简体中文界面（517 条翻译，覆盖菜单、工具栏、属性面板、对话框、提示信息与步骤回放）。

- **默认语言**：简体中文，启动时自动加载内置的 `application/translations/dust3d_zh_CN.qm`。
- **切回英文**：运行程序时传入 `--lang=en`，或设置环境变量 `DUST3D_LANG=en`。
- **更新翻译**：编辑 `application/translations/dust3d_zh_CN.ts` 后，用 `lrelease` 重新生成 `.qm` 文件：

```bash
lrelease application/translations/dust3d_zh_CN.ts -qm application/translations/dust3d_zh_CN.qm
```

- 如需用 `lupdate` 从源码重新提取待翻译文本：`lupdate application/application.pro -ts application/translations/dust3d_zh_CN.ts`。

### 稳定性修复（汉化版附带）

- **骨骼面板下拉框**：下拉项显示文本可翻译，但传给文档的 rig 类型始终使用英文标准键（`QComboBox` item data），修复汉化后切换骨骼类型时与内置 rig 模板不匹配的问题；读取旧文档中已被写入中文标签的 rig 类型时会自动回退为 `None`。
- **偶发崩溃**：修复 `ModelWidget` 在首次绘制前已收到网格更新时，着色器程序未加载即被用于绘制而导致的访问冲突（`QOpenGLShaderProgram::setUniformValue` 空指针崩溃）；同时规范渲染资源清理。
- **崩溃报告**：Windows 版若仍发生未处理异常，会在 `dust3d.exe` 同目录生成 `crash.log`（异常码、出错地址、调用栈、模块列表）与 `crash.dmp`，便于反馈定位；32 位版本启用了 `/LARGEADDRESSAWARE` 以缓解动画预览的内存压力。

For more information, visit [dust3d.org](https://dust3d.org/).

## Getting Started

These instructions will get you a copy of Dust3D up and running on your local machine for development and testing purposes.

### Prerequisites

- Qt 6 (recommended) or Qt 5, with the following modules: qtbase, qtsvg, qtmultimedia
- C++ compiler with C++17 support

#### Windows

1. Download and install the `Qt Online Installer`
2. Run the installer and choose the Qt 6 archives you want to install (required: qtbase, qtsvg, qtmultimedia)
3. Install Visual Studio 2022

#### macOS

1. Install Qt via Homebrew: `brew install qt`
2. Install Xcode Command Line Tools: `xcode-select --install`

#### Linux

1. Install Qt 6 using your distribution's package manager:
   - Ubuntu/Debian: `sudo apt install qt6-base-dev qt6-svg-dev qt6-multimedia-dev libgl-dev`
   - Fedora: `sudo dnf install qt6-qtbase-devel qt6-qtsvg-devel qt6-qtmultimedia-devel`

### Building

1. Clone the repository
```
git clone https://github.com/huxingyi/dust3d.git
```

2. Build using qmake

#### Windows

1. Open the Qt Creator IDE
2. Select "Open Project" from the File menu
3. Navigate to the project directory `dust3d/application` and open the `.pro` file
4. Select the desired build configuration (e.g. Debug or Release) from the dropdown menu at the bottom left of the window
5. Click the "Run" button to build and run the project

#### macOS / Linux

1. Change to the project directory `dust3d/application`
2. Run `qmake` to generate a Makefile
3. Build the project using `make`

### Releasing

1. Make sure all changes are merged to master branch including CHANGELOGS update
2. Run `git tag <version>` (e.g. `git tag 1.1.0`)
3. Run `git push origin <version>`
4. Wait for Actions/release to finish and download all the Artifacts
5. Go to `Tags/<version>` and create release from tag
6. Title the release as `<version>`
7. Copy description from CHANGELOGS
8. Drag the Artifacts to binaries: `Dust3D-win32-x86_64.zip`, `Dust3D-x86_64.AppImage`, `Dust3D.dmg`
9. Publish release

## License

Dust3D is licensed under the MIT License - see the [LICENSE](https://github.com/huxingyi/dust3d/blob/master/LICENSE) file for details.

<!-- Sponsors begin -->
## Sponsors  

<a href="https://github.com/aytimothy" title="aytimothy (Timothy)" target=_blank><image src="https://avatars.githubusercontent.com/u/7418834?v=4" alt="@aytimothy" width="35" height="35" style="border-radius: 17px;" /></a>

 _The list shown represent active sponsors on GitHub and a full list can be viewed at [SUPPORTERS](https://github.com/huxingyi/dust3d/blob/master/SUPPORTERS)._
<!-- Sponsors end -->
