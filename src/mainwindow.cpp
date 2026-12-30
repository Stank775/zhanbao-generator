#include "mainwindow.h"
#include "ui.h"
#include "zberror.h"
#include "renderer.h"
#include "textdraw.h"
#include "previewwidget.h"
#include "outputbrowser.h"
#include "xlsx.h"
#include "version.h"
#include <QApplication>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QComboBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QRadioButton>
#include <QPushButton>
#include <QTabWidget>
#include <QScrollArea>
#include <QFrame>
#include <QTimer>
#include <QMessageBox>
#include <QFileDialog>
#include <QColorDialog>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QImageReader>
#include <QCoreApplication>
#include <QCloseEvent>
#include <QRegularExpression>
#include <QFont>
#include <cmath>

namespace
{
QLabel* makeLabel(const QString& text)
{
    return new QLabel(text);
}

QLabel* makeMuted(const QString& text, bool wrap = true)
{
    QLabel* l = new QLabel(text);
    l->setWordWrap(wrap);
    l->setStyleSheet(QStringLiteral("color: #8A7F6C;"));
    QFont f = l->font();
    f.setPointSizeF(8.5);
    l->setFont(f);
    return l;
}

QLineEdit* makeEdit()
{
    return new QLineEdit();
}

QPushButton* makeBtn(const QString& text, bool primary = false)
{
    QPushButton* b = new QPushButton(text);
    if (primary) b->setProperty("primary", true);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QSpinBox* makeSpin(int lo, int hi, int val = 0)
{
    QSpinBox* s = new QSpinBox();
    s->setRange(lo, hi);
    s->setValue(val);
    return s;
}

QDoubleSpinBox* makeDSpin(double lo, double hi, double step, int decimals)
{
    QDoubleSpinBox* s = new QDoubleSpinBox();
    s->setRange(lo, hi);
    s->setSingleStep(step);
    s->setDecimals(decimals);
    return s;
}

QComboBox* makeStyleCombo()
{
    QComboBox* c = new QComboBox();
    c->addItem(QStringLiteral("实线"), QStringLiteral("solid"));
    c->addItem(QStringLiteral("虚线"), QStringLiteral("dash"));
    c->addItem(QStringLiteral("点线"), QStringLiteral("dot"));
    c->addItem(QStringLiteral("点划线"), QStringLiteral("dashdot"));
    return c;
}

QHBoxLayout* row()
{
    QHBoxLayout* h = new QHBoxLayout();
    h->setSpacing(8);
    return h;
}
} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    m_appDir = QCoreApplication::applicationDirPath();
    m_cfgPath = QDir(m_appDir).filePath(QStringLiteral("config.json"));
    m_logoDir = QDir(m_appDir).filePath(QStringLiteral("门派logo"));
    m_cfg = ConfigStore::load(m_cfgPath, m_appDir);

    m_sampleTexts = QStringList{
        QStringLiteral("12月29日 20:00 常规赛"), QStringLiteral("第一局：预女猎白"),
        QStringLiteral("附加分"), QStringLiteral("1"), QStringLiteral("轻松熊"),
        QStringLiteral("平民"), QStringLiteral("+5"), QStringLiteral("第一局"),
        QStringLiteral("彩蛋+1 mvp+2"), QStringLiteral("14.5"),
        QStringLiteral("12月29日 常规赛"), QStringLiteral("名次"), QStringLiteral("A组"),
        QStringLiteral("（第十二天）"), QStringLiteral("三"), QStringLiteral("疯狂星期天"),
        QStringLiteral("142.5")};

    setWindowTitle(QStringLiteral(ZB_APP_NAME) + QStringLiteral(" ") + QStringLiteral(ZB_APP_VERSION_TAG));
    setWindowIcon(QIcon(QDir(m_appDir).filePath(QStringLiteral("图标.ico"))));
    setMinimumSize(1120, 720);
    resize(1500, 920);

    ensureDefaults();
    buildUi();
    loadCfgToUi();

    m_previewTimer = new QTimer(this);
    m_previewTimer->setSingleShot(true);
    connect(m_previewTimer, &QTimer::timeout, this, [this]() { updatePreviewNow(); });
    m_saveTimer = new QTimer(this);
    m_saveTimer->setSingleShot(true);
    connect(m_saveTimer, &QTimer::timeout, this, [this]() { saveCfgNow(); });

    attachEvents();
    m_loading = false;
    QTimer::singleShot(0, this, [this]() { updatePreviewNow(); });
}

// ============================================================ 默认值 / 探测
QString MainWindow::firstExisting(const QStringList& names) const
{
    for (const QString& n : names)
    {
        QString p = QDir(m_appDir).filePath(n);
        if (QFile::exists(p)) return p;
    }
    return QString();
}

QString MainWindow::findDaily() const
{
    QDir d(m_appDir);
    QFileInfoList files = d.entryInfoList(QStringList() << QStringLiteral("*.xlsx"), QDir::Files);
    std::sort(files.begin(), files.end(), [](const QFileInfo& a, const QFileInfo& b) {
        return a.lastModified() > b.lastModified();
    });
    for (const QFileInfo& fi : files)
    {
        QString n = fi.fileName();
        if (n.startsWith(QStringLiteral("~$"))) continue;
        if (n.contains(QStringLiteral("S1门派积分"))) continue;
        if (n.contains(QStringLiteral("选手名单"))) continue;
        try
        {
            XlsxBook wb(fi.absoluteFilePath());
            for (const QString& sn : wb.names())
                if (sn.contains(QStringLiteral("战报"))) return fi.absoluteFilePath();
        }
        catch (...) {}
    }
    return QString();
}

QString MainWindow::deriveDate(const QString& stem)
{
    static const QRegularExpression re(QStringLiteral("(\\d{1,2})[.\\-_月](\\d{1,2})"));
    QRegularExpressionMatch m = re.match(stem);
    if (m.hasMatch())
        return QStringLiteral("%1月%2日").arg(m.captured(1).toInt()).arg(m.captured(2).toInt());
    return QString();
}

QString MainWindow::dateTag(const QString& date)
{
    static const QRegularExpression re(QStringLiteral("(\\d{1,2})\\s*月\\s*(\\d{1,2})\\s*日"));
    QRegularExpressionMatch m = re.match(date);
    if (m.hasMatch())
        return QStringLiteral("%1.%2").arg(m.captured(1).toInt()).arg(m.captured(2).toInt());
    return QString();
}

QString MainWindow::fileDateTag(const QString& path)
{
    QString stem = QFileInfo(path).completeBaseName();
    static const QRegularExpression re(QStringLiteral("(\\d{1,2})[.\\-_](\\d{1,2})"));
    QRegularExpressionMatch m = re.match(stem);
    if (m.hasMatch())
        return QStringLiteral("%1.%2").arg(m.captured(1).toInt()).arg(m.captured(2).toInt());
    return stem;
}

QSize MainWindow::imageSize(const QString& path)
{
    QImageReader reader(path);
    QSize s = reader.size();
    return s.isValid() ? s : QSize();
}

RegionCfg MainWindow::scaledDefault(const QString& key) const
{
    RegionCfg d = Renderer::defaultRegion(key);
    bool personal = (key == Renderer::R_PTABLE || key == Renderer::R_PMETA1 || key == Renderer::R_PMETA2);
    QString bp = personal ? m_cfg.files.base_personal : m_cfg.files.base_faction;
    const double refW = 1080.0, refH = personal ? 2320.0 : 2199.0;
    QSize sz;
    if (!bp.isEmpty() && QFile::exists(bp)) sz = imageSize(bp);
    if (!sz.isValid() || sz.isEmpty()) sz = QSize(1080, int(refH));
    return RegionCfg(std::round(d.x * sz.width() / refW), std::round(d.y * sz.height() / refH),
                     std::round(d.w * sz.width() / refW), std::round(d.h * sz.height() / refH));
}

void MainWindow::ensureDefaults()
{
    if (m_cfg.outputs.personal_dir.trimmed().isEmpty())
        m_cfg.outputs.personal_dir = QDir(m_appDir).filePath(QStringLiteral("输出"));
    if (m_cfg.outputs.faction_dir.trimmed().isEmpty())
        m_cfg.outputs.faction_dir = QDir(m_appDir).filePath(QStringLiteral("输出"));
    if (m_cfg.files.daily.isEmpty() || !QFile::exists(m_cfg.files.daily))
        m_cfg.files.daily = findDaily();
    if (m_cfg.files.roster.isEmpty() || !QFile::exists(m_cfg.files.roster))
        m_cfg.files.roster = firstExisting({QStringLiteral("选手名单.xlsx")});
    if (m_cfg.files.faction_xlsx.isEmpty() || !QFile::exists(m_cfg.files.faction_xlsx))
        m_cfg.files.faction_xlsx = firstExisting({QStringLiteral("S1门派积分.xlsx")});
    if (m_cfg.files.base_personal.isEmpty() || !QFile::exists(m_cfg.files.base_personal))
        m_cfg.files.base_personal = firstExisting({QStringLiteral("底图1.png"), QStringLiteral("模板\\个人积分底图.png"),
                                                   QStringLiteral("底图.png"), QStringLiteral("个人积分底图.png"),
                                                   QStringLiteral("个人积分.png")});
    if (m_cfg.files.base_faction.isEmpty() || !QFile::exists(m_cfg.files.base_faction))
        m_cfg.files.base_faction = firstExisting({QStringLiteral("门牌-底图1.png"), QStringLiteral("门派-底图1.png"),
                                                  QStringLiteral("门派-底图.png"), QStringLiteral("模板\\门派积分底图.png"),
                                                  QStringLiteral("门派积分底图.png"), QStringLiteral("门派积分.png")});
    if (m_cfg.meta.time.trimmed().isEmpty()) m_cfg.meta.time = QStringLiteral("20:00");
    if (m_cfg.meta.stage.trimmed().isEmpty()) m_cfg.meta.stage = QStringLiteral("常规赛");
    if (m_cfg.meta.date.isEmpty() && !m_cfg.files.daily.isEmpty())
        m_cfg.meta.date = deriveDate(QFileInfo(m_cfg.files.daily).completeBaseName());

    for (const KeyLabel& kl : Renderer::regionList())
    {
        auto it = m_cfg.regions.find(kl.key);
        if (it == m_cfg.regions.end() || it.value().w <= 1 || it.value().h <= 1)
            m_cfg.regions[kl.key] = scaledDefault(kl.key);
    }
    if (m_cfg.view.selected_region.isEmpty())
        m_cfg.view.selected_region = Renderer::R_PTABLE;
}

