# Zhanbao Generator

**快捷战报生成器 · Qt 桌面版** —— 根据每日个人积分表 Excel，一键生成「个人积分」「门派积分」战报长图与「出战表」。

- 开发语言：C++17
- 界面框架：Qt 6.8.3（Qt Widgets）
- 平台：Windows 10 / 11 64 位
- 界面语言：简体中文（程序名、窗口标题、可执行文件名为英文）
- 当前版本：**1.2.0**（窗口标题栏与界面左上角显示 `v1.2.0`；exe 文件属性含 FileVersion / ProductVersion 1.2.0）

本仓库只包含源码，不包含任何用户数据、选手名单、底图、门派 logo、字体文件或已生成的输出图片。

## 下载（Windows 64 位）

- 预编译压缩包见 **[Releases](https://github.com/Stank775/zhanbao-generator/releases/latest)**：解压得到 `ZhanbaoGenerator` 文件夹，双击 `ZhanbaoGenerator.exe` 即可运行（已包含 Qt 运行库，无需安装 Qt / .NET / Python）。
- 发布包同样**不包含** Excel 表格、选手定妆照、门派 logo、底图等私有数据文件，请按下文「界面与使用」自行准备并放入程序目录。

---

## 功能特性

- **完全使用 Qt 实现**：界面、实时预览、图片绘制、文字描边、Excel 解析、输出查看全部由 Qt 完成；不依赖 .NET、Python 或 Microsoft Excel。
- **内置 xlsx 解析**：使用 Qt 自带的 zlib（解压）+ `QXmlStreamReader`（解析 XML）读取 `xlsx`，无需安装 Excel / COM 组件。
- **个人积分 / 门派积分**
  - 个人积分：按总分稳定降序自动排名，每名选手 3 行（三局身份/分数 + 附加分标签/明细），自动匹配选手门派与 logo。
  - 门派积分：按组别（A/B/C…）渲染 3 行 × 左右两列（名次/门派/积分），奇偶组不同底色。
- **20 个区域的文字样式**：字体（系统已安装字体）、字号、加粗、斜体、下划线、文字颜色、描边粗细与描边颜色；改动即时更新示例与预览（含出战表的木牌两行与选手姓名）。
- **表格网格样式定制**
  - 内网格线、外框线、附加分小行分隔线、个人表头分隔线：颜色、粗细倍率、线型（实线/虚线/点线/点划线）、加粗（×2）。
  - 表头底色、网格线显示/隐藏、一键恢复默认。
- **门派 logo 缩放**：全局缩放 + 单门派覆盖；自动裁掉透明边、按近似等面积（≤92 方框）摆放；放大时最多约 116 像素宽，选手名自动右移并缩小，避免遮挡。
- **生成区域自定义**：个人/门派表格区域、木牌文字区域共 5 个，可数值输入或在预览上用鼠标框选；表格区域缩放时内部列宽、行高、字号等比适配。
- **出战表（v1.1.0 新增，v1.2.0 照片编辑增强）**
  - 按「当日积分表」中选手的出现顺序（原表排名/编号 1–12）生成 12 人出战表；门派与门派 logo 由「选手名单.xlsx」匹配；照片按选手名匹配并只索引指定后缀（默认 `-彩`）的图片。
  - 支持两张底图：`出战表-底图.png`（无投食二维码）与 `出战表-底图-投食.png`（底部带投食二维码）；可切换预览/主输出底图，并可同时输出带投食二维码版本。
  - 底图路径、照片索引目录、照片后缀、输出目录都可在界面中自定义并保存到 `config.json`。
  - 预览中可**单个拖动选手照片、滚轮缩放照片**，并可开启「裁切模式」在照片上拖拽裁切；每个选手的 `x / y / scale / crop_x / crop_y / crop_w / crop_h` 按选手名保存到 `config.json` 的 `lineup.photos`，下次启动继续生效。
  - **拖动吸附（v1.2.0）**：拖动照片时，照片可见内容底边自动吸附到姓名木牌上边缘、照片中心吸附到槽位中线（12 屏幕像素阈值，按住 Alt 临时关闭）；吸附成功时显示金色虚线参考线。
  - **自动统一面部大小（v1.2.0）**：未手动调整的照片读取照片目录下 `faces.json` 的人脸宽度，按统一目标脸宽 72px 自动缩放（限制在 78%–150%）；没有人脸索引/未检测到人脸时回退为 100%。可在「出战表」页勾选/关闭。
  - **槽位裁剪与前后层级（v1.2.0）**：每张照片裁剪在各自槽位内（上到标题木牌/上一行木牌下边缘、下到本行姓名木牌上边缘、左右不跨列）；标题牌、姓名木牌、门派 logo 与姓名绘制在照片上层，与参考成品一致。
  - 输出：`出战表<日期>.png`（无投食）与 `出战表<日期>-投食.png`（带投食二维码）。
- **预览画布**：Ctrl+滚轮以鼠标为中心缩放（0.05×～8×）、左键拖动平移、适应窗口、区域叠加显示与标签；出战表模式下在照片上拖动/滚轮用于编辑照片，空白处拖动平移画布。
- **实时刷新**：内容修改自动刷新（350 ms 防抖），可关闭「自动刷新」。
- **内置「输出文件夹」窗口**：文件列表 + 图片预览 + 尺寸/大小信息 + 复制路径，不依赖系统资源管理器；另提供可选的「用资源管理器打开」。
- **配置自动保存**：全部设置（文件路径、木牌文字、样式、网格、logo、区域、出战表底图/照片目录/后缀/输出目录、每位选手的照片坐标/缩放/裁切、预览视图等）保存到程序目录的 `config.json`；兼容旧版（C# / Python）同名字段，旧配置缺少 `grid` / `lineup` 时自动使用默认值。
- **以普通权限运行**：exe 内嵌 `asInvoker` 清单与图标，不请求管理员权限。

---

## 界面与使用

启动后左侧六个标签页：**内容 / 样式 / 网格 / Logo/输出 / 区域 / 出战表**；右侧为实时预览（个人积分 / 门派积分 / 出战表）；底部为状态栏。

1. 把当日积分表（如 `12.29常规赛.xlsx`）放进程序目录（或在界面里「浏览」选择）。
2. 在「内容」页确认文件并填写木牌信息（日期、时间、阶段、轮次、组别、三局版型）。
3. 在「样式」「网格」「Logo/输出」「区域」页按需调整。
4. 右侧预览确认 → 点「生成图片」→ 输出到各自目录（默认 `输出/`）：
   - `<日期>个人积分.png`
   - `<日期>门派积分.png`
5. 点「打开个人输出 / 打开门派输出」可在内置窗口查看生成结果。
6. **出战表**：切到「出战表」页 → 确认/选择两张出战表底图、照片索引目录与后缀（默认 `-彩`）→ 在右侧预览工具栏选择「出战表」→ 点击预览中的照片可选中，拖动移动（自动吸附姓名木牌上边缘与槽位中线，按住 Alt 暂停吸附）、滚轮缩放、空白处拖动平移；勾选「裁切模式」后在选中照片上拖拽裁切；点「生成出战表」输出 `出战表<日期>.png`，勾选「生成时同时输出带投食二维码版本」还会输出 `出战表<日期>-投食.png`。

运行所需的资源文件（**不在本仓库中**，请自行准备并放在 exe 同目录）：

| 文件/目录 | 说明 |
|---|---|
| `底图1.png` | 个人积分底图，参考尺寸 1080×2320（空白木牌区域） |
| `门牌-底图1.png` | 门派积分底图，参考尺寸 1080×2199（空白木牌区域） |
| `门派logo/` | 门派 logo 图片（png/jpg/jpeg/webp/bmp），文件名即门派名 |
| `选手名单.xlsx` | A 列 ID、B 列选手名、C 列门派，数据从第 2 行开始；含工作表「选手名单」 |
| 当日个人积分表 `.xlsx` | 工作表名含「战报」；表头含 排名/选手/第一局/第二局/第三局/附加分/总分；每名选手占 3 行 |
| `S1门派积分.xlsx` | 工作表名含「门派积分」与「常规赛」；表头 `组别 / 名次 / 门派 / 积分`（左右两列）；每组 3 行 |
| `出战表-底图.png` | 出战表底图（无投食二维码），尺寸必须为 1080×2191 |
| `出战表-底图-投食.png` | 出战表底图（底部带投食二维码），尺寸必须为 1080×2191 |
| `选手定妆照/` | 选手照片目录（可自定义）；只索引文件名以 `-彩` 结尾的图片（后缀可自定义），文件名去掉后缀后与选手名匹配（忽略大小写、空白、变体符） |
| `选手定妆照/faces.json` | 可选的人脸宽度索引（由离线人脸检测生成；`faces` 以归一化照片名为 key，保存 `x/y/w/h`）。用于「自动统一面部大小」，不上传仓库/发布包；缺失时照片回退 100% |

> 程序会在程序目录（以及程序目录的上一级目录，即工作区根目录）自动探测上述默认文件名；如文件名不同，在界面里手动选择即可。
> 本仓库不附带示例名单、底图和 logo，避免包含个人信息与第三方素材。

---

## 构建

环境要求：

- Qt 6.8.3（模块：Core、Gui、Widgets；使用 Qt 内置 zlib 私有模块 `QT += zlib_private`）
- MinGW-w64 13.1.0（g++、mingw32-make、windres）
- Windows 10/11 x64

本机默认路径见 `build.bat` 顶部（可按实际安装位置修改）：

```bat
set "QT=C:\Qt\6.8.3\mingw_64"
set "MINGW=C:\Qt\Tools\mingw1310_64"
```

双击运行 `build.bat`，脚本会：

1. 将 `src/` 下源码复制到纯英文影子目录 `C:\QtBuild\ZhanbaoGenerator`（MinGW 的 windres 不支持中文路径下的图标/清单资源）；
2. `qmake zhanbao.pro` + `mingw32-make -j8` 编译；
3. 将 `ZhanbaoGenerator.exe` 复制到 `dist/`，运行 `windeployqt --release --compiler-runtime` 收集 Qt 运行库与插件，并复制 Qt 中文翻译 `qtbase_zh_CN.qm`；
4. 生成可直接运行的 `dist\ZhanbaoGenerator.exe`（把程序所需的数据文件放到 `dist/` 即可使用）。

> `dist/` 已在 `.gitignore` 中忽略。Qt 版本与源码绑定了 zlib 私有模块，更换 Qt 大版本时请同步调整。

---

## 项目结构

```
ZhanbaoGenerator-Source/
├─ src/
│  ├─ zhanbao.pro          qmake 工程
│  ├─ main.cpp             入口、Fusion 样式、调色板、中文翻译、全局错误兜底
│  ├─ mainwindow.h/.cpp    六个标签页 + 预览工具条 + 全部事件/保存/生成逻辑
│  ├─ previewwidget.h/.cpp 预览画布（缩放、平移、框选、区域叠加；出战表照片选中/拖动/滚轮缩放/裁切）
│  ├─ renderer.h/.cpp      个人/门派/出战表渲染、网格样式应用、表格/木牌区域映射
│  ├─ lineup.h/.cpp        出战表版式坐标、照片索引/裁切绘制、默认槽位
│  ├─ textdraw.h/.cpp      文字描边绘制、自动缩放、字体列表
│  ├─ reportdata.h/.cpp    Excel 数据解析、排名、门派/名单/logo 索引
│  ├─ xlsx.h/.cpp          ZIP 中央目录 + zlib 解压 + QXmlStreamReader 解析 xlsx
│  ├─ config.h/.cpp        config.json 读写与默认值（含 grid、lineup）
│  ├─ outputbrowser.h/.cpp 内置「输出文件夹」窗口
│  ├─ ui.h/.cpp            配色、QSS、卡片面板、样式示例
│  ├─ zberror.h            统一中文错误类型
│  ├─ app.rc / app.manifest / app.ico   图标与 UAC 清单（asInvoker）
├─ screenshots/            本地界面截图（含示例数据，已在 .gitignore 中忽略）
├─ build.bat               一键构建脚本
├─ .gitignore
└─ README.md
```

---

## config.json 摘要

```json
{
  "files":   { "daily": "", "roster": "", "faction_xlsx": "", "base_personal": "", "base_faction": "" },
  "meta":    { "date": "", "time": "20:00", "stage": "常规赛", "round": "", "group": "", "setup1": "", "setup2": "", "setup3": "" },
  "options": { "draw_meta": true, "make_faction": true },
  "outputs": { "personal_dir": "", "faction_dir": "" },
  "logo":    { "global": 1.0, "overrides": {} },
  "styles":  { "meta_line1": { "font": "Microsoft YaHei", "size": 36, "bold": true, "color": "#FFE5B7", "stroke_width": 2, "stroke_color": "#401E10" } },
  "regions": { "personal_table": { "x": 91, "y": 695, "w": 894, "h": 1413 } },
  "view":    { "zoom": 0, "panx": 0, "pany": 0, "selected_tab": 0, "selected_region": "personal_table", "auto_refresh": true, "show_regions": true },
  "grid": {
    "inner":      { "color": "#000000", "width": 1.0, "style": "solid", "bold": false },
    "outer":      { "color": "#000000", "width": 1.0, "style": "solid", "bold": false },
    "extra":      { "color": "#2D3434", "width": 1.0, "style": "solid", "bold": false },
    "header_sep": { "color": "#F0F0F0", "width": 1.0, "style": "solid", "bold": false },
    "header_bg":  "#000000",
    "show": true
  },
  "lineup": {
    "base_plain": "", "base_feed": "", "photo_dir": "", "photo_suffix": "-彩", "output_dir": "",
    "use_feed": false, "make_feed": true, "auto_face_size": true,
    "photos": {
      "选手名归一化key": { "x": 120, "y": 675, "scale": 1.0, "crop_x": 0, "crop_y": 0, "crop_w": 1, "crop_h": 1 }
    }
  }
}
```

`styles` 共 20 个 key：`meta_line1`、`meta_line2`、`personal_header`、`rank`、`player_name`、`round_role`、`round_score`、`extra_label`、`extra_detail`、`total`、`faction_meta`、`faction_header`、`faction_group_title`、`faction_group_sub`、`faction_rank`、`faction_name`、`faction_points`、`lineup_meta1`、`lineup_meta2`、`lineup_name`。

`regions` 共 5 个 key：`personal_table`、`personal_meta1`、`personal_meta2`、`faction_table`、`faction_meta`。

---

## 说明

- 默认字体为 `Microsoft YaHei`（微软雅黑）；如需其他字体，请确保系统已安装且包含中文字形。
- xlsx 支持 `inlineStr`、共享字符串、普通数值/字符串单元格；不支持旧版 `.xls` 与宏。
- 仅支持 Windows（Windows 原生图标资源、UAC 清单与 `QDesktopServices` 可选外部打开）。
- 本仓库目前未附加开源许可证；如要公开分发，请先选择合适的许可证。

---

## 版本记录

### v1.2.0（2026-12-30）

- 出战表照片拖动吸附：照片可见内容底边 ↔ 姓名木牌上边缘、照片中心 ↔ 槽位中线；12 屏幕像素阈值，吸附时显示金色参考线，按住 Alt 可临时关闭。
- 自动统一面部大小：读取照片目录下 `faces.json` 的人脸宽度，未手动调整的照片按目标脸宽 72px 自动缩放（限制 78%–150%）；可在「出战表」页开关，手动调整（X/Y/缩放/裁切）优先于自动缩放。
- 照片槽位裁剪与前后层级：照片裁剪在各自槽位内，标题牌/姓名木牌/门派 logo/姓名位于照片上层，生成与预览使用同一套裁剪与覆盖层顺序。
- 默认照片位置改为「内容底边贴住姓名木牌上边缘」（内容过高时顶边贴住槽位上边界，底部由槽位裁剪隐藏）。
- 裁切功能保持可用：裁切后仍可拖动/缩放/清除裁切/恢复默认；新增 `lineup.auto_face_size` 配置字段（默认 `true`）。
- 版本号升至 1.2.0。

### v1.1.0（2026-12-30）

- 新增「出战表」生成：`出战表<日期>.png`（无投食二维码）与 `出战表<日期>-投食.png`（带投食二维码）；12 位参战选手顺序取自当日积分表选手行，门派与 logo 通过 `选手名单.xlsx` 匹配，照片从可自定义目录按选手名匹配并只索引指定后缀（默认 `-彩`）。
- 出战表底图（无投食 / 带投食二维码）、照片索引目录、照片后缀、输出目录均可在「出战表」页设置。
- 出战表预览支持选中单个选手照片、拖动、滚轮缩放、裁切模式拖拽裁切；照片的 X/Y/缩放/裁切按选手名持久化在 `config.json` 的 `lineup.photos`。
- 样式区域由 17 个扩展到 20 个（新增出战表木牌两行与选手姓名）。
- 界面新增「出战表」页签和预览模式，版本号升至 1.1.0。

### v1.0.0（2026-12-30）

- 首个公开发布版本；程序名与可执行文件改为英文：**Zhanbao Generator** / `ZhanbaoGenerator.exe`。
- 完全使用 Qt 6.8.3（C++17 / Qt Widgets）实现：界面、预览、绘制、xlsx 解析与输出查看。
- 新增表格网格样式定制：内网格线、外框线、附加分小行线、个人表头底色与分隔线，支持颜色、粗细、线型（实线/虚线/点线/点划线）与加粗。
- 17 个区域文字样式（字体/字号/加粗/斜体/下划线/颜色/描边）、门派 logo 全局与单门派缩放、5 个生成区域（数值/鼠标框选）、预览缩放平移、内置输出窗口。
- 界面显示版本号 `v1.0.0`，exe 嵌入版本资源（FileVersion/ProductVersion 1.0.0）。
- 仓库与发布包均不包含 Excel、门派 logo、底图等私有数据文件。

完整记录见 [CHANGELOG.md](CHANGELOG.md)。
