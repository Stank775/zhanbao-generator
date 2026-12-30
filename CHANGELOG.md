# Changelog

本项目的版本记录。版本号与 `src/version.h`、exe 版本资源（FileVersion/ProductVersion）、Git tag 及 GitHub Release 保持一致。

## [1.0.0] - 2026-12-30

首个公开发布版本。

### 新增

- 程序名与可执行文件英文名：**Zhanbao Generator** / `ZhanbaoGenerator.exe`；窗口标题与界面顶部显示版本号 `v1.0.0`。
- 表格网格样式定制（「网格」页）：
  - 内网格线、表格外框线、附加分小行分隔线、个人表头分隔线：颜色、粗细倍率、线型（实线/虚线/点线/点划线）、加粗（×2）。
  - 个人表头底色、显示/隐藏网格线、一键恢复默认网格样式。
- 17 个区域的文字样式：系统字体、字号、加粗、斜体、下划线、文字颜色、描边粗细与颜色。
- 门派 logo 缩放：全局缩放 + 单门派覆盖；自动裁透明边、近似等面积摆放、放大时自动右移并缩放选手名避免遮挡。
- 5 个生成区域自定义：数值输入或预览鼠标框选；表格区域缩放时内部列宽、行高、字号等比适配。
- 实时预览：Ctrl+滚轮缩放（0.05×～8×）、左键拖动平移、适应窗口、区域叠加与标签、自动刷新。
- 内置「输出文件夹」窗口：文件列表 + 图片预览 + 尺寸/大小信息 + 复制路径；可选调用资源管理器。
- 配置自动保存到 `config.json`，兼容旧版（C# / Python）同名字段；旧配置缺少 `grid` 时使用默认网格。
- exe 嵌入版本资源（FileVersion / ProductVersion `1.0.0`）、`asInvoker` UAC 清单与图标，以普通权限运行。

### 技术

- C++17 + Qt 6.8.3（Qt Widgets、Core、Gui）；无 CMake，使用 qmake + MinGW-w64 13.1.0。
- 自研轻量 xlsx 读取：ZIP 中央目录 + Qt 内置 zlib（`QT += zlib_private`）解压 + `QXmlStreamReader` 解析 XML；无需安装 Excel / .NET / Python。
- Windows 10/11 x64；MinGW `windres` 不支持中文路径，`build.bat` 通过纯英文影子目录 `C:\QtBuild\ZhanbaoGenerator` 编译，输出到 `dist/` 并自动 `windeployqt`。

### 说明

- 本仓库、GitHub Release 与分发包均不包含任何 Excel 表格、门派 logo、底图、界面截图、已生成的输出图片等私有数据；使用者需自备并放入程序目录。
- 未附带开源许可证（LICENSE）。