// ============================================================ UI 构建
QWidget* MainWindow::wrapPage(QWidget* inner)
{
    QScrollArea* sa = new QScrollArea();
    sa->setWidgetResizable(true);
    sa->setFrameShape(QFrame::NoFrame);
    sa->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sa->setStyleSheet(QStringLiteral(
        "QScrollArea { background: transparent; border: none; }"
        "QScrollArea > QWidget { background: transparent; }"
        "QScrollArea > QWidget > QWidget { background: transparent; }"));
    sa->setWidget(inner);
    return sa;
}

void MainWindow::buildUi()
{
    QWidget* central = new QWidget(this);
    setCentralWidget(central);
    QVBoxLayout* root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ---------- 顶部品牌栏 ----------
    QWidget* header = new QWidget(central);
    header->setObjectName(QStringLiteral("headerBar"));
    header->setStyleSheet(QStringLiteral("QWidget#headerBar { background: #115E59; }"));
    header->setFixedHeight(64);
    QHBoxLayout* hl = new QHBoxLayout(header);
    hl->setContentsMargins(18, 0, 18, 0);
    hl->setSpacing(16);
    QLabel* lblTitle = new QLabel(QStringLiteral(ZB_APP_NAME), header);
    {
        QFont f = lblTitle->font();
        f.setPointSizeF(17);
        f.setBold(true);
        lblTitle->setFont(f);
        lblTitle->setStyleSheet(QStringLiteral("color: #FFFFFF;"));
    }
    QLabel* lblVer = new QLabel(QStringLiteral(ZB_APP_VERSION_TAG), header);
    {
        QFont f = lblVer->font();
        f.setPointSizeF(8.5);
        f.setBold(true);
        lblVer->setFont(f);
        lblVer->setStyleSheet(QStringLiteral(
            "color: #D6F3EE; background: rgba(255,255,255,28);"
            "border: 1px solid rgba(255,255,255,70); border-radius: 8px; padding: 1px 7px;"));
        lblVer->setToolTip(QStringLiteral("版本 ") + QStringLiteral(ZB_APP_VERSION));
    }
    QLabel* lblSub = new QLabel(QStringLiteral("华山论剑 · 每日战报一键生成"), header);
    {
        QFont f = lblSub->font();
        f.setPointSizeF(10);
        lblSub->setFont(f);
        lblSub->setStyleSheet(QStringLiteral("color: #BFE8E1;"));
    }
    QLabel* lblTag = new QLabel(QStringLiteral("实时预览 · 区域框选 · 分区文字样式 · 网格定制 · Qt"), header);
    {
        QFont f = lblTag->font();
        f.setPointSizeF(8.5);
        lblTag->setFont(f);
        lblTag->setStyleSheet(QStringLiteral("color: #9FD9D1;"));
    }
    hl->addWidget(lblTitle);
    hl->addWidget(lblVer);
    hl->addWidget(lblSub);
    hl->addStretch(1);
    hl->addWidget(lblTag);
    root->addWidget(header);

    // ---------- 主体 ----------
    QWidget* content = new QWidget(central);
    QHBoxLayout* cl = new QHBoxLayout(content);
    cl->setContentsMargins(12, 10, 12, 4);
    cl->setSpacing(8);

    // 左侧页签
    QWidget* left = new QWidget(content);
    left->setFixedWidth(604);
    QVBoxLayout* ll = new QVBoxLayout(left);
    ll->setContentsMargins(0, 0, 0, 0);
    m_tabs = new QTabWidget(left);
    {
        QFont f = m_tabs->font();
        f.setPointSizeF(9.5);
        f.setBold(true);
        m_tabs->setFont(f);
    }
    ll->addWidget(m_tabs);
    m_tabs->addTab(wrapPage(buildContentPage()), QStringLiteral("内容"));
    m_tabs->addTab(wrapPage(buildStylePage()), QStringLiteral("样式"));
    m_tabs->addTab(wrapPage(buildGridPage()), QStringLiteral("网格"));
    m_tabs->addTab(wrapPage(buildLogoPage()), QStringLiteral("Logo/输出"));
    m_tabs->addTab(wrapPage(buildRegionPage()), QStringLiteral("区域"));

    // 右侧预览
    QWidget* right = new QWidget(content);
    QVBoxLayout* rl = new QVBoxLayout(right);
    rl->setContentsMargins(0, 0, 0, 0);
    CardWidget* previewCard = new CardWidget(QStringLiteral("实时预览"), right);
    previewCard->body->setContentsMargins(12, 38, 12, 12);
    previewCard->body->setSpacing(6);

    QWidget* toolbar1 = new QWidget(previewCard);
    QHBoxLayout* t1 = row();
    t1->setContentsMargins(0, 0, 0, 0);
    m_rbPersonal = new QRadioButton(QStringLiteral("个人积分"), toolbar1);
    m_rbFaction = new QRadioButton(QStringLiteral("门派积分"), toolbar1);
    m_rbPersonal->setChecked(true);
    m_chkAutoRefresh = new QCheckBox(QStringLiteral("自动刷新"), toolbar1);
    m_chkAutoRefresh->setChecked(true);
    m_btnRefresh = makeBtn(QStringLiteral("刷新预览"));
    m_btnRefresh->setMinimumWidth(82);
    t1->addWidget(m_rbPersonal);
    t1->addWidget(m_rbFaction);
    t1->addWidget(m_chkAutoRefresh);
    t1->addWidget(m_btnRefresh);
    t1->addStretch(1);
    toolbar1->setLayout(t1);
    toolbar1->setFixedHeight(32);

    QWidget* toolbar2 = new QWidget(previewCard);
    QHBoxLayout* t2 = row();
    t2->setContentsMargins(0, 0, 0, 0);
    m_chkShowRegions = new QCheckBox(QStringLiteral("显示区域"), toolbar2);
    m_chkShowRegions->setChecked(true);
    m_btnFit = makeBtn(QStringLiteral("适应窗口"));
    m_btnZoomOut = makeBtn(QStringLiteral("－"));
    m_btnZoomIn = makeBtn(QStringLiteral("＋"));
    m_btnZoomOut->setFixedWidth(32);
    m_btnZoomIn->setFixedWidth(32);
    m_lblZoom = new QLabel(QStringLiteral("缩放 100%"), toolbar2);
    {
        QFont f = m_lblZoom->font();
        f.setPointSizeF(8.5);
        m_lblZoom->setFont(f);
    }
    QLabel* hint = makeMuted(QStringLiteral("Ctrl+滚轮缩放 · 左键拖动平移"), false);
    t2->addWidget(m_chkShowRegions);
    t2->addWidget(m_btnFit);
    t2->addWidget(m_btnZoomOut);
    t2->addWidget(m_btnZoomIn);
    t2->addWidget(m_lblZoom);
    t2->addSpacing(6);
    t2->addWidget(hint);
    t2->addStretch(1);
    toolbar2->setLayout(t2);
    toolbar2->setFixedHeight(30);

    m_preview = new PreviewWidget(previewCard);
    previewCard->body->addWidget(toolbar1);
    previewCard->body->addWidget(toolbar2);
    previewCard->body->addWidget(m_preview, 1);
    rl->addWidget(previewCard);
    cl->addWidget(left);
    cl->addWidget(right, 1);
    root->addWidget(content, 1);

    // ---------- 状态栏 ----------
    QWidget* statusBar = new QWidget(central);
    statusBar->setFixedHeight(26);
    QHBoxLayout* sl = new QHBoxLayout(statusBar);
    sl->setContentsMargins(8, 0, 8, 0);
    sl->setSpacing(4);
    QLabel* dot = new QLabel(QStringLiteral("●"), statusBar);
    dot->setStyleSheet(QStringLiteral("color: #16A34A;"));
    m_lblStatus = new QLabel(QStringLiteral("就绪。请确认文件、填写木牌信息；样式改动会自动刷新预览。"), statusBar);
    {
        QFont f = m_lblStatus->font();
        f.setPointSizeF(8.5);
        m_lblStatus->setFont(f);
    }
    m_lblStatus->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    sl->addWidget(dot);
    sl->addWidget(m_lblStatus, 1);
    root->addWidget(statusBar);
}

QWidget* MainWindow::buildContentPage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);

    // 文件
    CardWidget* cFiles = new CardWidget(QStringLiteral("文件"), page);
    {
        QGridLayout* fg = new QGridLayout();
        fg->setHorizontalSpacing(8);
        fg->setVerticalSpacing(7);
        fg->setColumnMinimumWidth(0, 92);
        fg->setColumnStretch(1, 1);
        const QStringList flabels = {QStringLiteral("当日积分表"), QStringLiteral("个人积分底图"),
                                     QStringLiteral("门派积分表"), QStringLiteral("门派积分底图"),
                                     QStringLiteral("选手名单")};
        QLineEdit* edits[5] = {makeEdit(), makeEdit(), makeEdit(), makeEdit(), makeEdit()};
        m_edDaily = edits[0];
        m_edBaseP = edits[1];
        m_edFactionXlsx = edits[2];
        m_edBaseF = edits[3];
        m_edRoster = edits[4];
        for (int i = 0; i < 5; ++i)
        {
            QPushButton* b = makeBtn(QStringLiteral("浏览"));
            b->setFixedWidth(56);
            fg->addWidget(makeLabel(flabels[i]), i, 0);
            fg->addWidget(edits[i], i, 1);
            fg->addWidget(b, i, 2);
            connect(b, &QPushButton::clicked, this, [this, i]() {
                if (i == 0) browseDaily();
                else if (i == 1) browseFile(m_edBaseP, QStringLiteral("选择个人积分底图"), QStringLiteral("PNG 图片 (*.png);;所有文件 (*)"));
                else if (i == 2) browseFile(m_edFactionXlsx, QStringLiteral("选择门派积分表"), QStringLiteral("Excel 文件 (*.xlsx *.xlsm);;所有文件 (*)"));
                else if (i == 3) browseFile(m_edBaseF, QStringLiteral("选择门派积分底图"), QStringLiteral("PNG 图片 (*.png);;所有文件 (*)"));
                else browseFile(m_edRoster, QStringLiteral("选择选手名单"), QStringLiteral("Excel 文件 (*.xlsx *.xlsm);;所有文件 (*)"));
            });
        }
        cFiles->body->addLayout(fg);
    }
    v->addWidget(cFiles);

    // 木牌信息
    CardWidget* cMeta = new CardWidget(QStringLiteral("木牌信息（手动填写）"), page);
    {
        QGridLayout* mg = new QGridLayout();
        mg->setHorizontalSpacing(8);
        mg->setVerticalSpacing(7);
        mg->setColumnMinimumWidth(0, 78);
        mg->setColumnStretch(5, 1);
        m_edDate = makeEdit(); m_edDate->setFixedWidth(96);
        m_edTime = makeEdit(); m_edTime->setFixedWidth(66);
        m_edStage = makeEdit(); m_edStage->setFixedWidth(84);
        m_edRound = makeEdit(); m_edRound->setFixedWidth(132);
        m_edGroup = makeEdit(); m_edGroup->setFixedWidth(98);
        m_edS1 = makeEdit();
        m_edS2 = makeEdit();
        m_edS3 = makeEdit();
        mg->addWidget(makeLabel(QStringLiteral("日期")), 0, 0);
        mg->addWidget(m_edDate, 0, 1);
        mg->addWidget(makeLabel(QStringLiteral("时间")), 0, 2);
        mg->addWidget(m_edTime, 0, 3);
        mg->addWidget(makeLabel(QStringLiteral("阶段")), 0, 4);
        mg->addWidget(m_edStage, 0, 5);
        mg->addWidget(makeLabel(QStringLiteral("轮次")), 1, 0);
        mg->addWidget(m_edRound, 1, 1);
        mg->addWidget(makeLabel(QStringLiteral("组别")), 1, 2);
        mg->addWidget(m_edGroup, 1, 3);
        mg->addWidget(makeLabel(QStringLiteral("第一局版型")), 2, 0);
        mg->addWidget(m_edS1, 2, 1, 1, 5);
        mg->addWidget(makeLabel(QStringLiteral("第二局版型")), 3, 0);
        mg->addWidget(m_edS2, 3, 1, 1, 5);
        mg->addWidget(makeLabel(QStringLiteral("第三局版型")), 4, 0);
        mg->addWidget(m_edS3, 4, 1, 1, 5);
        cMeta->body->addLayout(mg);
        cMeta->body->addWidget(makeMuted(QStringLiteral(
            "个人第一行 = 日期 时间 阶段 轮次 组别；第二行 = 第一局：… 第二局：… 第三局：…；门派第一行 = 日期 时间 阶段 轮次。\n"
            "门派积分输出目录与个人输出目录在「Logo/输出」页单独设置。")));
    }
    v->addWidget(cMeta);

    // 选项与操作
    {
        QHBoxLayout* chkRow = row();
        m_chkDrawMeta = new QCheckBox(QStringLiteral("把上面的文字写到木牌上"));
        m_chkMakeFaction = new QCheckBox(QStringLiteral("同时生成门派积分图"));
        chkRow->addWidget(m_chkDrawMeta);
        chkRow->addSpacing(20);
        chkRow->addWidget(m_chkMakeFaction);
        chkRow->addStretch(1);
        v->addLayout(chkRow);
    }
    {
        QHBoxLayout* btnRow = row();
        QPushButton* btnGen = makeBtn(QStringLiteral("生成图片"), true);
        btnGen->setFixedHeight(36);
        btnGen->setMinimumWidth(116);
        QPushButton* btnOpenP = makeBtn(QStringLiteral("打开个人输出"));
        btnOpenP->setFixedHeight(32);
        btnOpenP->setMinimumWidth(108);
        QPushButton* btnOpenF = makeBtn(QStringLiteral("打开门派输出"));
        btnOpenF->setFixedHeight(32);
        btnOpenF->setMinimumWidth(108);
        QPushButton* btnExit = makeBtn(QStringLiteral("退出"));
        btnExit->setFixedHeight(32);
        btnExit->setMinimumWidth(68);
        btnRow->addWidget(btnGen);
        btnRow->addWidget(btnOpenP);
        btnRow->addWidget(btnOpenF);
        btnRow->addStretch(1);
        btnRow->addWidget(btnExit);
        v->addLayout(btnRow);
        connect(btnGen, &QPushButton::clicked, this, [this]() { generate(); });
        connect(btnOpenP, &QPushButton::clicked, this, [this]() { openOutDir(true); });
        connect(btnOpenF, &QPushButton::clicked, this, [this]() { openOutDir(false); });
        connect(btnExit, &QPushButton::clicked, this, [this]() { close(); });
    }
    v->addStretch(1);
    return page;
}

QWidget* MainWindow::buildStylePage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);

    CardWidget* cSel = new CardWidget(QStringLiteral("选择要修改的区域"), page);
    {
        QHBoxLayout* h = row();
        m_cbRegion = new QComboBox();
        h->addWidget(makeLabel(QStringLiteral("区域")));
        h->addWidget(m_cbRegion, 1);
        cSel->body->addLayout(h);
    }
    v->addWidget(cSel);

    CardWidget* cSample = new CardWidget(QStringLiteral("当前样式示例"), page);
    {
        m_sample = new SampleWidget();
        m_sample->setFixedHeight(70);
        cSample->body->addWidget(m_sample);
        cSample->body->addWidget(makeMuted(QStringLiteral("示例与右侧预览会随样式改动即时更新（示例会自动缩小以放入框内）。")));
    }
    v->addWidget(cSample);

    CardWidget* cFont = new CardWidget(QStringLiteral("字体与字形"), page);
    {
        QHBoxLayout* h1 = row();
        m_cbFont = new QComboBox();
        h1->addWidget(makeLabel(QStringLiteral("字体")));
        h1->addWidget(m_cbFont, 1);
        h1->addWidget(makeMuted(QStringLiteral("（系统已安装字体）"), false));
        cFont->body->addLayout(h1);

        QHBoxLayout* h2 = row();
        m_spSize = makeSpin(6, 240, 21);
        m_spSize->setFixedWidth(64);
        m_chkBold = new QCheckBox(QStringLiteral("加粗"));
        m_chkItalic = new QCheckBox(QStringLiteral("斜体"));
        m_chkUnderline = new QCheckBox(QStringLiteral("下划线"));
        h2->addWidget(makeLabel(QStringLiteral("字号")));
        h2->addWidget(m_spSize);
        h2->addSpacing(8);
        h2->addWidget(m_chkBold);
        h2->addWidget(m_chkItalic);
        h2->addWidget(m_chkUnderline);
        h2->addStretch(1);
        cFont->body->addLayout(h2);

        QHBoxLayout* h3 = row();
        m_btnColor = makeBtn(QStringLiteral("#000000"));
        m_btnColor->setFixedSize(96, 28);
        h3->addWidget(makeLabel(QStringLiteral("文字颜色")));
        h3->addWidget(m_btnColor);
        h3->addWidget(makeMuted(QStringLiteral("点击选色"), false));
        h3->addStretch(1);
        cFont->body->addLayout(h3);
    }
    v->addWidget(cFont);

    CardWidget* cStroke = new CardWidget(QStringLiteral("描边"), page);
    {
        QHBoxLayout* h1 = row();
        m_spStrokeW = makeSpin(0, 30, 0);
        m_spStrokeW->setFixedWidth(64);
        h1->addWidget(makeLabel(QStringLiteral("描边粗细")));
        h1->addWidget(m_spStrokeW);
        h1->addWidget(makeMuted(QStringLiteral("0 = 无描边"), false));
        h1->addStretch(1);
        cStroke->body->addLayout(h1);

        QHBoxLayout* h2 = row();
        m_btnStrokeColor = makeBtn(QStringLiteral("#000000"));
        m_btnStrokeColor->setFixedSize(96, 28);
        h2->addWidget(makeLabel(QStringLiteral("描边颜色")));
        h2->addWidget(m_btnStrokeColor);
        h2->addStretch(1);
        cStroke->body->addLayout(h2);
    }
    v->addWidget(cStroke);

    {
        QHBoxLayout* h = row();
        QPushButton* btnReset1 = makeBtn(QStringLiteral("恢复当前区域默认"));
        btnReset1->setMinimumWidth(140);
        btnReset1->setFixedHeight(32);
        QPushButton* btnResetAll = makeBtn(QStringLiteral("全部恢复默认"));
        btnResetAll->setMinimumWidth(122);
        btnResetAll->setFixedHeight(32);
        h->addWidget(btnReset1);
        h->addWidget(btnResetAll);
        h->addStretch(1);
        v->addLayout(h);
        connect(btnReset1, &QPushButton::clicked, this, [this]() { resetCurrentStyle(); });
        connect(btnResetAll, &QPushButton::clicked, this, [this]() { resetAllStyles(); });
    }
    v->addWidget(makeMuted(QStringLiteral("提示：所有设置自动保存到 config.json；字体列表为系统已安装字体（部分西文字体不支持中文）。")));
    v->addStretch(1);
    return page;
}

QWidget* MainWindow::buildGridPage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);

    CardWidget* cGrid = new CardWidget(QStringLiteral("表格网格样式（所有图片通用，实时生效）"), page);
    {
        m_chkGridShow = new QCheckBox(QStringLiteral("显示网格线（取消后隐藏所有表格线，仅保留单元格底色）"));
        cGrid->body->addWidget(m_chkGridShow);

        QGridLayout* g = new QGridLayout();
        g->setHorizontalSpacing(8);
        g->setVerticalSpacing(7);
        g->setColumnMinimumWidth(0, 112);
        g->addWidget(makeMuted(QString(), false), 0, 0);
        QLabel* hc = makeMuted(QStringLiteral("颜色"), false); g->addWidget(hc, 0, 1);
        QLabel* hw = makeMuted(QStringLiteral("粗细"), false); g->addWidget(hw, 0, 2);
        QLabel* hs = makeMuted(QStringLiteral("线型"), false); g->addWidget(hs, 0, 3);
        QLabel* hb = makeMuted(QStringLiteral("加粗"), false); g->addWidget(hb, 0, 4);

        auto addRow = [&](int r, const QString& name, QPushButton*& colorBtn, QDoubleSpinBox*& wSpin,
                          QComboBox*& styleCombo, QCheckBox*& boldChk) {
            g->addWidget(makeLabel(name), r, 0);
            colorBtn = makeBtn(QStringLiteral("#000000"));
            colorBtn->setFixedSize(96, 28);
            g->addWidget(colorBtn, r, 1);
            wSpin = makeDSpin(0.5, 12.0, 0.5, 1);
            wSpin->setFixedWidth(68);
            g->addWidget(wSpin, r, 2);
            styleCombo = makeStyleCombo();
            styleCombo->setFixedWidth(92);
            g->addWidget(styleCombo, r, 3);
            boldChk = new QCheckBox(QStringLiteral("加粗"));
            g->addWidget(boldChk, r, 4);
        };
        addRow(1, QStringLiteral("内网格线"), m_btnGridInnerColor, m_spGridInnerW, m_cbGridInnerStyle, m_chkGridInnerBold);
        addRow(2, QStringLiteral("外框线"), m_btnGridOuterColor, m_spGridOuterW, m_cbGridOuterStyle, m_chkGridOuterBold);
        addRow(3, QStringLiteral("附加分小行线"), m_btnGridExtraColor, m_spGridExtraW, m_cbGridExtraStyle, m_chkGridExtraBold);
        g->setColumnStretch(4, 1);
        cGrid->body->addLayout(g);
    }
    v->addWidget(cGrid);

    CardWidget* cHead = new CardWidget(QStringLiteral("表头（个人积分）"), page);
    {
        QHBoxLayout* h1 = row();
        m_btnGridHeaderBg = makeBtn(QStringLiteral("#000000"));
        m_btnGridHeaderBg->setFixedSize(96, 28);
        h1->addWidget(makeLabel(QStringLiteral("表头底色")));
        h1->addWidget(m_btnGridHeaderBg);
        h1->addStretch(1);
        cHead->body->addLayout(h1);

        QHBoxLayout* h2 = row();
        m_btnGridHeaderSepColor = makeBtn(QStringLiteral("#F0F0F0"));
        m_btnGridHeaderSepColor->setFixedSize(96, 28);
        m_spGridHeaderSepW = makeDSpin(0.5, 12.0, 0.5, 1);
        m_spGridHeaderSepW->setFixedWidth(68);
        m_cbGridHeaderSepStyle = makeStyleCombo();
        m_cbGridHeaderSepStyle->setFixedWidth(92);
        m_chkGridHeaderSepBold = new QCheckBox(QStringLiteral("加粗"));
        h2->addWidget(makeLabel(QStringLiteral("分隔线颜色")));
        h2->addWidget(m_btnGridHeaderSepColor);
        h2->addSpacing(4);
        h2->addWidget(makeLabel(QStringLiteral("粗细")));
        h2->addWidget(m_spGridHeaderSepW);
        h2->addWidget(m_cbGridHeaderSepStyle);
        h2->addWidget(m_chkGridHeaderSepBold);
        h2->addStretch(1);
        cHead->body->addLayout(h2);
    }
    v->addWidget(cHead);

    v->addWidget(makeMuted(QStringLiteral(
        "粗细 = 默认线宽的倍数（1.0 为原版粗细，随底图缩放）；勾选「加粗」= 宽度再 ×2。\n"
        "线型可选实线 / 虚线 / 点线 / 点划线。表头底色与分隔线仅作用于个人积分表头；外框线作用于整张表格四周。\n"
        "修改后与右侧预览同步，并自动保存到 config.json 的 grid 字段。")));

    {
        QHBoxLayout* h = row();
        QPushButton* btnReset = makeBtn(QStringLiteral("恢复默认网格样式"));
        btnReset->setFixedHeight(32);
        btnReset->setMinimumWidth(150);
        h->addWidget(btnReset);
        h->addStretch(1);
        v->addLayout(h);
        connect(btnReset, &QPushButton::clicked, this, [this]() { resetGrid(); });
    }
    v->addStretch(1);
    return page;
}

QWidget* MainWindow::buildLogoPage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);

    CardWidget* cLogo = new CardWidget(QStringLiteral("门派 logo 缩放"), page);
    {
        QHBoxLayout* h1 = row();
        m_spLogoGlobal = makeSpin(30, 200, 100);
        m_spLogoGlobal->setFixedWidth(64);
        h1->addWidget(makeLabel(QStringLiteral("全局缩放")));
        h1->addWidget(m_spLogoGlobal);
        h1->addWidget(makeLabel(QStringLiteral("%（100 = 原大小）")));
        h1->addStretch(1);
        cLogo->body->addLayout(h1);

        QHBoxLayout* h2 = row();
        m_cbLogoFaction = new QComboBox();
        m_cbLogoFaction->setMinimumWidth(142);
        m_chkLogoIndiv = new QCheckBox(QStringLiteral("单独设置"));
        m_spLogoIndiv = makeSpin(30, 200, 100);
        m_spLogoIndiv->setFixedWidth(64);
        h2->addWidget(makeLabel(QStringLiteral("单个门派")));
        h2->addWidget(m_cbLogoFaction);
        h2->addWidget(m_chkLogoIndiv);
        h2->addWidget(m_spLogoIndiv);
        h2->addWidget(makeLabel(QStringLiteral("%")));
        h2->addStretch(1);
        cLogo->body->addLayout(h2);

        QHBoxLayout* h3 = row();
        m_btnLogoReset = makeBtn(QStringLiteral("全部恢复 100%"));
        m_btnLogoReset->setFixedHeight(30);
        m_btnLogoReset->setMinimumWidth(130);
        h3->addWidget(m_btnLogoReset);
        h3->addStretch(1);
        cLogo->body->addLayout(h3);

        cLogo->body->addWidget(makeMuted(QStringLiteral(
            "说明：先按统一规则（裁透明边、近似等面积、不超 92 方框）摆放，再乘以缩放倍数。\n"
            "可在上面选某个门派单独设置（其余用全局值）；放大时最多约 116 像素宽，\n"
            "选手名会自动右移并缩小，不会遮挡 ID；受行高限制，方形 logo 放到约 120%~135% 即到上限。")));
    }
    v->addWidget(cLogo);

    CardWidget* cOut = new CardWidget(QStringLiteral("生成图片输出位置（个人 / 门派 可分别设置）"), page);
    {
        auto addOutRow = [&](const QString& labelText, QLineEdit*& edit, bool personal) {
            QHBoxLayout* h = row();
            QLabel* lb = makeLabel(labelText);
            lb->setMinimumWidth(84);
            edit = makeEdit();
            QPushButton* bSel = makeBtn(QStringLiteral("选择"));
            bSel->setFixedWidth(56);
            QPushButton* bOpen = makeBtn(QStringLiteral("打开"));
            bOpen->setFixedWidth(56);
            h->addWidget(lb);
            h->addWidget(edit, 1);
            h->addWidget(bSel);
            h->addWidget(bOpen);
            cOut->body->addLayout(h);
            connect(bSel, &QPushButton::clicked, this, [this, edit, labelText]() {
                browseFolder(edit, labelText == QStringLiteral("个人积分输出") ? QStringLiteral("选择个人积分输出文件夹") : QStringLiteral("选择门派积分输出文件夹"));
            });
            connect(bOpen, &QPushButton::clicked, this, [this, personal]() { openOutDir(personal); });
        };
        addOutRow(QStringLiteral("个人积分输出"), m_edOutP, true);
        addOutRow(QStringLiteral("门派积分输出"), m_edOutF, false);
        cOut->body->addWidget(makeMuted(QStringLiteral(
            "两张图可以保存到相同或不同的文件夹（默认：程序目录下的「输出」）。\n"
            "所有设置（文件、木牌信息、样式、网格、logo 缩放、输出目录、区域、预览缩放）都会保存到 config.json。")));
    }
    v->addWidget(cOut);
    v->addStretch(1);
    return page;
}

QWidget* MainWindow::buildRegionPage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);

    CardWidget* cGeo = new CardWidget(QStringLiteral("生成区域自定义（鼠标框选 / 数值指定）"), page);
    {
        QHBoxLayout* h1 = row();
        m_cbRegions = new QComboBox();
        h1->addWidget(makeLabel(QStringLiteral("区域")));
        h1->addWidget(m_cbRegions, 1);
        cGeo->body->addLayout(h1);

        QHBoxLayout* h2 = row();
        m_spRX = makeSpin(0, 5000); m_spRX->setFixedWidth(76);
        m_spRY = makeSpin(0, 5000); m_spRY->setFixedWidth(76);
        m_spRW = makeSpin(10, 5000, 100); m_spRW->setFixedWidth(76);
        m_spRH = makeSpin(10, 5000, 100); m_spRH->setFixedWidth(76);
        h2->addWidget(makeLabel(QStringLiteral("X")));
        h2->addWidget(m_spRX);
        h2->addSpacing(8);
        h2->addWidget(makeLabel(QStringLiteral("Y")));
        h2->addWidget(m_spRY);
        h2->addSpacing(8);
        h2->addWidget(makeLabel(QStringLiteral("宽")));
        h2->addWidget(m_spRW);
        h2->addSpacing(8);
        h2->addWidget(makeLabel(QStringLiteral("高")));
        h2->addWidget(m_spRH);
        h2->addStretch(1);
        cGeo->body->addLayout(h2);

        QHBoxLayout* h3 = row();
        m_btnRegionApply = makeBtn(QStringLiteral("应用数值"));
        m_btnRegionApply->setFixedHeight(30);
        m_btnRegionApply->setMinimumWidth(100);
        m_btnRegionReset = makeBtn(QStringLiteral("恢复该区域默认"));
        m_btnRegionReset->setFixedHeight(30);
        m_btnRegionReset->setMinimumWidth(138);
        h3->addWidget(m_btnRegionApply);
        h3->addWidget(m_btnRegionReset);
        h3->addStretch(1);
        cGeo->body->addLayout(h3);

        m_chkRegionMode = new QCheckBox(QStringLiteral("在右侧预览图上用鼠标框选区域（勾选后左键拖拽=框选；不勾选时左键拖动=平移）"));
        cGeo->body->addWidget(m_chkRegionMode);
        cGeo->body->addWidget(makeMuted(QStringLiteral(
            "坐标基于底图像素（个人底图 1080×2320 / 门派底图 1080×2199）。\n"
            "框选：勾选上面选项后，在预览图上按住左键拖拽即可；数值：直接改 X / Y / 宽 / 高 自动生效。\n"
            "每个区域在预览上以彩色框显示，并随 config.json 保存。")));
    }
    v->addWidget(cGeo);
    v->addStretch(1);
    return page;
}

// ============================================================ 加载配置到界面
void MainWindow::loadCfgToUi()
{
    m_edDaily->setText(m_cfg.files.daily);
    m_edBaseP->setText(m_cfg.files.base_personal);
    m_edFactionXlsx->setText(m_cfg.files.faction_xlsx);
    m_edBaseF->setText(m_cfg.files.base_faction);
    m_edRoster->setText(m_cfg.files.roster);
    m_edDate->setText(m_cfg.meta.date);
    m_edTime->setText(m_cfg.meta.time);
    m_edStage->setText(m_cfg.meta.stage);
    m_edRound->setText(m_cfg.meta.round);
    m_edGroup->setText(m_cfg.meta.group);
    m_edS1->setText(m_cfg.meta.setup1);
    m_edS2->setText(m_cfg.meta.setup2);
    m_edS3->setText(m_cfg.meta.setup3);
    m_chkDrawMeta->setChecked(m_cfg.options.draw_meta);
    m_chkMakeFaction->setChecked(m_cfg.options.make_faction);
    m_edOutP->setText(m_cfg.outputs.personal_dir);
    m_edOutF->setText(m_cfg.outputs.faction_dir);

    m_cbFont->clear();
    m_cbFont->addItems(TextDraw::fontNames());

    m_cbLogoFaction->clear();
    m_cbLogoFaction->addItems(ReportData::logoFactionNames(m_logoDir));
    if (m_cbLogoFaction->count() > 0) m_cbLogoFaction->setCurrentIndex(0);

    m_styleKeys.clear();
    m_styleLabels.clear();
    m_cbRegion->clear();
    for (const KeyLabel& kl : Renderer::styleRegionList())
    {
        m_styleKeys << kl.key;
        m_styleLabels << kl.label;
        m_cbRegion->addItem(kl.label);
    }
    m_cbRegion->setCurrentIndex(0);

    m_geoKeys.clear();
    m_geoLabels.clear();
    m_cbRegions->clear();
    for (const KeyLabel& kl : Renderer::regionList())
    {
        m_geoKeys << kl.key;
        m_geoLabels << kl.label;
        m_cbRegions->addItem(kl.label);
    }
    m_cbRegions->setCurrentIndex(0);

    m_suppressLogo = true;
    m_spLogoGlobal->setValue(qBound(30, int(std::lround(m_cfg.logo.global * 100)), 200));
    m_suppressLogo = false;
    loadLogoIndivUi();

    m_rbPersonal->setChecked(true);
    m_chkAutoRefresh->setChecked(m_cfg.view.auto_refresh);
    m_chkShowRegions->setChecked(m_cfg.view.show_regions);
    m_preview->setShowRegions(m_cfg.view.show_regions);
    m_preview->setRegions(m_cfg.regions);

    int tabIdx = m_cfg.view.selected_tab;
    if (tabIdx < 0 || tabIdx >= m_tabs->count()) tabIdx = 0;
    m_tabs->setCurrentIndex(tabIdx);

    loadStyleToUi();
    loadGeoToUi();
    loadGridToUi();
}

void MainWindow::loadLogoIndivUi()
{
    if (m_cbLogoFaction->count() == 0) return;
    QString fam = m_cbLogoFaction->currentText();
    bool has = m_cfg.logo.overrides.contains(fam);
    m_suppressLogo = true;
    m_chkLogoIndiv->setChecked(has);
    if (has)
        m_spLogoIndiv->setValue(qBound(30, int(std::lround(m_cfg.logo.overrides.value(fam) * 100)), 200));
    else
        m_spLogoIndiv->setValue(qBound(30, int(std::lround(m_cfg.logo.global * 100)), 200));
    m_suppressLogo = false;
}

void MainWindow::loadStyleToUi()
{
    if (m_cbRegion->currentIndex() < 0) return;
    m_suppressStyle = true;
    QString key = m_styleKeys.value(m_cbRegion->currentIndex());
    StyleCfg st = m_cfg.styles.value(key);
    int fi = m_cbFont->findText(st.font);
    if (fi >= 0) m_cbFont->setCurrentIndex(fi);
    else if (m_cbFont->count() > 0) m_cbFont->setCurrentIndex(0);
    m_spSize->setValue(qBound(6, int(std::lround(st.size)), 240));
    m_chkBold->setChecked(st.bold);
    m_chkItalic->setChecked(st.italic);
    m_chkUnderline->setChecked(st.underline);
    Ui::styleColorButton(m_btnColor, TextDraw::parseColor(st.color, QColor(Qt::black)));
    m_spStrokeW->setValue(qBound(0, int(std::lround(st.stroke_width)), 30));
    Ui::styleColorButton(m_btnStrokeColor, TextDraw::parseColor(st.stroke_color, QColor(Qt::black)));
    m_suppressStyle = false;
    updateSample();
}

void MainWindow::updateSample()
{
    if (m_cbRegion->currentIndex() < 0) return;
    QString key = m_styleKeys.value(m_cbRegion->currentIndex());
    int idx = m_styleKeys.indexOf(key);
    if (idx < 0 || idx >= m_sampleTexts.size()) idx = 0;
    m_sample->style = m_cfg.styles.value(key);
    m_sample->text = m_sampleTexts.value(idx, QStringLiteral("示例文字"));
    m_sample->update();
}

void MainWindow::loadGeoToUi()
{
    if (m_cbRegions->currentIndex() < 0) return;
    m_suppressRegion = true;
    QString key = m_geoKeys.value(m_cbRegions->currentIndex());
    RegionCfg r = Renderer::regionOf(m_cfg.regions, key);
    m_spRX->setValue(qBound(0, int(std::lround(r.x)), 5000));
    m_spRY->setValue(qBound(0, int(std::lround(r.y)), 5000));
    m_spRW->setValue(qBound(10, int(std::lround(r.w)), 5000));
    m_spRH->setValue(qBound(10, int(std::lround(r.h)), 5000));
    m_suppressRegion = false;
    m_preview->setSelectedRegion(key);
    m_preview->setRegions(m_cfg.regions);
    m_preview->update();
}

void MainWindow::loadGridToUi()
{
    m_suppressGrid = true;
    auto setLine = [](QPushButton* colorBtn, QDoubleSpinBox* wSpin, QComboBox* styleCombo,
                      QCheckBox* boldChk, const GridLineCfg& g) {
        Ui::styleColorButton(colorBtn, TextDraw::parseColor(g.color, QColor(Qt::black)));
        wSpin->setValue(qBound(0.5, g.width, 12.0));
        int si = styleCombo->findData(g.style);
        if (si >= 0) styleCombo->setCurrentIndex(si);
        boldChk->setChecked(g.bold);
    };
    m_chkGridShow->setChecked(m_cfg.grid.show);
    setLine(m_btnGridInnerColor, m_spGridInnerW, m_cbGridInnerStyle, m_chkGridInnerBold, m_cfg.grid.inner);
    setLine(m_btnGridOuterColor, m_spGridOuterW, m_cbGridOuterStyle, m_chkGridOuterBold, m_cfg.grid.outer);
    setLine(m_btnGridExtraColor, m_spGridExtraW, m_cbGridExtraStyle, m_chkGridExtraBold, m_cfg.grid.extra);
    setLine(m_btnGridHeaderSepColor, m_spGridHeaderSepW, m_cbGridHeaderSepStyle, m_chkGridHeaderSepBold, m_cfg.grid.header_sep);
    Ui::styleColorButton(m_btnGridHeaderBg, TextDraw::parseColor(m_cfg.grid.header_bg, QColor(Qt::black)));
    m_suppressGrid = false;
}

// ============================================================ 事件绑定
void MainWindow::attachEvents()
{
    auto bindEdit = [this](QLineEdit* ed, QString* target, bool preview) {
        connect(ed, &QLineEdit::textChanged, this, [this, ed, target, preview](const QString&) {
            if (m_loading) return;
            *target = ed->text().trimmed();
            if (preview) onContentChanged();
            else scheduleSave();
        });
    };
    bindEdit(m_edDaily, &m_cfg.files.daily, true);
    bindEdit(m_edBaseP, &m_cfg.files.base_personal, true);
    bindEdit(m_edFactionXlsx, &m_cfg.files.faction_xlsx, true);
    bindEdit(m_edBaseF, &m_cfg.files.base_faction, true);
    bindEdit(m_edRoster, &m_cfg.files.roster, true);
    bindEdit(m_edDate, &m_cfg.meta.date, true);
    bindEdit(m_edTime, &m_cfg.meta.time, true);
    bindEdit(m_edStage, &m_cfg.meta.stage, true);
    bindEdit(m_edRound, &m_cfg.meta.round, true);
    bindEdit(m_edGroup, &m_cfg.meta.group, true);
    bindEdit(m_edS1, &m_cfg.meta.setup1, true);
    bindEdit(m_edS2, &m_cfg.meta.setup2, true);
    bindEdit(m_edS3, &m_cfg.meta.setup3, true);
    bindEdit(m_edOutP, &m_cfg.outputs.personal_dir, false);
    bindEdit(m_edOutF, &m_cfg.outputs.faction_dir, false);

    connect(m_chkDrawMeta, &QCheckBox::toggled, this, [this](bool on) {
        if (m_loading) return;
        m_cfg.options.draw_meta = on;
        onContentChanged();
    });
    connect(m_chkMakeFaction, &QCheckBox::toggled, this, [this](bool on) {
        if (m_loading) return;
        m_cfg.options.make_faction = on;
        scheduleSave();
    });

    // 样式
    connect(m_cbRegion, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        if (m_loading) return;
        loadStyleToUi();
    });
    connect(m_cbFont, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) { applyStyleFromUi(); });
    connect(m_spSize, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) { applyStyleFromUi(); });
    connect(m_spStrokeW, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) { applyStyleFromUi(); });
    connect(m_chkBold, &QCheckBox::toggled, this, [this](bool) { applyStyleFromUi(); });
    connect(m_chkItalic, &QCheckBox::toggled, this, [this](bool) { applyStyleFromUi(); });
    connect(m_chkUnderline, &QCheckBox::toggled, this, [this](bool) { applyStyleFromUi(); });
    connect(m_btnColor, &QPushButton::clicked, this, [this]() { pickColor(false); });
    connect(m_btnStrokeColor, &QPushButton::clicked, this, [this]() { pickColor(true); });

    // 网格
    connect(m_chkGridShow, &QCheckBox::toggled, this, [this](bool) { applyGridFromUi(); });
    connect(m_btnGridInnerColor, &QPushButton::clicked, this, [this]() { pickGridColor(0); });
    connect(m_btnGridOuterColor, &QPushButton::clicked, this, [this]() { pickGridColor(1); });
    connect(m_btnGridExtraColor, &QPushButton::clicked, this, [this]() { pickGridColor(2); });
    connect(m_btnGridHeaderSepColor, &QPushButton::clicked, this, [this]() { pickGridColor(3); });
    connect(m_btnGridHeaderBg, &QPushButton::clicked, this, [this]() { pickGridColor(4); });
    connect(m_spGridInnerW, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double) { applyGridFromUi(); });
    connect(m_spGridOuterW, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double) { applyGridFromUi(); });
    connect(m_spGridExtraW, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double) { applyGridFromUi(); });
    connect(m_spGridHeaderSepW, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double) { applyGridFromUi(); });
    connect(m_cbGridInnerStyle, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) { applyGridFromUi(); });
    connect(m_cbGridOuterStyle, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) { applyGridFromUi(); });
    connect(m_cbGridExtraStyle, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) { applyGridFromUi(); });
    connect(m_cbGridHeaderSepStyle, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) { applyGridFromUi(); });
    connect(m_chkGridInnerBold, &QCheckBox::toggled, this, [this](bool) { applyGridFromUi(); });
    connect(m_chkGridOuterBold, &QCheckBox::toggled, this, [this](bool) { applyGridFromUi(); });
    connect(m_chkGridExtraBold, &QCheckBox::toggled, this, [this](bool) { applyGridFromUi(); });
    connect(m_chkGridHeaderSepBold, &QCheckBox::toggled, this, [this](bool) { applyGridFromUi(); });

    // logo
    connect(m_spLogoGlobal, qOverload<int>(&QSpinBox::valueChanged), this, [this](int v) {
        if (m_suppressLogo || m_loading) return;
        m_cfg.logo.global = v / 100.0;
        if (!m_chkLogoIndiv->isChecked())
        {
            m_suppressLogo = true;
            m_spLogoIndiv->setValue(v);
            m_suppressLogo = false;
        }
        schedulePreview();
        scheduleSave();
    });
    connect(m_cbLogoFaction, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        if (m_suppressLogo || m_loading) return;
        loadLogoIndivUi();
    });
    connect(m_chkLogoIndiv, &QCheckBox::toggled, this, [this](bool on) {
        if (m_suppressLogo || m_loading) return;
        if (m_cbLogoFaction->count() == 0) return;
        QString fam = m_cbLogoFaction->currentText();
        if (on)
        {
            m_cfg.logo.overrides[fam] = m_spLogoIndiv->value() / 100.0;
        }
        else
        {
            m_cfg.logo.overrides.remove(fam);
            m_suppressLogo = true;
            m_spLogoIndiv->setValue(qBound(30, int(std::lround(m_cfg.logo.global * 100)), 200));
            m_suppressLogo = false;
        }
        schedulePreview();
        scheduleSave();
    });
    connect(m_spLogoIndiv, qOverload<int>(&QSpinBox::valueChanged), this, [this](int v) {
        if (m_suppressLogo || m_loading) return;
        if (!m_chkLogoIndiv->isChecked() || m_cbLogoFaction->count() == 0) return;
        m_cfg.logo.overrides[m_cbLogoFaction->currentText()] = v / 100.0;
        schedulePreview();
        scheduleSave();
    });
    connect(m_btnLogoReset, &QPushButton::clicked, this, [this]() {
        m_cfg.logo.global = 1.0;
        m_cfg.logo.overrides.clear();
        m_suppressLogo = true;
        m_spLogoGlobal->setValue(100);
        m_suppressLogo = false;
        loadLogoIndivUi();
        schedulePreview();
        scheduleSave();
    });

    // 区域
    connect(m_cbRegions, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int idx) {
        if (m_loading) return;
        loadGeoToUi();
        if (idx >= 0 && idx < m_geoKeys.size()) m_cfg.view.selected_region = m_geoKeys[idx];
        scheduleSave();
    });
    connect(m_spRX, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) { applyGeoFromUi(); });
    connect(m_spRY, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) { applyGeoFromUi(); });
    connect(m_spRW, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) { applyGeoFromUi(); });
    connect(m_spRH, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) { applyGeoFromUi(); });
    connect(m_chkRegionMode, &QCheckBox::toggled, this, [this](bool on) { m_preview->setRegionMode(on); });
    connect(m_btnRegionApply, &QPushButton::clicked, this, [this]() { applyGeoFromUi(); });
    connect(m_btnRegionReset, &QPushButton::clicked, this, [this]() { resetCurrentGeo(); });

    // 预览工具条
    connect(m_rbPersonal, &QRadioButton::toggled, this, [this](bool) { if (!m_loading) schedulePreviewForce(); });
    connect(m_rbFaction, &QRadioButton::toggled, this, [this](bool) { if (!m_loading) schedulePreviewForce(); });
    connect(m_chkAutoRefresh, &QCheckBox::toggled, this, [this](bool on) {
        if (m_loading) return;
        m_cfg.view.auto_refresh = on;
        scheduleSave();
        if (on) schedulePreviewForce();
    });
    connect(m_chkShowRegions, &QCheckBox::toggled, this, [this](bool on) {
        if (m_loading) return;
        m_cfg.view.show_regions = on;
        m_preview->setShowRegions(on);
        scheduleSave();
    });
    connect(m_btnRefresh, &QPushButton::clicked, this, [this]() { updatePreviewNow(); });
    connect(m_btnFit, &QPushButton::clicked, this, [this]() {
        m_preview->fitToWindow();
        updateZoomLabel();
    });
    connect(m_btnZoomIn, &QPushButton::clicked, this, [this]() {
        m_preview->zoomBy(1.15, QPointF(m_preview->width() / 2.0, m_preview->height() / 2.0));
    });
    connect(m_btnZoomOut, &QPushButton::clicked, this, [this]() {
        m_preview->zoomBy(1.0 / 1.15, QPointF(m_preview->width() / 2.0, m_preview->height() / 2.0));
    });
    connect(m_preview, &PreviewWidget::viewChanged, this, [this]() {
        m_cfg.view.zoom = m_preview->zoom();
        m_cfg.view.panx = m_preview->panX();
        m_cfg.view.pany = m_preview->panY();
        updateZoomLabel();
        scheduleSave();
    });
    connect(m_preview, &PreviewWidget::regionRectSelected, this, [this](const QRectF& r) { onRegionSelected(r); });

    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int idx) {
        if (m_loading) return;
        m_cfg.view.selected_tab = idx;
        scheduleSave();
    });
}

// ============================================================ 保存 / 状态
void MainWindow::onContentChanged()
{
    schedulePreviewForce();
    scheduleSave();
}

void MainWindow::schedulePreview()
{
    if (!m_cfg.view.auto_refresh) return;
    m_previewTimer->start(350);
}

void MainWindow::schedulePreviewForce()
{
    m_previewTimer->start(350);
}

void MainWindow::scheduleSave()
{
    m_saveTimer->start(400);
}

void MainWindow::saveCfgNow()
{
    try
    {
        m_cfg.view.selected_tab = m_tabs->currentIndex();
        if (m_cbRegions->currentIndex() >= 0)
            m_cfg.view.selected_region = m_geoKeys.value(m_cbRegions->currentIndex());
        m_cfg.view.auto_refresh = m_chkAutoRefresh->isChecked();
        m_cfg.view.show_regions = m_chkShowRegions->isChecked();
        if (m_preview->hasImage())
        {
            m_cfg.view.zoom = m_preview->zoom();
            m_cfg.view.panx = m_preview->panX();
            m_cfg.view.pany = m_preview->panY();
        }
        ConfigStore::save(m_cfg, m_cfgPath);
    }
    catch (...) {}
}

void MainWindow::updateZoomLabel()
{
    if (!m_preview->hasImage()) m_lblZoom->setText(QStringLiteral("缩放 --"));
    else m_lblZoom->setText(QStringLiteral("缩放 %1%").arg(qRound(m_preview->zoom() * 100)));
}

void MainWindow::setStatus(const QString& s)
{
    m_lblStatus->setText(s);
}

void MainWindow::closeEvent(QCloseEvent* e)
{
    saveCfgNow();
    QMainWindow::closeEvent(e);
}

// ============================================================ 样式 / 网格 / 区域编辑
void MainWindow::applyStyleFromUi()
{
    if (m_suppressStyle || m_loading) return;
    if (m_cbRegion->currentIndex() < 0) return;
    QString key = m_styleKeys.value(m_cbRegion->currentIndex());
    StyleCfg& st = m_cfg.styles[key];
    QString fam = m_cbFont->currentText();
    if (!fam.isEmpty()) st.font = fam;
    st.size = m_spSize->value();
    st.bold = m_chkBold->isChecked();
    st.italic = m_chkItalic->isChecked();
    st.underline = m_chkUnderline->isChecked();
    st.stroke_width = m_spStrokeW->value();
    updateSample();
    schedulePreview();
    scheduleSave();
}

void MainWindow::pickColor(bool stroke)
{
    if (m_cbRegion->currentIndex() < 0) return;
    QString key = m_styleKeys.value(m_cbRegion->currentIndex());
    StyleCfg& st = m_cfg.styles[key];
    QColor cur = TextDraw::parseColor(stroke ? st.stroke_color : st.color, QColor(Qt::black));
    QColor c = QColorDialog::getColor(cur, this, stroke ? QStringLiteral("选择描边颜色") : QStringLiteral("选择文字颜色"));
    if (!c.isValid()) return;
    QString hex = TextDraw::colorHex(c);
    if (stroke) st.stroke_color = hex;
    else st.color = hex;
    Ui::styleColorButton(stroke ? m_btnStrokeColor : m_btnColor, c);
    updateSample();
    schedulePreview();
    scheduleSave();
}

void MainWindow::resetCurrentStyle()
{
    if (m_cbRegion->currentIndex() < 0) return;
    QString key = m_styleKeys.value(m_cbRegion->currentIndex());
    m_cfg.styles[key] = Renderer::defaultStyles().value(key);
    loadStyleToUi();
    schedulePreviewForce();
    scheduleSave();
}

void MainWindow::resetAllStyles()
{
    if (QMessageBox::question(this, QStringLiteral("恢复默认"),
                              QStringLiteral("确定把全部区域的文字样式恢复为默认吗？"),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) return;
    m_cfg.styles = Renderer::defaultStyles();
    loadStyleToUi();
    schedulePreviewForce();
    scheduleSave();
}

void MainWindow::applyGridFromUi()
{
    if (m_suppressGrid || m_loading) return;
    GridCfg& g = m_cfg.grid;
    g.show = m_chkGridShow->isChecked();
    auto readLine = [](QPushButton* colorBtn, QDoubleSpinBox* wSpin, QComboBox* styleCombo,
                       QCheckBox* boldChk) {
        GridLineCfg l;
        l.color = TextDraw::parseColor(colorBtn->text(), QColor(Qt::black)).name();
        l.width = wSpin->value();
        l.style = styleCombo->currentData().toString();
        l.bold = boldChk->isChecked();
        return l;
    };
    g.inner = readLine(m_btnGridInnerColor, m_spGridInnerW, m_cbGridInnerStyle, m_chkGridInnerBold);
    g.outer = readLine(m_btnGridOuterColor, m_spGridOuterW, m_cbGridOuterStyle, m_chkGridOuterBold);
    g.extra = readLine(m_btnGridExtraColor, m_spGridExtraW, m_cbGridExtraStyle, m_chkGridExtraBold);
    g.header_sep = readLine(m_btnGridHeaderSepColor, m_spGridHeaderSepW, m_cbGridHeaderSepStyle, m_chkGridHeaderSepBold);
    g.header_bg = TextDraw::parseColor(m_btnGridHeaderBg->text(), QColor(Qt::black)).name();
    schedulePreview();
    scheduleSave();
}

void MainWindow::pickGridColor(int which)
{
    if (m_loading) return;
    QPushButton* btns[5] = {m_btnGridInnerColor, m_btnGridOuterColor, m_btnGridExtraColor,
                            m_btnGridHeaderSepColor, m_btnGridHeaderBg};
    QPushButton* btn = btns[qBound(0, which, 4)];
    QColor cur = TextDraw::parseColor(btn->text(), QColor(Qt::black));
    QColor c = QColorDialog::getColor(cur, this, QStringLiteral("选择颜色"));
    if (!c.isValid()) return;
    m_suppressGrid = true;
    Ui::styleColorButton(btn, c);
    m_suppressGrid = false;
    applyGridFromUi();
}

void MainWindow::resetGrid()
{
    m_cfg.grid = GridCfg();
    m_suppressGrid = true;
    loadGridToUi();
    m_suppressGrid = false;
    schedulePreviewForce();
    scheduleSave();
}

void MainWindow::applyGeoFromUi()
{
    if (m_suppressRegion || m_loading || m_cbRegions->currentIndex() < 0) return;
    QString key = m_geoKeys.value(m_cbRegions->currentIndex());
    m_cfg.regions[key] = RegionCfg(m_spRX->value(), m_spRY->value(),
                                   qMax(10, m_spRW->value()), qMax(10, m_spRH->value()));
    m_preview->setSelectedRegion(key);
    m_preview->setRegions(m_cfg.regions);
    m_preview->update();
    schedulePreviewForce();
    scheduleSave();
}

void MainWindow::resetCurrentGeo()
{
    if (m_cbRegions->currentIndex() < 0) return;
    QString key = m_geoKeys.value(m_cbRegions->currentIndex());
    m_cfg.regions[key] = scaledDefault(key);
    loadGeoToUi();
    schedulePreviewForce();
    scheduleSave();
}

void MainWindow::onRegionSelected(const QRectF& rect)
{
    if (m_cbRegions->currentIndex() < 0) return;
    QString key = m_geoKeys.value(m_cbRegions->currentIndex());
    RegionCfg r(std::round(rect.x()), std::round(rect.y()),
                qMax(10.0, std::round(rect.width())), qMax(10.0, std::round(rect.height())));
    m_cfg.regions[key] = r;
    m_suppressRegion = true;
    m_spRX->setValue(qBound(0, int(std::lround(r.x)), 5000));
    m_spRY->setValue(qBound(0, int(std::lround(r.y)), 5000));
    m_spRW->setValue(qBound(10, int(std::lround(r.w)), 5000));
    m_spRH->setValue(qBound(10, int(std::lround(r.h)), 5000));
    m_suppressRegion = false;
    m_preview->setRegions(m_cfg.regions);
    m_preview->setSelectedRegion(key);
    m_preview->update();
    setStatus(QStringLiteral("已更新区域：%1（X=%2 Y=%3 宽=%4 高=%5）")
                  .arg(m_geoLabels.value(m_cbRegions->currentIndex()))
                  .arg(qRound(r.x)).arg(qRound(r.y)).arg(qRound(r.w)).arg(qRound(r.h)));
    schedulePreviewForce();
    scheduleSave();
}

// ============================================================ 文件浏览 / 输出
void MainWindow::browseDaily()
{
    QString path = QFileDialog::getOpenFileName(this, QStringLiteral("选择当日积分表"), m_appDir,
                                                QStringLiteral("Excel 文件 (*.xlsx *.xlsm);;所有文件 (*)"));
    if (path.isEmpty()) return;
    m_edDaily->setText(path);
    QString dt = deriveDate(QFileInfo(path).completeBaseName());
    if (!dt.isEmpty()) m_edDate->setText(dt);
}

void MainWindow::browseFile(QLineEdit* edit, const QString& title, const QString& filter)
{
    QString path = QFileDialog::getOpenFileName(this, title, m_appDir, filter);
    if (!path.isEmpty()) edit->setText(path);
}

void MainWindow::browseFolder(QLineEdit* edit, const QString& title)
{
    QString cur = edit->text().trimmed();
    QString start = (!cur.isEmpty() && QDir(cur).exists()) ? cur : m_appDir;
    QString dir = QFileDialog::getExistingDirectory(this, title, start,
                                                    QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
    if (!dir.isEmpty()) edit->setText(dir);
}

void MainWindow::openOutDir(bool personal)
{
    QString dir = personal ? m_cfg.outputs.personal_dir : m_cfg.outputs.faction_dir;
    if (dir.trimmed().isEmpty()) dir = QDir(m_appDir).filePath(QStringLiteral("输出"));
    dir = dir.trimmed();
    while (dir.startsWith('"')) dir.remove(0, 1);
    while (dir.endsWith('"')) dir.chop(1);
    try
    {
        if (!QDir().mkpath(dir))
            throw ZbError(QStringLiteral("无法创建输出目录：") + dir);
        OutputBrowser dlg(dir, this);
        dlg.exec();
    }
    catch (const ZbError& e)
    {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("打开失败：") + e.message() + QStringLiteral("\n路径：") + dir);
    }
    catch (const std::exception& e)
    {
        QMessageBox::warning(this, QStringLiteral("提示"),
                             QStringLiteral("打开失败：") + QString::fromLocal8Bit(e.what()) + QStringLiteral("\n路径：") + dir);
    }
}

// ============================================================ 数据缓存
QVector<Player> MainWindow::getPlayers()
{
    QString path = m_cfg.files.daily;
    if (!QFile::exists(path)) throw ZbError(QStringLiteral("找不到当日积分表：") + path);
    QString key = path + QStringLiteral("|") + QString::number(QFileInfo(path).lastModified().toMSecsSinceEpoch());
    if (!m_hasPlayers || m_kPlayers != key)
    {
        m_cPlayers = ReportData::parseDaily(path);
        m_kPlayers = key;
        m_hasPlayers = true;
    }
    return m_cPlayers;
}

QVector<FactionGroup> MainWindow::getGroups()
{
    QString path = m_cfg.files.faction_xlsx;
    if (!QFile::exists(path)) throw ZbError(QStringLiteral("找不到门派积分表：") + path);
    QString key = path + QStringLiteral("|") + QString::number(QFileInfo(path).lastModified().toMSecsSinceEpoch());
    if (!m_hasGroups || m_kGroups != key)
    {
        m_cGroups = ReportData::parseFaction(path);
        m_kGroups = key;
        m_hasGroups = true;
    }
    return m_cGroups;
}

QHash<QString, RosterEntry> MainWindow::getRoster()
{
    QString path = m_cfg.files.roster;
    if (!QFile::exists(path)) throw ZbError(QStringLiteral("找不到选手名单：") + path);
    QString key = path + QStringLiteral("|") + QString::number(QFileInfo(path).lastModified().toMSecsSinceEpoch());
    if (!m_hasRoster || m_kRoster != key)
    {
        m_cRoster = ReportData::loadRoster(path);
        m_kRoster = key;
        m_hasRoster = true;
    }
    return m_cRoster;
}

void MainWindow::composeLines(QString& line1, QString& line2, QString& fline) const
{
    QStringList parts;
    if (!m_cfg.meta.date.isEmpty()) parts << m_cfg.meta.date.trimmed();
    if (!m_cfg.meta.time.isEmpty()) parts << m_cfg.meta.time.trimmed();
    if (!m_cfg.meta.stage.isEmpty()) parts << m_cfg.meta.stage.trimmed();
    if (!m_cfg.meta.round.isEmpty()) parts << m_cfg.meta.round.trimmed();
    QString baseL = parts.join(' ');
    fline = baseL;
    if (!m_cfg.meta.group.isEmpty()) line1 = baseL + QStringLiteral(" ") + m_cfg.meta.group.trimmed();
    else line1 = baseL;
    const QString setups[3] = {m_cfg.meta.setup1, m_cfg.meta.setup2, m_cfg.meta.setup3};
    const QString cn[3] = {QStringLiteral("一"), QStringLiteral("二"), QStringLiteral("三")};
    QStringList segs;
    for (int i = 0; i < 3; ++i)
        if (!setups[i].trimmed().isEmpty())
            segs << (QStringLiteral("第") + cn[i] + QStringLiteral("局：") + setups[i].trimmed());
    line2 = segs.join(' ');
}

// ============================================================ 预览刷新
void MainWindow::updatePreviewNow()
{
    try
    {
        m_previewTimer->stop();
        m_preview->setRegions(m_cfg.regions);
        if (m_cbRegions->currentIndex() >= 0)
            m_preview->setSelectedRegion(m_geoKeys.value(m_cbRegions->currentIndex()));
        QString line1, line2, fline;
        composeLines(line1, line2, fline);
        if (m_rbPersonal->isChecked())
        {
            if (m_cfg.files.base_personal.isEmpty() || !QFile::exists(m_cfg.files.base_personal))
                throw ZbError(QStringLiteral("找不到个人积分底图"));
            QVector<Player> ps = getPlayers();
            QHash<QString, RosterEntry> roster = getRoster();
            QHash<QString, QString> logos = ReportData::buildLogoIndex(m_logoDir);
            QImage img = Renderer::renderPersonal(m_cfg.files.base_personal, ps, roster, logos, line1, line2,
                                                  m_cfg.options.draw_meta, m_cfg.styles, m_cfg.logo,
                                                  m_cfg.regions, m_cfg.grid);
            assignPreview(img);
            setStatus(QStringLiteral("预览已更新（个人积分，%1 人，按总分降序）").arg(ps.size()));
        }
        else
        {
            if (m_cfg.files.base_faction.isEmpty() || !QFile::exists(m_cfg.files.base_faction))
                throw ZbError(QStringLiteral("找不到门派积分底图"));
            QVector<FactionGroup> groups = getGroups();
            QImage img = Renderer::renderFaction(m_cfg.files.base_faction, groups, fline,
                                                 m_cfg.options.draw_meta, m_cfg.styles, m_cfg.regions, m_cfg.grid);
            assignPreview(img);
            setStatus(QStringLiteral("预览已更新（门派积分，%1 个组）").arg(groups.size()));
        }
    }
    catch (const ZbError& e)
    {
        m_preview->clearImage();
        updateZoomLabel();
        setStatus(QStringLiteral("预览失败：") + e.message());
    }
    catch (const std::exception& e)
    {
        m_preview->clearImage();
        updateZoomLabel();
        setStatus(QStringLiteral("预览失败：") + QString::fromLocal8Bit(e.what()));
    }
}

void MainWindow::assignPreview(const QImage& img)
{
    m_preview->setRegions(m_cfg.regions);
    if (m_cbRegions->currentIndex() >= 0)
        m_preview->setSelectedRegion(m_geoKeys.value(m_cbRegions->currentIndex()));
    m_preview->setImage(img, m_cfg.view.zoom, m_cfg.view.panx, m_cfg.view.pany);
    updateZoomLabel();
}

// ============================================================ 生成
void MainWindow::generate()
{
    try
    {
        QString line1, line2, fline;
        composeLines(line1, line2, fline);
        QVector<Player> ps = getPlayers();
        QHash<QString, RosterEntry> roster = getRoster();
        QHash<QString, QString> logos = ReportData::buildLogoIndex(m_logoDir);
        QString tag = dateTag(m_cfg.meta.date);
        if (tag.isEmpty()) tag = fileDateTag(m_cfg.files.daily);
        QString dirP = m_cfg.outputs.personal_dir.isEmpty() ? QDir(m_appDir).filePath(QStringLiteral("输出"))
                                                            : m_cfg.outputs.personal_dir;
        if (!QDir().mkpath(dirP))
            throw ZbError(QStringLiteral("无法创建输出目录：") + dirP);
        QString pathP = QDir(dirP).filePath(tag + QStringLiteral("个人积分.png"));
        {
            QImage img = Renderer::renderPersonal(m_cfg.files.base_personal, ps, roster, logos, line1, line2,
                                                  m_cfg.options.draw_meta, m_cfg.styles, m_cfg.logo,
                                                  m_cfg.regions, m_cfg.grid);
            if (!img.save(pathP, "PNG")) throw ZbError(QStringLiteral("保存图片失败：") + pathP);
        }
        QString msg = QStringLiteral("图片已生成到：\n") + QDir::toNativeSeparators(pathP);
        if (m_cfg.options.make_faction)
        {
            QVector<FactionGroup> groups = getGroups();
            QString dirF = m_cfg.outputs.faction_dir.isEmpty() ? QDir(m_appDir).filePath(QStringLiteral("输出"))
                                                               : m_cfg.outputs.faction_dir;
            if (!QDir().mkpath(dirF))
                throw ZbError(QStringLiteral("无法创建输出目录：") + dirF);
            QString pathF = QDir(dirF).filePath(tag + QStringLiteral("门派积分.png"));
            {
                QImage img2 = Renderer::renderFaction(m_cfg.files.base_faction, groups, fline,
                                                      m_cfg.options.draw_meta, m_cfg.styles, m_cfg.regions, m_cfg.grid);
                if (!img2.save(pathF, "PNG")) throw ZbError(QStringLiteral("保存图片失败：") + pathF);
            }
            msg += QStringLiteral("\n") + QDir::toNativeSeparators(pathF);
        }
        saveCfgNow();
        setStatus(QStringLiteral("生成完成：%1 个人积分%2").arg(tag, m_cfg.options.make_faction ? QStringLiteral(" / 门派积分") : QString()));
        QStringList missing;
        for (const Player& p : ps)
            if (!roster.contains(ReportData::norm(p.name))) missing << p.name;
        if (!missing.isEmpty())
            msg += QStringLiteral("\n\n注意：以下选手未匹配到门派logo：") + missing.join(QStringLiteral("、"));
        QMessageBox::information(this, QStringLiteral("生成完成"), msg);
    }
    catch (const ZbError& e)
    {
        QMessageBox::warning(this, QStringLiteral("生成失败"), QStringLiteral("生成失败：") + e.message());
    }
    catch (const std::exception& e)
    {
        QMessageBox::warning(this, QStringLiteral("生成失败"),
                             QStringLiteral("生成失败：") + QString::fromLocal8Bit(e.what()));
    }
}
