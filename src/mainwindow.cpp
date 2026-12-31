#include "mainwindow.h"
#include "ui.h"
#include "zberror.h"
#include "renderer.h"
#include "textdraw.h"
#include "previewwidget.h"
#include "outputbrowser.h"
#include "xlsx.h"
#include "version.h"
#include "lineuptemplate.h"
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
#include <QTabBar>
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
#include <QDialog>
#include <QDialogButtonBox>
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

CardWidget* makePageActionCard(QWidget* parent, const QString& title, const QString& subtitle,
                               const QString& primaryText, const QString& openText,
                               QPushButton*& primaryBtn, QPushButton*& openBtn)
{
    CardWidget* card = new CardWidget(title, parent);
    if (!subtitle.isEmpty()) card->body->addWidget(makeMuted(subtitle, true));
    QHBoxLayout* h = row();
    primaryBtn = makeBtn(primaryText, true);
    primaryBtn->setFixedHeight(38);
    primaryBtn->setMinimumWidth(146);
    openBtn = makeBtn(openText);
    openBtn->setFixedHeight(38);
    openBtn->setMinimumWidth(118);
    h->addWidget(primaryBtn);
    h->addWidget(openBtn);
    h->addStretch(1);
    card->body->addLayout(h);
    return card;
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
        QStringLiteral("142.5"),
        QStringLiteral("12月31日 20:00 常规赛 第二十八轮 AB组"),
        QStringLiteral("第一局：预女猎白 第二局：狼美人骑士 第三局：梦魇守卫"),
        QStringLiteral("费费FAY")};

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

// 先在程序目录找，再在工作区（程序目录的上一级）找；用于本机放在工作区根目录的出战表素材
QString MainWindow::firstExistingUp(const QStringList& names, bool wantDir) const
{
    QStringList roots;
    roots << m_appDir << QDir::cleanPath(QDir(m_appDir).absoluteFilePath(QStringLiteral("..")));
    for (const QString& root : roots)
    {
        for (const QString& n : names)
        {
            QFileInfo fi(QDir(root).filePath(n));
            if (wantDir ? fi.isDir() : fi.isFile()) return QDir::cleanPath(fi.absoluteFilePath());
        }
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
        if (n.contains(QStringLiteral("出战表"))) continue;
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

    // ---------- 出战表（资源为私有文件，默认在程序目录或工作区根目录探测；不随分发包） ----------
    if (m_cfg.lineup.base_plain.isEmpty() || !QFile::exists(m_cfg.lineup.base_plain))
        m_cfg.lineup.base_plain = firstExistingUp({QStringLiteral("出战表-底图.png")}, false);
    if (m_cfg.lineup.base_feed.isEmpty() || !QFile::exists(m_cfg.lineup.base_feed))
        m_cfg.lineup.base_feed = firstExistingUp({QStringLiteral("出战表-底图-投食.png")}, false);
    if (m_cfg.lineup.photo_dir.isEmpty() || !QDir(m_cfg.lineup.photo_dir).exists())
        m_cfg.lineup.photo_dir = firstExistingUp({QStringLiteral("选手定妆照")}, true);
    if (m_cfg.lineup.output_dir.trimmed().isEmpty())
        m_cfg.lineup.output_dir = m_cfg.outputs.personal_dir.trimmed().isEmpty()
            ? QDir(m_appDir).filePath(QStringLiteral("输出")) : m_cfg.outputs.personal_dir;
    if (m_cfg.files.logo_dir.trimmed().isEmpty() || !QDir(m_cfg.files.logo_dir).exists())
        m_cfg.files.logo_dir = firstExistingUp({QStringLiteral("门派logo")}, true);
    if (m_cfg.files.logo_dir.trimmed().isEmpty())
        m_cfg.files.logo_dir = QDir(m_appDir).filePath(QStringLiteral("门派logo"));
    if (m_cfg.lineup.lineup_xlsx.trimmed().isEmpty() || !QFile::exists(m_cfg.lineup.lineup_xlsx))
    {
        QString p = firstExistingUp({QStringLiteral("出战表.xlsx")}, false);
        m_cfg.lineup.lineup_xlsx = p.isEmpty() ? QDir(m_appDir).filePath(QStringLiteral("出战表.xlsx")) : p;
    }
    m_logoDir = m_cfg.files.logo_dir;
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
    header->setStyleSheet(QStringLiteral(
        "QWidget#headerBar { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #0A4641, stop:0.5 #0F655D, stop:1 #12857A);"
        " border-bottom: 2px solid #C8A253; }"));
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
    QLabel* lblSub = new QLabel(QStringLiteral("每日战报工作台"), header);
    {
        QFont f = lblSub->font();
        f.setPointSizeF(10);
        lblSub->setFont(f);
        lblSub->setStyleSheet(QStringLiteral("color: #BFE8E1;"));
    }
    hl->addWidget(lblTitle);
    hl->addWidget(lblVer);
    hl->addWidget(lblSub);
    hl->addStretch(1);
    auto makeHeaderButton = [header](const QString& text) {
        QPushButton* b = new QPushButton(text, header);
        b->setCursor(Qt::PointingHandCursor);
        b->setFixedHeight(31);
        b->setStyleSheet(QStringLiteral(
            "QPushButton { background: rgba(255,255,255,28); color: #F0FFFC; border: 1px solid rgba(255,255,255,105);"
            " border-radius: 15px; padding: 5px 16px; font-weight: bold; }"
            "QPushButton:hover { background: rgba(255,255,255,55); border-color: rgba(255,255,255,180); }"
            "QPushButton:pressed { background: rgba(0,0,0,35); }"));
        return b;
    };
    QPushButton* btnSettings = makeHeaderButton(QStringLiteral("样式与布局"));
    connect(btnSettings, &QPushButton::clicked, this, [this]() { openAppearanceSettings(0); });
    hl->addWidget(btnSettings);
    QPushButton* btnPaths = new QPushButton(QStringLiteral("路径设置"), header);
    btnPaths->setCursor(Qt::PointingHandCursor);
    btnPaths->setFixedHeight(31);
    btnPaths->setStyleSheet(btnSettings->styleSheet());
    connect(btnPaths, &QPushButton::clicked, this, [this]() { openPathSettings(); });
    hl->addWidget(btnPaths);
    QPushButton* btnExit = makeHeaderButton(QStringLiteral("退出"));
    connect(btnExit, &QPushButton::clicked, this, [this]() { close(); });
    hl->addWidget(btnExit);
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
    m_tabs->setObjectName(QStringLiteral("mainTabs"));
    m_tabs->tabBar()->setExpanding(true);
    {
        QFont f = m_tabs->font();
        f.setPointSizeF(9.5);
        f.setBold(true);
        m_tabs->setFont(f);
    }
    ll->addWidget(m_tabs);
    m_tabs->addTab(wrapPage(buildContentPage()), QStringLiteral("个人积分"));
    m_tabs->addTab(wrapPage(buildFactionPage()), QStringLiteral("门派积分"));
    m_tabs->addTab(wrapPage(buildLineupPage()), QStringLiteral("出战表"));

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
    // 预览类型由左侧工作区自动决定；单选框仅作为内部状态保留。
    m_rbPersonal = new QRadioButton(toolbar1);
    m_rbFaction = new QRadioButton(toolbar1);
    m_rbLineup = new QRadioButton(toolbar1);
    m_rbPersonal->hide();
    m_rbFaction->hide();
    m_rbLineup->hide();
    m_rbPersonal->setChecked(true);
    m_lblPreviewMode = new QLabel(QStringLiteral("当前预览 · 个人积分"), toolbar1);
    m_lblPreviewMode->setObjectName(QStringLiteral("previewModeChip"));
    m_lblPreviewMode->setMinimumHeight(26);
    m_chkAutoRefresh = new QCheckBox(QStringLiteral("自动刷新"), toolbar1);
    m_chkAutoRefresh->setChecked(true);
    m_btnRefresh = makeBtn(QStringLiteral("刷新预览"));
    m_btnRefresh->setMinimumWidth(82);
    t1->addWidget(m_lblPreviewMode);
    t1->addSpacing(12);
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
    buildSettingsDialog();
}

QWidget* MainWindow::buildContentPage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);

    QPushButton* btnGen = nullptr;
    QPushButton* btnOpenP = nullptr;
    CardWidget* cTop = makePageActionCard(page, QStringLiteral("个人积分"),
        QStringLiteral("每天在这里填写木牌文字；右侧预览会随编辑自动更新。"),
        QStringLiteral("生成个人积分图"), QStringLiteral("打开个人输出"), btnGen, btnOpenP);
    connect(btnGen, &QPushButton::clicked, this, [this]() { generate(); });
    connect(btnOpenP, &QPushButton::clicked, this, [this]() { openOutDir(true); });
    v->addWidget(cTop);

    // 木牌信息
    CardWidget* cMeta = new CardWidget(QStringLiteral("木牌文字（每日内容）"), page);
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
            "日期、时间、阶段、轮次也会用于门派积分标题；所有路径在顶部「路径设置」中修改。")));
    }
    v->addWidget(cMeta);

    // 生成选项
    {
        CardWidget* cOptions = new CardWidget(QStringLiteral("生成选项"), page);
        QHBoxLayout* chkRow = row();
        m_chkDrawMeta = new QCheckBox(QStringLiteral("把木牌文字写到图片上"));
        m_chkMakeFaction = new QCheckBox(QStringLiteral("同时生成门派积分图"));
        chkRow->addWidget(m_chkDrawMeta);
        chkRow->addSpacing(20);
        chkRow->addWidget(m_chkMakeFaction);
        chkRow->addStretch(1);
        cOptions->body->addLayout(chkRow);
        cOptions->body->addWidget(makeMuted(QStringLiteral(
            "取消「把木牌文字写到图片上」可生成无标题版；勾选「同时生成门派积分图」时，会额外生成一张门派积分图。")));
        v->addWidget(cOptions);
    }
    v->addStretch(1);
    return page;
}

QWidget* MainWindow::buildFactionPage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);

    QPushButton* btnGen = nullptr;
    QPushButton* btnOpenF = nullptr;
    CardWidget* cTop = makePageActionCard(page, QStringLiteral("门派积分"),
        QStringLiteral("门派积分不需要编辑木牌内容；标题自动使用个人积分页的日期、时间、阶段、轮次。"),
        QStringLiteral("生成门派积分图"), QStringLiteral("打开门派输出"), btnGen, btnOpenF);
    connect(btnGen, &QPushButton::clicked, this, [this]() { generateFaction(); });
    connect(btnOpenF, &QPushButton::clicked, this, [this]() { openOutDir(false); });
    v->addWidget(cTop);

    CardWidget* cInfo = new CardWidget(QStringLiteral("门派积分的标题（自动读取）"), page);
    {
        m_lblFactionTitle = new QLabel(QStringLiteral("当前标题：—"), page);
        m_lblFactionTitle->setObjectName(QStringLiteral("factionTitleReadout"));
        m_lblFactionTitle->setWordWrap(true);
        cInfo->body->addWidget(m_lblFactionTitle);
        cInfo->body->addWidget(makeMuted(QStringLiteral(
            "门派积分没有第二行局型，也没有独立木牌文字输入；如需修改日期 / 时间 / 阶段 / 轮次，请到「个人积分」页填写。\n"
            "门派积分表、门派底图、门派Logo目录和输出目录在顶部「路径设置」中修改；文字样式、网格、Logo缩放和区域布局在顶部「样式与布局」中修改。"), true));
        QHBoxLayout* h = row();
        QPushButton* btnGo = makeBtn(QStringLiteral("去个人积分页修改日期 / 轮次"));
        btnGo->setFixedHeight(32);
        h->addWidget(btnGo);
        h->addStretch(1);
        cInfo->body->addLayout(h);
        connect(btnGo, &QPushButton::clicked, this, [this]() { m_tabs->setCurrentIndex(0); });
    }
    v->addWidget(cInfo);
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
            "个人/门派积分：先按统一规则（裁透明边、近似等面积、不超 92 方框）摆放，再乘以缩放倍数；\n"
            "放大时最多约 116 像素宽，选手名会自动右移并缩小，不会遮挡 ID；受行高限制，方形 logo 放大受行高限制。\n"
            "出战表：Logo 先裁透明边，自动统一可见面积（√面积≈105）并避让选手人脸（自动右移或缩小），\n"
            "再乘以这里的全局/单门派缩放倍数；可在「出战表」页开关「自动统一 Logo 大小并避开人脸」。")));
    }
    v->addWidget(cLogo);

    v->addWidget(makeMuted(QStringLiteral("个人/门派输出目录、出战表输出目录等统一在顶部「路径设置」中修改。")));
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

QWidget* MainWindow::buildLineupPage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);

    auto rowLabel = [](const QString& text) {
        QLabel* l = makeLabel(text);
        l->setFixedWidth(124);
        return l;
    };

    // ---------- 出战表操作 ----------
    m_btnLpGen = nullptr;
    m_btnLpOpen = nullptr;
    CardWidget* cTop = makePageActionCard(page, QStringLiteral("出战表"),
        QStringLiteral("手动输入选手ID或使用出战表.xlsx名单；右侧预览会自动匹配照片、门派和Logo。"),
        QStringLiteral("生成出战表"), QStringLiteral("打开输出"), m_btnLpGen, m_btnLpOpen);
    {
        QHBoxLayout* hb = row();
        m_cbLpBase = new QComboBox();
        m_cbLpBase->addItem(QStringLiteral("无投食二维码底图"));
        m_cbLpBase->addItem(QStringLiteral("带投食二维码底图"));
        m_cbLpBase->setMinimumWidth(180);
        m_chkLpMakeFeed = new QCheckBox(QStringLiteral("同时输出带投食版"));
        hb->addWidget(makeLabel(QStringLiteral("预览/主输出底图")));
        hb->addWidget(m_cbLpBase);
        hb->addSpacing(8);
        hb->addWidget(m_chkLpMakeFeed);
        hb->addStretch(1);
        QPushButton* btnAdvanced = makeBtn(QStringLiteral("木牌内容 / 自动布局…"));
        btnAdvanced->setFixedHeight(31);
        hb->addWidget(btnAdvanced);
        cTop->body->addLayout(hb);
        connect(btnAdvanced, &QPushButton::clicked, this, [this]() { openAppearanceSettings(4); });
    }
    v->addWidget(cTop);

    // ---------- 出战表选手ID（手动输入，与表格名单分别保存） ----------
    CardWidget* cIds = new CardWidget(QStringLiteral("出战表选手ID（手动输入）"), page);
    {
        m_chkLpUseManualIds = new QCheckBox(QStringLiteral("使用手动输入的选手ID（取消勾选则使用出战表.xlsx名单；两组独立保存）"));
        cIds->body->addWidget(m_chkLpUseManualIds);
        QGridLayout* grid = new QGridLayout();
        grid->setHorizontalSpacing(8);
        grid->setVerticalSpacing(6);
        grid->setColumnStretch(1, 1);
        grid->setColumnStretch(3, 1);
        grid->setColumnStretch(5, 1);
        m_edLpIds.clear();
        for (int i = 0; i < Lineup::kSlots; ++i)
        {
            QLabel* l = makeLabel(QString::number(i + 1));
            l->setFixedWidth(18);
            QLineEdit* ed = makeEdit();
            ed->setPlaceholderText(QStringLiteral("选手ID"));
            ed->setMinimumWidth(120);
            m_edLpIds.append(ed);
            const int r = i / 3, c = (i % 3) * 2;
            grid->addWidget(l, r, c);
            grid->addWidget(ed, r, c + 1);
        }
        cIds->body->addLayout(grid);
        QHBoxLayout* hb = row();
        QPushButton* btnImport = makeBtn(QStringLiteral("从出战表.xlsx带入"));
        QPushButton* btnClear = makeBtn(QStringLiteral("清空手动ID"));
        hb->addWidget(btnImport);
        hb->addWidget(btnClear);
        hb->addStretch(1);
        cIds->body->addLayout(hb);
        cIds->body->addWidget(makeMuted(QStringLiteral(
            "手动输入任意一个选手ID会自动切换到手动来源；照片按选手ID自动匹配（选手ID-彩.png），门派按选手ID/姓名在选手名单.xlsx中匹配并加载Logo。空槽位留空。"
            "「从出战表.xlsx带入」只把表格名单复制到这些输入框，不删除表格；取消勾选即可切回表格名单。")));
        connect(btnImport, &QPushButton::clicked, this, [this]() { importLineupIdsFromXlsx(); });
        connect(btnClear, &QPushButton::clicked, this, [this]() { clearManualLineupIds(); });
    }
    v->addWidget(cIds);
    // ---------- 照片调整 ----------
    CardWidget* cPhoto = new CardWidget(QStringLiteral("选手照片与门派 Logo 调整（在右侧预览中操作）"), page);
    {
        QHBoxLayout* h1 = row();
        m_cbLpPhoto = new QComboBox();
        h1->addWidget(rowLabel(QStringLiteral("当前照片")));
        h1->addWidget(m_cbLpPhoto, 1);
        cPhoto->body->addLayout(h1);

        QHBoxLayout* h2 = row();
        m_spLpX = makeSpin(0, 2000, 0); m_spLpX->setFixedWidth(76);
        m_spLpY = makeSpin(0, 3000, 0); m_spLpY->setFixedWidth(76);
        m_spLpScale = makeSpin(10, 800, 100); m_spLpScale->setFixedWidth(76);
        h2->addWidget(makeLabel(QStringLiteral("X")));
        h2->addWidget(m_spLpX);
        h2->addSpacing(6);
        h2->addWidget(makeLabel(QStringLiteral("Y")));
        h2->addWidget(m_spLpY);
        h2->addSpacing(6);
        h2->addWidget(makeLabel(QStringLiteral("缩放")));
        h2->addWidget(m_spLpScale);
        h2->addWidget(makeLabel(QStringLiteral("%")));
        h2->addStretch(1);
        cPhoto->body->addLayout(h2);

        QHBoxLayout* h3 = row();
        m_btnLpReset = makeBtn(QStringLiteral("恢复默认位置"));
        m_btnLpClearCrop = makeBtn(QStringLiteral("清除裁切"));
        m_btnLpLogoReset = makeBtn(QStringLiteral("重置Logo"));
        m_btnLpResetAll = makeBtn(QStringLiteral("全部恢复默认"));
        m_btnLpReset->setFixedHeight(30);
        m_btnLpClearCrop->setFixedHeight(30);
        m_btnLpLogoReset->setFixedHeight(30);
        m_btnLpResetAll->setFixedHeight(30);
        h3->addWidget(m_btnLpReset);
        h3->addWidget(m_btnLpClearCrop);
        h3->addWidget(m_btnLpLogoReset);
        h3->addWidget(m_btnLpResetAll);
        h3->addStretch(1);
        cPhoto->body->addLayout(h3);

        m_chkLpCropMode = new QCheckBox(QStringLiteral("裁切模式（在选中照片上拖拽选择保留区域）"));
        cPhoto->body->addWidget(m_chkLpCropMode);
        m_lblLpInfo = makeMuted(QStringLiteral("在预览中点击照片，或从上方选择要调整的选手。"), true);
        cPhoto->body->addWidget(m_lblLpInfo);
        cPhoto->body->addWidget(makeMuted(QStringLiteral(
            "拖动照片：自动吸附木牌上边缘与槽位中线（Alt 暂停）；滚轮缩放照片，Ctrl+滚轮缩放画布，空白处拖动平移。\n"
            "裁切模式：在选中照片上拖拽选择保留区域；照片只在各自槽位内显示，木牌/姓名/logo 在照片上层。\n"
            "在预览中直接点击门派 Logo 可拖动移动、滚轮缩放；手动调整后以手动位置/缩放为准，点「重置Logo」恢复自动布局。\n"
            "面部大小、脸部高度、人物居中、Logo 自动避让人脸和独立木牌内容等设置，在顶部「样式与布局 → 出战表高级」中调整。\n"
            "X/Y/缩放/裁切保存到 lineup.photos，Logo 手动位置/缩放保存到 lineup.logos。")));
    }
    v->addWidget(cPhoto);

    v->addStretch(1);
    return page;
}

QWidget* MainWindow::buildLineupAdvancedPage()
{
    QWidget* page = new QWidget();
    QVBoxLayout* v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(8);

    CardWidget* cMeta = new CardWidget(QStringLiteral("出战表木牌内容（独立设置）"), page);
    {
        m_chkLpCustomMeta = new QCheckBox(QStringLiteral("使用独立木牌内容（可直接编辑下面两行；关闭则跟随「个人积分」页）"));
        cMeta->body->addWidget(m_chkLpCustomMeta);
        QHBoxLayout* h1 = row();
        QLabel* l1 = makeLabel(QStringLiteral("木牌第一行")); l1->setFixedWidth(96);
        m_edLpMeta1 = makeEdit();
        h1->addWidget(l1); h1->addWidget(m_edLpMeta1, 1);
        cMeta->body->addLayout(h1);
        QHBoxLayout* h2 = row();
        QLabel* l2 = makeLabel(QStringLiteral("木牌第二行")); l2->setFixedWidth(96);
        m_edLpMeta2 = makeEdit();
        QPushButton* btnSync = makeBtn(QStringLiteral("从个人积分页带入"));
        h2->addWidget(l2); h2->addWidget(m_edLpMeta2, 1); h2->addWidget(btnSync);
        cMeta->body->addLayout(h2);
        cMeta->body->addWidget(makeMuted(QStringLiteral(
            "关闭时自动套用「个人积分」页的两行木牌文字；打开后可独立填写并保存到 lineup.meta1 / lineup.meta2。")));
        connect(btnSync, &QPushButton::clicked, this, [this]() {
            QString a, b, c; composeLines(a, b, c);
            m_suppressLineup = true;
            m_edLpMeta1->setText(a); m_edLpMeta2->setText(b);
            m_suppressLineup = false;
            if (m_chkLpCustomMeta->isChecked())
            {
                m_cfg.lineup.meta1 = a; m_cfg.lineup.meta2 = b;
                if (m_rbLineup->isChecked()) schedulePreviewForce();
                scheduleSave();
            }
        });
    }
    v->addWidget(cMeta);

    CardWidget* cAuto = new CardWidget(QStringLiteral("自动布局（默认开启）"), page);
    {
        QHBoxLayout* hFace = row();
        m_chkLpAutoFace = new QCheckBox(QStringLiteral("自动统一面部大小"));
        m_chkLpAutoHeight = new QCheckBox(QStringLiteral("统一脸部高度"));
        m_chkLpAutoCenter = new QCheckBox(QStringLiteral("人物与ID居中"));
        hFace->addWidget(m_chkLpAutoFace);
        hFace->addSpacing(16);
        hFace->addWidget(m_chkLpAutoHeight);
        hFace->addSpacing(16);
        hFace->addWidget(m_chkLpAutoCenter);
        hFace->addStretch(1);
        cAuto->body->addLayout(hFace);
        m_chkLpAutoLogo = new QCheckBox(QStringLiteral("自动统一 Logo 大小并避开人脸（缩放倍数在「门派Logo」页）"));
        cAuto->body->addWidget(m_chkLpAutoLogo);
        cAuto->body->addWidget(makeMuted(QStringLiteral(
            "面部大小：所有照片按 faces.json 统一到目标脸宽 72px（78%–200%）；脸部高度：脸部中心距木牌上边缘 140px，只拉伸脸以下身体补齐底部空白；"
            "人物居中：可见人物水平中心对齐 ID 名条。\n"
            "门派 Logo：自动统一可见大小（√面积≈105）并避让人脸；手动拖动过的 Logo 以手动位置/缩放为准。关闭对应开关后可手动调整。"), true));
    }
    v->addWidget(cAuto);
    v->addStretch(1);
    return page;
}

void MainWindow::buildSettingsDialog()
{
    if (m_settingsDialog) return;
    m_settingsDialog = new QDialog(this);
    m_settingsDialog->setWindowTitle(QStringLiteral("样式与布局设置"));
    m_settingsDialog->setModal(false);
    m_settingsDialog->resize(900, 720);
    m_settingsDialog->setMinimumSize(780, 600);
    QVBoxLayout* v = new QVBoxLayout(m_settingsDialog);
    v->setContentsMargins(14, 12, 14, 10);
    v->setSpacing(8);
    v->addWidget(makeMuted(QStringLiteral(
        "频次较低的版式与样式设置集中在这里，按类别分页；修改后会实时更新主窗口当前工作区的预览并自动保存。"), true));
    m_settingsTabs = new QTabWidget(m_settingsDialog);
    m_settingsTabs->setObjectName(QStringLiteral("settingsTabs"));
    m_settingsTabs->addTab(wrapPage(buildStylePage()), QStringLiteral("文字样式"));
    m_settingsTabs->addTab(wrapPage(buildGridPage()), QStringLiteral("表格网格"));
    m_settingsTabs->addTab(wrapPage(buildLogoPage()), QStringLiteral("门派Logo"));
    m_settingsTabs->addTab(wrapPage(buildRegionPage()), QStringLiteral("区域布局"));
    m_settingsTabs->addTab(wrapPage(buildLineupAdvancedPage()), QStringLiteral("出战表高级"));
    v->addWidget(m_settingsTabs, 1);
    QHBoxLayout* h = row();
    h->addWidget(makeMuted(QStringLiteral("提示：主窗口顶部的「路径设置」负责文件与目录；这里负责外观与版式。")), 1);
    QPushButton* btnClose = makeBtn(QStringLiteral("关闭"));
    btnClose->setFixedHeight(32);
    btnClose->setMinimumWidth(92);
    h->addWidget(btnClose);
    v->addLayout(h);
    connect(btnClose, &QPushButton::clicked, m_settingsDialog, &QDialog::hide);
    m_settingsDialog->hide();
}

void MainWindow::openAppearanceSettings(int tabIndex)
{
    if (!m_settingsDialog) buildSettingsDialog();
    if (m_settingsTabs && m_settingsTabs->count() > 0)
        m_settingsTabs->setCurrentIndex(qBound(0, tabIndex, m_settingsTabs->count() - 1));
    m_settingsDialog->show();
    m_settingsDialog->raise();
    m_settingsDialog->activateWindow();
}

// ============================================================ 加载配置到界面
void MainWindow::loadCfgToUi()
{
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

    m_chkAutoRefresh->setChecked(m_cfg.view.auto_refresh);
    m_chkShowRegions->setChecked(m_cfg.view.show_regions);
    m_preview->setShowRegions(m_cfg.view.show_regions);
    m_preview->setRegions(m_cfg.regions);

    int tabIdx = m_cfg.view.workspace_mode;
    if (tabIdx < 0)
    {
        // 旧版 6 页签迁移：旧的第 6 个页签（索引 5）是出战表，其余落到个人积分。
        const int oldTab = m_cfg.view.selected_tab;
        tabIdx = (oldTab == 5) ? 2 : 0;
    }
    if (tabIdx < 0 || tabIdx >= m_tabs->count()) tabIdx = 0;
    syncPreviewModeFromTab(tabIdx);
    m_tabs->setCurrentIndex(tabIdx);

    loadStyleToUi();
    loadGeoToUi();
    loadGridToUi();
    loadLineupUi();
    updateFactionInfoUi();
    updatePreviewModeLabel();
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

void MainWindow::loadLineupUi()
{
    m_suppressLineup = true;
    m_cbLpBase->setCurrentIndex(m_cfg.lineup.use_feed ? 1 : 0);
    m_chkLpMakeFeed->setChecked(m_cfg.lineup.make_feed);
    m_chkLpAutoFace->setChecked(m_cfg.lineup.auto_face_size);
    m_chkLpAutoHeight->setChecked(m_cfg.lineup.auto_face_height);
    m_chkLpAutoCenter->setChecked(m_cfg.lineup.auto_center_person);
    m_chkLpAutoLogo->setChecked(m_cfg.lineup.auto_logo_size);
    m_chkLpCustomMeta->setChecked(m_cfg.lineup.custom_meta);
    m_edLpMeta1->setText(m_cfg.lineup.custom_meta ? m_cfg.lineup.meta1 : QString());
    m_edLpMeta2->setText(m_cfg.lineup.custom_meta ? m_cfg.lineup.meta2 : QString());
    m_chkLpUseManualIds->setChecked(m_cfg.lineup.use_manual_ids);
    for (int i = 0; i < m_edLpIds.size() && i < Lineup::kSlots; ++i)
        m_edLpIds.at(i)->setText(m_cfg.lineup.manual_ids.value(i));
    m_chkLpCropMode->setChecked(false);
    m_suppressLineup = false;
    m_preview->setLineupCropMode(false);
    updateLineupMetaUi();

    // 先用当日积分表的选手名填充下拉框（真正生成预览后会用带照片信息的列表刷新）
    if (m_cbLpPhoto)
    {
        m_suppressLineup = true;
        m_cbLpPhoto->clear();
        try
        {
            if (!m_cfg.files.daily.isEmpty() && QFile::exists(m_cfg.files.daily))
            {
                QStringList names = ReportData::parseDailyParticipantNames(m_cfg.files.daily);
                for (int i = 0; i < names.size() && i < Lineup::kSlots; ++i)
                    m_cbLpPhoto->addItem(QStringLiteral("%1. %2").arg(i + 1).arg(names.at(i)));
            }
        }
        catch (...) {}
        m_suppressLineup = false;
    }
    loadLineupPhotoUi();
}

void MainWindow::updateLineupMetaUi()
{
    if (!m_edLpMeta1 || !m_edLpMeta2) return;
    const bool custom = m_chkLpCustomMeta->isChecked();
    const bool old = m_suppressLineup;
    m_suppressLineup = true;
    m_edLpMeta1->setEnabled(true);
    m_edLpMeta2->setEnabled(true);
    if (!custom)
    {
        QString a, b, c;
        composeLines(a, b, c);
        m_edLpMeta1->setText(a);
        m_edLpMeta2->setText(b);
    }
    m_suppressLineup = old;
}

void MainWindow::updateFactionInfoUi()
{
    if (!m_lblFactionTitle) return;
    QString a, b, f;
    composeLines(a, b, f);
    m_lblFactionTitle->setText(QStringLiteral("当前标题：") +
        (f.trimmed().isEmpty() ? QStringLiteral("（尚未填写日期 / 时间等）") : f));
}

void MainWindow::updatePreviewModeLabel()
{
    if (!m_lblPreviewMode) return;
    QString mode = QStringLiteral("个人积分");
    if (m_rbFaction->isChecked()) mode = QStringLiteral("门派积分");
    else if (m_rbLineup->isChecked()) mode = QStringLiteral("出战表");
    m_lblPreviewMode->setText(QStringLiteral("当前预览 · ") + mode);
}

void MainWindow::syncPreviewModeFromTab(int tabIndex)
{
    if (!m_rbPersonal) return;
    if (tabIndex == 1) m_rbFaction->setChecked(true);
    else if (tabIndex == 2) m_rbLineup->setChecked(true);
    else m_rbPersonal->setChecked(true);
    updatePreviewModeLabel();
}

void MainWindow::loadLineupPhotoUi()
{
    if (!m_lblLpInfo) return;
    m_suppressLineup = true;
    bool ok = m_lineupSelected >= 0 && m_lineupSelected < m_lineupPhotos.size();
    m_spLpX->setEnabled(ok && !m_cfg.lineup.auto_center_person);
    m_spLpY->setEnabled(ok && !m_cfg.lineup.auto_face_height);
    m_spLpScale->setEnabled(ok && !m_cfg.lineup.auto_face_size);
    m_btnLpReset->setEnabled(ok);
    m_btnLpClearCrop->setEnabled(ok);
    const bool hasLogo = ok && m_lineupSelected < m_lineupLogos.size() && !m_lineupLogos.at(m_lineupSelected).isNull();
    m_btnLpLogoReset->setEnabled(hasLogo);
    if (ok)
    {
        const LineupPhoto& p = m_lineupPhotos.at(m_lineupSelected);
        m_spLpX->setValue(qBound(0, int(std::lround(p.x)), 2000));
        m_spLpY->setValue(qBound(0, int(std::lround(p.y)), 3000));
        m_spLpScale->setValue(qBound(10, int(std::lround(p.scale * 100.0)), 800));
        QRectF sr = Lineup::sourceRect(p);
        QString faceTxt;
        if (!m_cfg.lineup.auto_face_size)
            faceTxt = QStringLiteral("自动面部大小已关闭");
        else if (p.faceW > 0)
            faceTxt = QStringLiteral("人脸宽 %1px → 自动缩放 %2%").arg(qRound(p.faceW)).arg(qRound(p.autoScale * 100.0));
        else
            faceTxt = QStringLiteral("无面部索引（回退 100%）");
        QString logoTxt;
        if (p.faction.isEmpty()) logoTxt = QStringLiteral("无");
        else if (m_lineupSelected < m_lineupLogos.size() && m_lineupLogos.at(m_lineupSelected).isNull())
            logoTxt = p.faction + QStringLiteral("（缺Logo）");
        else
            logoTxt = p.faction + (m_cfg.lineup.logos.contains(p.key) ? QStringLiteral("（手动位置/缩放）")
                                  : (p.logoAdjusted ? QStringLiteral("（已自动避让人脸）") : QString()));
        m_lblLpInfo->setText(QStringLiteral("第 %1 位：%2  |  照片：%3  |  源图裁切：X=%4 Y=%5 宽=%6 高=%7  |  %8  |  Logo：%9  |  已保存调整：%10")
                                 .arg(m_lineupSelected + 1).arg(p.name)
                                 .arg(p.photoPath.isEmpty() ? QStringLiteral("缺失") : QFileInfo(p.photoPath).fileName())
                                 .arg(qRound(sr.x())).arg(qRound(sr.y())).arg(qRound(sr.width())).arg(qRound(sr.height()))
                                 .arg(faceTxt)
                                 .arg(logoTxt)
                                 .arg(p.overridden ? QStringLiteral("是") : QStringLiteral("否（默认位置）")));
    }
    else
    {
        m_lblLpInfo->setText(QStringLiteral("在预览中点击照片，或从上方选择要调整的选手。"));
    }
    m_suppressLineup = false;
}

void MainWindow::refreshLineupPhotoCombo()
{
    if (!m_cbLpPhoto) return;
    m_suppressLineup = true;
    m_cbLpPhoto->clear();
    for (int i = 0; i < m_lineupPhotos.size(); ++i)
    {
        const LineupPhoto& p = m_lineupPhotos.at(i);
        m_cbLpPhoto->addItem(QStringLiteral("%1. %2%3").arg(i + 1).arg(p.name)
                                 .arg(p.photoPath.isEmpty() ? QStringLiteral("（无照片）") : QString()));
    }
    if (m_lineupSelected >= 0 && m_lineupSelected < m_cbLpPhoto->count())
        m_cbLpPhoto->setCurrentIndex(m_lineupSelected);
    m_suppressLineup = false;
    loadLineupPhotoUi();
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
    bindEdit(m_edDate, &m_cfg.meta.date, true);
    bindEdit(m_edTime, &m_cfg.meta.time, true);
    bindEdit(m_edStage, &m_cfg.meta.stage, true);
    bindEdit(m_edRound, &m_cfg.meta.round, true);
    bindEdit(m_edGroup, &m_cfg.meta.group, true);
    bindEdit(m_edS1, &m_cfg.meta.setup1, true);
    bindEdit(m_edS2, &m_cfg.meta.setup2, true);
    bindEdit(m_edS3, &m_cfg.meta.setup3, true);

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

    // 出战表
    {
        connect(m_chkLpCustomMeta, &QCheckBox::toggled, this, [this](bool on) {
            if (m_loading || m_suppressLineup) return;
            m_cfg.lineup.custom_meta = on;
            if (on)
            {
                // 勾选时以当前显示的两行文字作为独立内容的起点（字段本身始终可编辑）
                m_cfg.lineup.meta1 = m_edLpMeta1->text();
                m_cfg.lineup.meta2 = m_edLpMeta2->text();
            }
            else updateLineupMetaUi();
            if (m_rbLineup->isChecked()) schedulePreviewForce();
            scheduleSave();
        });
        auto bindMetaEdit = [this](QLineEdit* ed, QString* target) {
            connect(ed, &QLineEdit::textChanged, this, [this, target](const QString& t) {
                if (m_loading || m_suppressLineup) return;
                if (!m_cfg.lineup.custom_meta)
                {
                    // 字段始终可编辑：第一次输入时自动切换到独立内容
                    m_cfg.lineup.custom_meta = true;
                    m_suppressLineup = true;
                    m_chkLpCustomMeta->setChecked(true);
                    m_suppressLineup = false;
                    m_cfg.lineup.meta1 = m_edLpMeta1->text();
                    m_cfg.lineup.meta2 = m_edLpMeta2->text();
                }
                else *target = t;
                if (m_rbLineup->isChecked()) schedulePreviewForce();
                scheduleSave();
            });
        };
        bindMetaEdit(m_edLpMeta1, &m_cfg.lineup.meta1);
        bindMetaEdit(m_edLpMeta2, &m_cfg.lineup.meta2);

        connect(m_chkLpUseManualIds, &QCheckBox::toggled, this, [this](bool on) {
            if (m_loading || m_suppressLineup) return;
            m_cfg.lineup.use_manual_ids = on;
            if (m_rbLineup->isChecked()) schedulePreviewForce();
            scheduleSave();
        });
        for (QLineEdit* ed : m_edLpIds)
        {
            connect(ed, &QLineEdit::textChanged, this, [this](const QString&) {
                if (m_loading || m_suppressLineup) return;
                onManualLineupIdsChanged();
            });
        }

        connect(m_cbLpBase, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int idx) {
            if (m_loading || m_suppressLineup) return;
            m_cfg.lineup.use_feed = (idx == 1);
            if (m_rbLineup->isChecked()) schedulePreviewForce();
            scheduleSave();
        });
        connect(m_chkLpMakeFeed, &QCheckBox::toggled, this, [this](bool on) {
            if (m_loading || m_suppressLineup) return;
            m_cfg.lineup.make_feed = on;
            scheduleSave();
        });
        connect(m_chkLpAutoFace, &QCheckBox::toggled, this, [this](bool on) {
            if (m_loading || m_suppressLineup) return;
            m_cfg.lineup.auto_face_size = on;
            if (m_rbLineup->isChecked()) schedulePreviewForce();
            scheduleSave();
        });
        connect(m_chkLpAutoHeight, &QCheckBox::toggled, this, [this](bool on) {
            if (m_loading || m_suppressLineup) return;
            m_cfg.lineup.auto_face_height = on;
            loadLineupPhotoUi();
            if (m_rbLineup->isChecked()) schedulePreviewForce();
            scheduleSave();
        });
        connect(m_chkLpAutoCenter, &QCheckBox::toggled, this, [this](bool on) {
            if (m_loading || m_suppressLineup) return;
            m_cfg.lineup.auto_center_person = on;
            loadLineupPhotoUi();
            if (m_rbLineup->isChecked()) schedulePreviewForce();
            scheduleSave();
        });
        connect(m_chkLpAutoLogo, &QCheckBox::toggled, this, [this](bool on) {
            if (m_loading || m_suppressLineup) return;
            m_cfg.lineup.auto_logo_size = on;
            if (m_rbLineup->isChecked()) schedulePreviewForce();
            scheduleSave();
        });
        connect(m_chkLpCropMode, &QCheckBox::toggled, this, [this](bool on) {
            if (m_loading || m_suppressLineup) return;
            m_preview->setLineupCropMode(on);
        });
        connect(m_cbLpPhoto, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int idx) {
            if (m_loading || m_suppressLineup || idx < 0) return;
            m_lineupSelected = idx;
            m_preview->setSelectedPhoto(idx);
            loadLineupPhotoUi();
        });
        connect(m_spLpX, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) { applyLineupPhotoFromUi(); });
        connect(m_spLpY, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) { applyLineupPhotoFromUi(); });
        connect(m_spLpScale, qOverload<int>(&QSpinBox::valueChanged), this, [this](int) { applyLineupPhotoFromUi(); });
        connect(m_btnLpReset, &QPushButton::clicked, this, [this]() { resetSelectedPhoto(); });
        connect(m_btnLpClearCrop, &QPushButton::clicked, this, [this]() { clearSelectedCrop(); });
        connect(m_btnLpLogoReset, &QPushButton::clicked, this, [this]() { resetSelectedLogo(); });
        connect(m_btnLpResetAll, &QPushButton::clicked, this, [this]() { resetAllPhotos(); });
        connect(m_btnLpGen, &QPushButton::clicked, this, [this]() { generateLineup(); });
        connect(m_btnLpOpen, &QPushButton::clicked, this, [this]() { openLineupOutDir(); });
        connect(m_preview, &PreviewWidget::lineupPhotoSelected, this, [this](int idx) { onLineupPhotoSelected(idx); });
        connect(m_preview, &PreviewWidget::lineupPhotoChanged, this,
                [this](int idx, double x, double y, double scale, double cx, double cy, double cw, double ch) {
                    onLineupPhotoChanged(idx, x, y, scale, cx, cy, cw, ch);
                });
        connect(m_preview, &PreviewWidget::lineupLogoSelected, this,
                [this](int idx) { onLineupLogoSelected(idx); });
        connect(m_preview, &PreviewWidget::lineupLogoChanged, this,
                [this](int idx, double x, double y, double scale) { onLineupLogoChanged(idx, x, y, scale); });
    }

    // 预览工具条
    connect(m_rbPersonal, &QRadioButton::toggled, this, [this](bool) { if (!m_loading) schedulePreviewForce(); });
    connect(m_rbFaction, &QRadioButton::toggled, this, [this](bool) { if (!m_loading) schedulePreviewForce(); });
    connect(m_rbLineup, &QRadioButton::toggled, this, [this](bool) { if (!m_loading) schedulePreviewForce(); });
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
        m_cfg.view.workspace_mode = idx;
        syncPreviewModeFromTab(idx);
        schedulePreviewForce();
        scheduleSave();
    });
}

// ============================================================ 保存 / 状态
void MainWindow::onContentChanged()
{
    if (!m_cfg.lineup.custom_meta) updateLineupMetaUi();
    updateFactionInfoUi();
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
        m_cfg.view.workspace_mode = m_tabs->currentIndex();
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

void MainWindow::writeLineupTemplate(const QString& pathIn)
{
    QString path = pathIn.trimmed();
    if (path.isEmpty()) path = QDir(m_appDir).filePath(QStringLiteral("出战表.xlsx"));
    if (QFile::exists(path))
    {
        if (QMessageBox::question(this, QStringLiteral("生成模板"),
                                  QStringLiteral("文件已存在，是否覆盖？\n") + QDir::toNativeSeparators(path),
                                  QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) return;
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
    {
        QMessageBox::warning(this, QStringLiteral("生成模板失败"), QStringLiteral("无法写入：") + QDir::toNativeSeparators(path));
        return;
    }
    f.write(QByteArray::fromBase64(kLineupTemplateB64));
    f.close();
    QMessageBox::information(this, QStringLiteral("模板已生成"),
                             QStringLiteral("已生成出战表模板：\n") + QDir::toNativeSeparators(path));
}

void MainWindow::openPathSettings()
{
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("路径设置（全局文件路径）"));
    dlg.resize(960, 720);
    QVBoxLayout* v = new QVBoxLayout(&dlg);
    v->setContentsMargins(18, 16, 18, 14);
    v->setSpacing(7);
    auto section = [&](const QString& text) {
        QLabel* l = new QLabel(text);
        QFont f = l->font(); f.setBold(true); l->setFont(f);
        l->setStyleSheet(QStringLiteral("color: #115E59; margin-top: 4px;"));
        v->addWidget(l);
    };
    auto addRow = [&](const QString& label, const QString& value, bool folder, const QString& title,
                      const QString& filter, bool tplButton = false, bool noBrowse = false) -> QLineEdit* {
        QHBoxLayout* h = row();
        QLabel* l = makeLabel(label); l->setFixedWidth(176);
        QLineEdit* ed = makeEdit(); ed->setText(value);
        QPushButton* b = makeBtn(folder ? QStringLiteral("选择") : QStringLiteral("浏览"));
        b->setFixedWidth(64);
        h->addWidget(l); h->addWidget(ed, 1);
        if (!noBrowse) h->addWidget(b);
        if (folder && !noBrowse)
            connect(b, &QPushButton::clicked, this, [this, ed, title]() { browseFolder(ed, title); });
        else if (!noBrowse)
            connect(b, &QPushButton::clicked, this, [this, ed, title, filter]() { browseFile(ed, title, filter); });
        if (tplButton)
        {
            QPushButton* tb = makeBtn(QStringLiteral("生成模板")); tb->setFixedWidth(84);
            h->addWidget(tb);
            connect(tb, &QPushButton::clicked, this, [this, ed]() {
                QString p = ed->text().trimmed();
                if (p.isEmpty()) { p = QDir(m_appDir).filePath(QStringLiteral("出战表.xlsx")); ed->setText(p); }
                writeLineupTemplate(p);
            });
        }
        v->addLayout(h);
        return ed;
    };
    const QString xf = QStringLiteral("Excel 表格 (*.xlsx *.xlsm);;所有文件 (*)");
    const QString pf = QStringLiteral("PNG/JPG 图片 (*.png *.jpg *.jpeg *.webp *.bmp);;所有文件 (*)");
    section(QStringLiteral("数据与素材"));
    QLineEdit* edDaily = addRow(QStringLiteral("当日积分表"), m_cfg.files.daily, false, QStringLiteral("选择当日积分表"), xf);
    QLineEdit* edBaseP = addRow(QStringLiteral("个人积分底图"), m_cfg.files.base_personal, false, QStringLiteral("选择个人积分底图"), pf);
    QLineEdit* edFaction = addRow(QStringLiteral("门派积分表"), m_cfg.files.faction_xlsx, false, QStringLiteral("选择门派积分表"), xf);
    QLineEdit* edBaseF = addRow(QStringLiteral("门派积分底图"), m_cfg.files.base_faction, false, QStringLiteral("选择门派积分底图"), pf);
    QLineEdit* edRoster = addRow(QStringLiteral("选手名单"), m_cfg.files.roster, false, QStringLiteral("选择选手名单"), xf);
    QLineEdit* edLogoDir = addRow(QStringLiteral("门派 Logo 目录"), m_cfg.files.logo_dir, true, QStringLiteral("选择门派 Logo 文件夹"), QString());
    section(QStringLiteral("输出目录"));
    QLineEdit* edOutP = addRow(QStringLiteral("个人积分输出目录"), m_cfg.outputs.personal_dir, true, QStringLiteral("选择个人积分输出文件夹"), QString());
    QLineEdit* edOutF = addRow(QStringLiteral("门派积分输出目录"), m_cfg.outputs.faction_dir, true, QStringLiteral("选择门派积分输出文件夹"), QString());
    QLineEdit* edLpOut = addRow(QStringLiteral("出战表输出目录"), m_cfg.lineup.output_dir, true, QStringLiteral("选择出战表输出文件夹"), QString());
    section(QStringLiteral("出战表素材"));
    QLineEdit* edLpPlain = addRow(QStringLiteral("出战表底图（无投食）"), m_cfg.lineup.base_plain, false, QStringLiteral("选择出战表底图（无投食二维码）"), pf);
    QLineEdit* edLpFeed = addRow(QStringLiteral("出战表底图（带投食）"), m_cfg.lineup.base_feed, false, QStringLiteral("选择出战表底图（带投食二维码）"), pf);
    QLineEdit* edPhotoDir = addRow(QStringLiteral("选手照片索引目录"), m_cfg.lineup.photo_dir, true, QStringLiteral("选择选手照片索引文件夹"), QString());
    QLineEdit* edSuffix = addRow(QStringLiteral("选手照片后缀"), m_cfg.lineup.photo_suffix, false, QString(), QString(), false, true);
    QLineEdit* edLpXlsx = addRow(QStringLiteral("出战名单表（出战表.xlsx）"), m_cfg.lineup.lineup_xlsx, false,
                                 QStringLiteral("选择出战名单表（出战表.xlsx）"), xf, true);
    v->addWidget(makeMuted(QStringLiteral(
        "所有路径与照片后缀统一在这里设置；修改后点击「确定」立即生效并自动保存到 config.json。\n"
        "出战表.xlsx 按「出战日期」读取选手ID（序号 1–12），照片按选手ID+后缀在「选手照片索引目录」查找（如 633-彩.png）；姓名/门派可由选手名单.xlsx 补齐。文件不存在时程序回退到当日积分表顺序，并可在这里点「生成模板」。")));
    QDialogButtonBox* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    box->button(QDialogButtonBox::Ok)->setText(QStringLiteral("确定"));
    box->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    v->addWidget(box);
    if (dlg.exec() != QDialog::Accepted) return;

    const QString oldDaily = m_cfg.files.daily;
    m_cfg.files.daily = edDaily->text().trimmed();
    m_cfg.files.base_personal = edBaseP->text().trimmed();
    m_cfg.files.faction_xlsx = edFaction->text().trimmed();
    m_cfg.files.base_faction = edBaseF->text().trimmed();
    m_cfg.files.roster = edRoster->text().trimmed();
    m_cfg.files.logo_dir = edLogoDir->text().trimmed();
    m_cfg.outputs.personal_dir = edOutP->text().trimmed();
    m_cfg.outputs.faction_dir = edOutF->text().trimmed();
    m_cfg.lineup.output_dir = edLpOut->text().trimmed();
    m_cfg.lineup.base_plain = edLpPlain->text().trimmed();
    m_cfg.lineup.base_feed = edLpFeed->text().trimmed();
    m_cfg.lineup.photo_dir = edPhotoDir->text().trimmed();
    m_cfg.lineup.photo_suffix = edSuffix->text().trimmed();
    m_cfg.lineup.lineup_xlsx = edLpXlsx->text().trimmed();

    const QString outDefault = QDir(m_appDir).filePath(QStringLiteral("输出"));
    if (m_cfg.outputs.personal_dir.isEmpty()) m_cfg.outputs.personal_dir = outDefault;
    if (m_cfg.outputs.faction_dir.isEmpty()) m_cfg.outputs.faction_dir = outDefault;
    if (m_cfg.lineup.output_dir.isEmpty()) m_cfg.lineup.output_dir = m_cfg.outputs.personal_dir;
    if (m_cfg.files.logo_dir.isEmpty()) m_cfg.files.logo_dir = QDir(m_appDir).filePath(QStringLiteral("门派logo"));
    m_logoDir = m_cfg.files.logo_dir;
    if (m_cfg.files.daily != oldDaily)
    {
        const QString dt = deriveDate(QFileInfo(m_cfg.files.daily).completeBaseName());
        if (!dt.isEmpty()) m_edDate->setText(dt);
    }
    m_cbLogoFaction->clear();
    m_cbLogoFaction->addItems(ReportData::logoFactionNames(m_logoDir));
    if (m_cbLogoFaction->count() > 0) m_cbLogoFaction->setCurrentIndex(0);
    loadLogoIndivUi();
    m_hasPlayers = m_hasGroups = m_hasRoster = false;
    schedulePreviewForce();
    scheduleSave();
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

void MainWindow::buildLineupData(QString& line1, QString& line2, QVector<LineupPhoto>& photos,
                                 QVector<QImage>& logos, QStringList& warnings)
{
    photos.clear();
    logos.clear();
    warnings.clear();
    QStringList names, tableFactions, tableIds, tableNames;
    bool usedTable = false, usedManual = false;
    QString dateText = m_cfg.meta.date.trimmed();
    if (dateText.isEmpty() && !m_cfg.files.daily.isEmpty()) dateText = fileDateTag(m_cfg.files.daily);
    if (m_cfg.lineup.use_manual_ids)
    {
        usedManual = true;
        int manualCount = 0;
        for (int i = 0; i < Lineup::kSlots; ++i)
        {
            const QString id = m_cfg.lineup.manual_ids.value(i).trimmed();
            if (!id.isEmpty()) ++manualCount;
            tableIds << id;
            tableNames << QString();
            tableFactions << QString();
            names << id;
        }
        if (manualCount == 0)
            warnings << QStringLiteral("手动输入的选手ID为空；请在「出战表」页填写选手ID，或取消「使用手动输入的选手ID」切回表格名单");
        else if (manualCount < Lineup::kSlots)
            warnings << QStringLiteral("手动输入目前有 %1 位选手ID，其余槽位为空").arg(manualCount);
    }
    else if (!m_cfg.lineup.lineup_xlsx.trimmed().isEmpty() && QFile::exists(m_cfg.lineup.lineup_xlsx))
    {
        try
        {
            bool foundDate = false;
            const QVector<LineupRow> rows = ReportData::parseLineupXlsx(m_cfg.lineup.lineup_xlsx, dateText, &foundDate);
            if (!rows.isEmpty())
            {
                usedTable = true;
                if (!foundDate)
                    warnings << QStringLiteral("出战表.xlsx 未找到「%1」的行，已直接使用导入表内唯一日期的选手名单").arg(dateText);
                for (const LineupRow& r : rows)
                {
                    tableIds << r.id;
                    tableNames << r.name;
                    names << (r.name.isEmpty() ? r.id : r.name);
                    tableFactions << r.faction;
                }
            }
            else
                warnings << QStringLiteral("出战表.xlsx 中没有找到 %1 的出战名单，已改用当日积分表选手顺序").arg(dateText);
        }
        catch (const ZbError& e)
        {
            warnings << QStringLiteral("读取出战表.xlsx 失败（%1），已改用当日积分表选手顺序").arg(e.message());
        }
        catch (...)
        {
            warnings << QStringLiteral("读取出战表.xlsx 失败，已改用当日积分表选手顺序");
        }
    }
    else if (!m_cfg.lineup.lineup_xlsx.trimmed().isEmpty())
    {
        warnings << QStringLiteral("未找到出战表.xlsx，已改用当日积分表选手顺序");
    }
    if (!usedTable && !usedManual)
    {
        if (m_cfg.files.daily.isEmpty() || !QFile::exists(m_cfg.files.daily))
            throw ZbError(QStringLiteral("找不到当日积分表（出战表需要其中的参战选手）：") + m_cfg.files.daily);
        names = ReportData::parseDailyParticipantNames(m_cfg.files.daily);
        if (names.isEmpty()) throw ZbError(QStringLiteral("当日积分表中没有找到参战选手"));
        tableFactions.clear();
    }
    if (names.size() > Lineup::kSlots)
    {
        warnings << (usedTable ? QStringLiteral("出战表.xlsx 名单有 %1 人，出战表只取前 %2 位")
                               : QStringLiteral("当日积分表选手有 %1 人，出战表只取前 %2 位")).arg(names.size()).arg(Lineup::kSlots);
        names = names.mid(0, Lineup::kSlots);
        if (!tableFactions.isEmpty()) tableFactions = tableFactions.mid(0, Lineup::kSlots);
        if (!tableIds.isEmpty()) tableIds = tableIds.mid(0, Lineup::kSlots);
        if (!tableNames.isEmpty()) tableNames = tableNames.mid(0, Lineup::kSlots);
    }
    else if (names.size() < Lineup::kSlots)
    {
        warnings << (usedTable ? QStringLiteral("出战表.xlsx 名单只有 %1 位选手（底图有 %2 个位置）")
                               : QStringLiteral("当日积分表选手只有 %1 人（底图有 %2 个位置）")).arg(names.size()).arg(Lineup::kSlots);
    }

    QString l1, l2, fline;
    if (m_cfg.lineup.custom_meta)
    {
        line1 = m_cfg.lineup.meta1;
        line2 = m_cfg.lineup.meta2;
    }
    else
    {
        composeLines(l1, l2, fline);
        line1 = l1;
        line2 = l2;
    }

    QHash<QString, RosterEntry> roster = getRoster();
    QHash<QString, RosterEntry> rosterById = ReportData::loadRosterById(m_cfg.files.roster);
    QHash<QString, QString> logoIndex = ReportData::buildLogoIndex(m_logoDir);
    QHash<QString, QString> photoIndex = Lineup::buildPhotoIndex(m_cfg.lineup.photo_dir, m_cfg.lineup.photo_suffix);
    QHash<QString, LineupFace> faceIndex = Lineup::loadFaces(m_cfg.lineup.photo_dir);

    QStringList missingPhoto, missingRoster, missingLogo, missingFace;
    for (int i = 0; i < names.size(); ++i)
    {
        LineupPhoto ph;
        ph.slot = i;
        const QString tableId = tableIds.value(i).trimmed();
        const QString tableName = tableNames.value(i).trimmed();
        const QString tableFaction = tableFactions.value(i).trimmed();
        const bool emptySlot = tableId.isEmpty() && tableName.isEmpty() && names.at(i).trimmed().isEmpty();
        const RosterEntry* re = nullptr;
        if (!tableId.isEmpty())
        {
            auto itId = rosterById.constFind(ReportData::norm(tableId));
            if (itId != rosterById.constEnd()) re = &itId.value();
            if (!re)
            {
                auto itName = roster.constFind(ReportData::norm(tableId));
                if (itName != roster.constEnd()) re = &itName.value();
            }
        }
        if (!re && !tableName.isEmpty())
        {
            auto itName = roster.constFind(ReportData::norm(tableName));
            if (itName != roster.constEnd()) re = &itName.value();
        }
        if (!re && tableId.isEmpty())
        {
            auto itName = roster.constFind(ReportData::norm(names.at(i)));
            if (itName != roster.constEnd()) re = &itName.value();
        }
        ph.name = !tableName.isEmpty() ? tableName
            : (!tableId.isEmpty() ? (re ? re->name : tableId) : names.at(i).trimmed());
        ph.key = ReportData::norm(ph.name);
        if (!re && !emptySlot) missingRoster << ph.name;

        // 照片：优先按选手ID匹配（照片文件名 = 选手ID + 后缀）；找不到时按表格姓名/名单规范名回退，
        // 兼容名单里的数字ID与照片文件名（如 7020 → 冰冰-彩.png）不一致的情况。
        QString photoPath;
        QStringList photoKeys;
        if (!tableId.isEmpty()) photoKeys << tableId;
        if (!tableName.isEmpty()) photoKeys << tableName;
        if (re && !re->name.isEmpty()) photoKeys << re->name;
        if (tableId.isEmpty()) photoKeys << ph.name;
        for (const QString& pk : photoKeys)
        {
            if (pk.trimmed().isEmpty()) continue;
            auto pit = photoIndex.constFind(ReportData::norm(pk));
            if (pit != photoIndex.constEnd()) { photoPath = pit.value(); break; }
        }
        if (!photoPath.isEmpty())
        {
            QImage img(photoPath);
            if (!img.isNull())
            {
                ph.photoPath = photoPath;
                ph.image = img.convertToFormat(QImage::Format_ARGB32);
            }
        }
        if (ph.image.isNull() && !emptySlot) missingPhoto << (tableId.isEmpty() ? ph.name : tableId);
        if (!ph.image.isNull())
        {
            Lineup::opaqueBounds(ph.image, ph.opaqueTop, ph.opaqueBottom);
            // 人脸索引的 key 是照片文件名（去掉后缀后归一化）——用于按人脸宽度自动统一缩放
            QString stem = QFileInfo(photoPath).completeBaseName();
            if (!m_cfg.lineup.photo_suffix.isEmpty() && stem.endsWith(m_cfg.lineup.photo_suffix, Qt::CaseInsensitive))
                stem.chop(m_cfg.lineup.photo_suffix.size());
            auto fit = faceIndex.constFind(ReportData::norm(stem));
            if (fit != faceIndex.constEnd())
            {
                ph.faceW = fit.value().w;
                ph.faceSrc = QRectF(fit.value().x, fit.value().y, fit.value().w, fit.value().h);
                ph.faceDetected = true;
            }
            if (ph.faceW <= 0.0) missingFace << ph.name;
        }
        if (ph.faceSrc.isEmpty())
            ph.faceSrc = Lineup::defaultFaceSrc(ph.image.isNull() ? QSize(240, 261) : ph.image.size(),
                                                ph.opaqueTop, ph.opaqueBottom);
        ph.autoScale = m_cfg.lineup.auto_face_size ? Lineup::faceAutoScale(ph.faceW) : 1.0;

        // 门派 logo：以选手名单.xlsx 中按选手ID/姓名匹配到的门派为准；
        // 表格「门派（可选）」只在选手名单中找不到该选手时作为兜底。
        QString faction = re ? re->faction : tableFaction;
        ph.faction = faction;
        QImage logo;
        if (!faction.isEmpty())
        {
            QString lp = logoIndex.value(ReportData::norm(faction));
            if (!lp.isEmpty())
            {
                QImage li(lp);
                if (!li.isNull()) logo = li.convertToFormat(QImage::Format_ARGB32);
            }
            if (logo.isNull()) missingLogo << faction;
        }
        if (!logo.isNull())
        {
            // 裁掉透明边，只保留可见内容，便于统一“视觉大小”和避让人脸
            const QRectF ab = Lineup::opaqueRect(logo);
            if (!ab.isEmpty()) logo = logo.copy(ab.toRect());
        }
        logos.append(logo);

        // 默认位置与缩放：槽位居中；照片内容底边贴住姓名木牌上边缘（内容过高时顶边贴住槽位上边界）；
        // 未手动调整的照片按人脸宽度自动统一缩放；若配置里保存过该选手的调整则覆盖。
        QSize src = ph.image.isNull() ? QSize(240, 261) : ph.image.size();
        QRectF dr = Lineup::defaultPhotoRect(i, src, ph.autoScale, ph.opaqueTop, ph.opaqueBottom);
        ph.x = dr.x();
        ph.y = dr.y();
        ph.scale = ph.autoScale;
        ph.cropX = 0; ph.cropY = 0; ph.cropW = 1.0; ph.cropH = 1.0;
        auto oit = m_cfg.lineup.photos.constFind(ph.key);
        if (oit != m_cfg.lineup.photos.constEnd())
        {
            const LineupPhotoCfg& c = oit.value();
            ph.x = c.x; ph.y = c.y; ph.scale = c.scale;
            ph.cropX = c.crop_x; ph.cropY = c.crop_y; ph.cropW = c.crop_w; ph.cropH = c.crop_h;
            ph.overridden = true;
        }
        // 面部大小统一：开启后对所有照片使用按脸宽计算的自动缩放（手动 X/裁切仍保留）
        if (m_cfg.lineup.auto_face_size) ph.scale = ph.autoScale;
        // 脸部高度统一：所有照片的脸部中心对齐到木牌上方 140px；并只拉伸脸以下身体补齐底部空白
        if (m_cfg.lineup.auto_face_height)
            Lineup::applyAutoFaceHeight(ph, i);
        if (m_cfg.lineup.auto_center_person)
            Lineup::applyAutoCenter(ph, i);
        photos.append(ph);
    }
    layoutLineupLogos(photos, logos);
    if (!missingRoster.isEmpty())
        warnings << QStringLiteral("选手名单中未匹配：") + missingRoster.join(QStringLiteral("、"));
    if (!missingPhoto.isEmpty())
        warnings << QStringLiteral("缺少定妆照（文件名=选手ID/姓名+%1+图片扩展名）：").arg(m_cfg.lineup.photo_suffix) + missingPhoto.join(QStringLiteral("、"));
    if (!missingLogo.isEmpty())
        warnings << QStringLiteral("缺少门派logo：") + missingLogo.join(QStringLiteral("、"));
    if ((m_cfg.lineup.auto_face_size || m_cfg.lineup.auto_face_height) && !missingFace.isEmpty())
    {
        if (faceIndex.isEmpty())
            warnings << QStringLiteral("未找到人脸索引 faces.json，面部大小/高度使用回退");
        else
            warnings << QStringLiteral("未检测到人脸（面部使用回退）：") + missingFace.join(QStringLiteral("、"));
    }
}

void MainWindow::layoutLineupLogos(QVector<LineupPhoto>& photos, const QVector<QImage>& logos) const
{
    for (int i = 0; i < photos.size(); ++i)
    {
        LineupPhoto& p = photos[i];
        p.logoRect = QRectF();
        p.logoAdjusted = false;
        if (i >= logos.size() || logos.at(i).isNull()) continue;
        // 手动拖动/缩放过的 Logo 以保存值为准；照片移动/缩放/裁切或自动布局变化不再覆盖它
        auto lit = m_cfg.lineup.logos.constFind(p.key);
        if (lit != m_cfg.lineup.logos.constEnd())
        {
            const LineupLogoCfg& c = lit.value();
            const QSize sz = logos.at(i).size();
            p.logoRect = QRectF(c.x, c.y, sz.width() * c.scale, sz.height() * c.scale);
            p.logoAdjusted = false;
            continue;
        }
        // 全局/单门派 Logo 缩放（与「Logo/输出」页共用）
        double manual = m_cfg.logo.global;
        const QString nf = ReportData::norm(p.faction);
        for (auto it = m_cfg.logo.overrides.constBegin(); it != m_cfg.logo.overrides.constEnd(); ++it)
        {
            if (ReportData::norm(it.key()) == nf)
            {
                manual = it.value();
                break;
            }
        }
        bool adjusted = false;
        p.logoRect = Lineup::layoutLogo(i, logos.at(i).size(), m_cfg.lineup.auto_logo_size,
                                        manual, Lineup::faceRect(p), adjusted);
        p.logoAdjusted = adjusted;
    }
}

QString MainWindow::lineupOutputDir() const
{
    QString d = m_cfg.lineup.output_dir.trimmed();
    if (d.isEmpty()) d = m_cfg.outputs.personal_dir.trimmed();
    if (d.isEmpty()) d = QDir(m_appDir).filePath(QStringLiteral("输出"));
    return d;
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
            m_preview->setLineupMode(false);
            m_preview->setLineupPhotos(QVector<LineupPhoto>());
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
        else if (m_rbFaction->isChecked())
        {
            m_preview->setLineupMode(false);
            m_preview->setLineupPhotos(QVector<LineupPhoto>());
            if (m_cfg.files.base_faction.isEmpty() || !QFile::exists(m_cfg.files.base_faction))
                throw ZbError(QStringLiteral("找不到门派积分底图"));
            QVector<FactionGroup> groups = getGroups();
            QImage img = Renderer::renderFaction(m_cfg.files.base_faction, groups, fline,
                                                 m_cfg.options.draw_meta, m_cfg.styles, m_cfg.regions, m_cfg.grid);
            assignPreview(img);
            setStatus(QStringLiteral("预览已更新（门派积分，%1 个组）").arg(groups.size()));
        }
        else // 出战表
        {
            QString basePath = m_cfg.lineup.use_feed ? m_cfg.lineup.base_feed : m_cfg.lineup.base_plain;
            if (basePath.isEmpty() || !QFile::exists(basePath))
                throw ZbError(QStringLiteral("找不到出战表底图：") + basePath);
            QString l1, l2;
            QVector<LineupPhoto> photos;
            QVector<QImage> logos;
            QStringList warnings;
            buildLineupData(l1, l2, photos, logos, warnings);
            LineupRenderData data;
            data.line1 = l1;
            data.line2 = l2;
            data.photos = photos;
            data.logos = logos;
            // 预览背景为底图+两行文字+姓名；照片与门派 logo 由预览控件按
            // 底图/文字/姓名 → 照片 → logo 的顺序叠加，便于拖动/缩放/裁切的实时编辑
            QImage img = Renderer::renderLineup(basePath, data, m_cfg.options.draw_meta, m_cfg.styles, false, false);
            if (m_lineupNumBase != basePath || m_lineupNumOverlay.isNull())
            {
                const QImage baseImg = Renderer::loadBitmap(basePath);
                m_lineupNumOverlay = Lineup::numberOverlay(baseImg);
                m_lineupNumBase = basePath;
            }
            m_lineupPhotos = photos;
            m_lineupLogos = logos;
            if (m_lineupSelected < 0 && !m_lineupPhotos.isEmpty()) m_lineupSelected = 0;
            if (m_lineupSelected >= m_lineupPhotos.size()) m_lineupSelected = -1;
            m_preview->setLineupMode(true);
            m_preview->setLineupPhotos(m_lineupPhotos);
            m_preview->setLineupLogos(m_lineupLogos);
            m_preview->setLineupNumbers(m_lineupNumOverlay);
            m_preview->setSelectedPhoto(m_lineupSelected);
            m_preview->setImage(img, m_cfg.view.zoom, m_cfg.view.panx, m_cfg.view.pany);
            refreshLineupPhotoCombo();
            updateZoomLabel();
            int withPhoto = 0;
            for (const LineupPhoto& ph : photos)
                if (!ph.image.isNull()) ++withPhoto;
            QString st = QStringLiteral("预览已更新（出战表，%1 人；照片 %2/%1）").arg(photos.size()).arg(withPhoto);
            if (!warnings.isEmpty()) st += QStringLiteral("；") + warnings.join(QStringLiteral("；"));
            setStatus(st);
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

void MainWindow::generateFaction()
{
    try
    {
        QString line1, line2, fline;
        composeLines(line1, line2, fline);
        QVector<FactionGroup> groups = getGroups();
        QString tag = dateTag(m_cfg.meta.date);
        if (tag.isEmpty()) tag = fileDateTag(m_cfg.files.daily);
        QString dirF = m_cfg.outputs.faction_dir.isEmpty() ? QDir(m_appDir).filePath(QStringLiteral("输出"))
                                                           : m_cfg.outputs.faction_dir;
        if (!QDir().mkpath(dirF))
            throw ZbError(QStringLiteral("无法创建输出目录：") + dirF);
        QString pathF = QDir(dirF).filePath(tag + QStringLiteral("门派积分.png"));
        QImage img = Renderer::renderFaction(m_cfg.files.base_faction, groups, fline,
                                             m_cfg.options.draw_meta, m_cfg.styles, m_cfg.regions, m_cfg.grid);
        if (!img.save(pathF, "PNG")) throw ZbError(QStringLiteral("保存图片失败：") + pathF);
        saveCfgNow();
        setStatus(QStringLiteral("生成完成：%1 门派积分").arg(tag));
        QMessageBox::information(this, QStringLiteral("门派积分生成完成"),
                                 QStringLiteral("图片已生成到：\n") + QDir::toNativeSeparators(pathF));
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

// ============================================================ 出战表：照片编辑 / 生成
void MainWindow::applyLineupPhotoFromUi()
{
    if (m_suppressLineup || m_loading) return;
    if (m_lineupSelected < 0 || m_lineupSelected >= m_lineupPhotos.size()) return;
    LineupPhoto& p = m_lineupPhotos[m_lineupSelected];
    if (p.image.isNull()) return;
    p.x = m_spLpX->value();
    p.y = m_spLpY->value();
    p.scale = m_cfg.lineup.auto_face_size ? p.autoScale : (m_spLpScale->value() / 100.0);
    if (m_cfg.lineup.auto_face_height) Lineup::applyAutoFaceHeight(p, m_lineupSelected);
    if (m_cfg.lineup.auto_center_person) Lineup::applyAutoCenter(p, m_lineupSelected);
    p.overridden = true;
    LineupPhotoCfg c;
    c.x = p.x; c.y = p.y; c.scale = p.scale;
    c.crop_x = p.cropX; c.crop_y = p.cropY; c.crop_w = p.cropW; c.crop_h = p.cropH;
    m_cfg.lineup.photos[p.key] = c;
    layoutLineupLogos(m_lineupPhotos, m_lineupLogos);
    m_preview->setLineupPhotos(m_lineupPhotos);
    loadLineupPhotoUi();
    scheduleSave();
}

void MainWindow::onLineupPhotoSelected(int index)
{
    if (index < 0 || index >= m_lineupPhotos.size())
    {
        m_lineupSelected = -1;
        loadLineupPhotoUi();
        return;
    }
    m_lineupSelected = index;
    m_suppressLineup = true;
    if (m_cbLpPhoto && index < m_cbLpPhoto->count())
        m_cbLpPhoto->setCurrentIndex(index);
    m_suppressLineup = false;
    loadLineupPhotoUi();
}

void MainWindow::onLineupPhotoChanged(int index, double x, double y, double scale,
                                      double cropX, double cropY, double cropW, double cropH)
{
    if (index < 0 || index >= m_lineupPhotos.size()) return;
    LineupPhoto& p = m_lineupPhotos[index];
    p.x = x; p.y = y; p.scale = m_cfg.lineup.auto_face_size ? p.autoScale : scale;
    p.cropX = cropX; p.cropY = cropY; p.cropW = cropW; p.cropH = cropH;
    if (m_cfg.lineup.auto_face_height) Lineup::applyAutoFaceHeight(p, index);
    if (m_cfg.lineup.auto_center_person) Lineup::applyAutoCenter(p, index);
    p.overridden = true;
    LineupPhotoCfg c;
    c.x = p.x; c.y = p.y; c.scale = p.scale;
    c.crop_x = cropX; c.crop_y = cropY; c.crop_w = cropW; c.crop_h = cropH;
    m_cfg.lineup.photos[p.key] = c;
    // 照片位置/缩放/裁切变化会改变人脸位置：实时重算该槽位 logo 的避让位置
    layoutLineupLogos(m_lineupPhotos, m_lineupLogos);
    m_preview->setLineupPhotos(m_lineupPhotos);
    if (index == m_lineupSelected) loadLineupPhotoUi();
    scheduleSave();
}

void MainWindow::onLineupLogoSelected(int index)
{
    if (index < 0 || index >= m_lineupPhotos.size())
    {
        m_lineupSelected = -1;
        loadLineupPhotoUi();
        return;
    }
    m_lineupSelected = index;
    m_suppressLineup = true;
    if (m_cbLpPhoto && index < m_cbLpPhoto->count())
        m_cbLpPhoto->setCurrentIndex(index);
    m_suppressLineup = false;
    loadLineupPhotoUi();
}

void MainWindow::onLineupLogoChanged(int index, double x, double y, double scale)
{
    if (index < 0 || index >= m_lineupPhotos.size() || index >= m_lineupLogos.size()) return;
    const QImage& lg = m_lineupLogos.at(index);
    if (lg.isNull()) return;
    LineupPhoto& p = m_lineupPhotos[index];
    const double sc = qBound(0.05, scale, 12.0);
    p.logoRect = QRectF(x, y, lg.width() * sc, lg.height() * sc);
    p.logoAdjusted = false;
    LineupLogoCfg c;
    c.x = x; c.y = y; c.scale = sc;
    m_cfg.lineup.logos[p.key] = c;
    if (index == m_lineupSelected) loadLineupPhotoUi();
    scheduleSave();
}

void MainWindow::resetSelectedLogo()
{
    if (m_lineupSelected < 0 || m_lineupSelected >= m_lineupPhotos.size()) return;
    const LineupPhoto& p = m_lineupPhotos[m_lineupSelected];
    if (m_lineupSelected >= m_lineupLogos.size() || m_lineupLogos.at(m_lineupSelected).isNull()) return;
    if (!m_cfg.lineup.logos.contains(p.key))
    {
        setStatus(QStringLiteral("该选手的门派 Logo 已是自动布局（未手动移动或缩放）。"));
        return;
    }
    m_cfg.lineup.logos.remove(p.key);
    layoutLineupLogos(m_lineupPhotos, m_lineupLogos);
    m_preview->setLineupPhotos(m_lineupPhotos);
    loadLineupPhotoUi();
    scheduleSave();
    setStatus(QStringLiteral("已恢复该选手门派 Logo 的自动大小与人脸避让。"));
}

void MainWindow::resetSelectedPhoto()
{
    if (m_lineupSelected < 0 || m_lineupSelected >= m_lineupPhotos.size()) return;
    LineupPhoto& p = m_lineupPhotos[m_lineupSelected];
    QRectF dr = Lineup::defaultPhotoRect(m_lineupSelected, Lineup::sourceSize(p), p.autoScale,
                                         p.opaqueTop, p.opaqueBottom);
    p.x = dr.x(); p.y = dr.y(); p.scale = p.autoScale;
    p.cropX = 0; p.cropY = 0; p.cropW = 1.0; p.cropH = 1.0;
    if (m_cfg.lineup.auto_face_size) p.scale = p.autoScale;
    if (m_cfg.lineup.auto_face_height) Lineup::applyAutoFaceHeight(p, m_lineupSelected);
    if (m_cfg.lineup.auto_center_person) Lineup::applyAutoCenter(p, m_lineupSelected);
    p.overridden = false;
    m_cfg.lineup.photos.remove(p.key);
    layoutLineupLogos(m_lineupPhotos, m_lineupLogos);
    m_preview->setLineupPhotos(m_lineupPhotos);
    loadLineupPhotoUi();
    scheduleSave();
}

void MainWindow::clearSelectedCrop()
{
    if (m_lineupSelected < 0 || m_lineupSelected >= m_lineupPhotos.size()) return;
    LineupPhoto& p = m_lineupPhotos[m_lineupSelected];
    p.cropX = 0; p.cropY = 0; p.cropW = 1.0; p.cropH = 1.0;
    if (m_cfg.lineup.auto_face_size) p.scale = p.autoScale;
    if (m_cfg.lineup.auto_face_height) Lineup::applyAutoFaceHeight(p, m_lineupSelected);
    if (m_cfg.lineup.auto_center_person) Lineup::applyAutoCenter(p, m_lineupSelected);
    p.overridden = true;
    LineupPhotoCfg c;
    c.x = p.x; c.y = p.y; c.scale = p.scale;
    c.crop_x = 0; c.crop_y = 0; c.crop_w = 1.0; c.crop_h = 1.0;
    m_cfg.lineup.photos[p.key] = c;
    layoutLineupLogos(m_lineupPhotos, m_lineupLogos);
    m_preview->setLineupPhotos(m_lineupPhotos);
    loadLineupPhotoUi();
    scheduleSave();
}

void MainWindow::resetAllPhotos()
{
    if (m_cfg.lineup.photos.isEmpty() && m_cfg.lineup.logos.isEmpty())
    {
        setStatus(QStringLiteral("没有需要恢复的照片或 Logo 调整。"));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("恢复默认"),
                              QStringLiteral("确定清除全部选手照片的位置、缩放与裁切调整，以及门派 Logo 的手动位置和缩放吗？"),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) return;
    m_cfg.lineup.photos.clear();
    m_cfg.lineup.logos.clear();
    m_lineupSelected = -1;
    if (m_rbLineup->isChecked())
    {
        updatePreviewNow();
    }
    else
    {
        m_preview->setLineupPhotos(QVector<LineupPhoto>());
        loadLineupPhotoUi();
    }
    scheduleSave();
}

void MainWindow::onManualLineupIdsChanged()
{
    if (m_loading || m_suppressLineup) return;
    QStringList ids;
    for (int i = 0; i < Lineup::kSlots; ++i)
        ids << m_edLpIds.value(i)->text().trimmed();
    m_cfg.lineup.manual_ids = ids;
    // 直接在输入框里填写ID时自动切换到手动来源；表格名单仍原样保留，可随时取消勾选切回。
    if (!m_chkLpUseManualIds->isChecked())
    {
        m_suppressLineup = true;
        m_chkLpUseManualIds->setChecked(true);
        m_suppressLineup = false;
    }
    m_cfg.lineup.use_manual_ids = true;
    if (m_rbLineup->isChecked()) schedulePreviewForce();
    scheduleSave();
}

void MainWindow::importLineupIdsFromXlsx()
{
    const QString path = m_cfg.lineup.lineup_xlsx.trimmed();
    if (path.isEmpty() || !QFile::exists(path))
    {
        QMessageBox::warning(this, QStringLiteral("无法带入"),
                             QStringLiteral("找不到出战表.xlsx，请先在顶部「路径设置」中指定路径。"));
        return;
    }
    bool hasAny = false;
    for (QLineEdit* ed : m_edLpIds) if (!ed->text().trimmed().isEmpty()) { hasAny = true; break; }
    if (hasAny && QMessageBox::question(this, QStringLiteral("带入表格名单"),
                                        QStringLiteral("将用出战表.xlsx的名单覆盖当前 12 个手动输入框（表格文件与门派列不会修改）。继续吗？"),
                                        QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) return;
    QString dateText = m_cfg.meta.date.trimmed();
    if (dateText.isEmpty() && !m_cfg.files.daily.isEmpty()) dateText = fileDateTag(m_cfg.files.daily);
    QVector<LineupRow> rows;
    try
    {
        bool foundDate = false;
        rows = ReportData::parseLineupXlsx(path, dateText, &foundDate);
        if (rows.isEmpty())
        {
            QMessageBox::warning(this, QStringLiteral("无法带入"),
                                 QStringLiteral("出战表.xlsx 中没有可带入的选手名单（日期 %1）。").arg(dateText));
            return;
        }
    }
    catch (const ZbError& e)
    {
        QMessageBox::warning(this, QStringLiteral("无法带入"), QStringLiteral("读取出战表.xlsx失败：") + e.message());
        return;
    }
    catch (...)
    {
        QMessageBox::warning(this, QStringLiteral("无法带入"), QStringLiteral("读取出战表.xlsx失败。"));
        return;
    }
    QStringList ids;
    for (const LineupRow& r : rows)
    {
        if (ids.size() >= Lineup::kSlots) break;
        const QString v = r.id.trimmed().isEmpty() ? r.name.trimmed() : r.id.trimmed();
        if (!v.isEmpty()) ids << v;
    }
    if (ids.isEmpty())
    {
        QMessageBox::warning(this, QStringLiteral("无法带入"), QStringLiteral("出战表.xlsx 中没有可用的选手ID。"));
        return;
    }
    const int importedCount = ids.size();
    while (ids.size() < Lineup::kSlots) ids << QString();
    m_suppressLineup = true;
    for (int i = 0; i < Lineup::kSlots; ++i)
        m_edLpIds.at(i)->setText(ids.at(i));
    m_chkLpUseManualIds->setChecked(true);
    m_suppressLineup = false;
    m_cfg.lineup.manual_ids = ids;
    m_cfg.lineup.use_manual_ids = true;
    if (m_rbLineup->isChecked()) schedulePreviewForce();
    scheduleSave();
    setStatus(QStringLiteral("已从出战表.xlsx带入 %1 位选手ID到手动输入框，可继续修改；取消勾选可切回表格名单。").arg(importedCount));
}

void MainWindow::clearManualLineupIds()
{
    bool hasAny = false;
    for (QLineEdit* ed : m_edLpIds) if (!ed->text().trimmed().isEmpty()) { hasAny = true; break; }
    if (!hasAny)
    {
        setStatus(QStringLiteral("手动输入的选手ID已经为空。"));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("清空手动ID"),
                              QStringLiteral("确定清空 12 个手动输入的选手ID吗？出战表.xlsx名单不受影响。"),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) return;
    m_suppressLineup = true;
    for (QLineEdit* ed : m_edLpIds) ed->clear();
    m_chkLpUseManualIds->setChecked(false);
    m_suppressLineup = false;
    QStringList ids;
    for (int i = 0; i < Lineup::kSlots; ++i) ids << QString();
    m_cfg.lineup.manual_ids = ids;
    m_cfg.lineup.use_manual_ids = false;
    if (m_rbLineup->isChecked()) schedulePreviewForce();
    scheduleSave();
    setStatus(QStringLiteral("已清空手动输入的选手ID，并切换为使用出战表.xlsx名单。"));
}

void MainWindow::openLineupOutDir()
{
    QString dir = lineupOutputDir();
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

void MainWindow::generateLineup()
{
    try
    {
        QString l1, l2;
        QVector<LineupPhoto> photos;
        QVector<QImage> logos;
        QStringList warnings;
        buildLineupData(l1, l2, photos, logos, warnings);
        LineupRenderData data;
        data.line1 = l1;
        data.line2 = l2;
        data.photos = photos;
        data.logos = logos;
        QString tag = dateTag(m_cfg.meta.date);
        if (tag.isEmpty()) tag = fileDateTag(m_cfg.files.daily);
        QString outDir = lineupOutputDir();
        if (!QDir().mkpath(outDir))
            throw ZbError(QStringLiteral("无法创建输出目录：") + outDir);

        struct Variant { QString base; QString file; };
        QVector<Variant> variants;
        if (m_cfg.lineup.use_feed)
        {
            if (m_cfg.lineup.base_feed.isEmpty() || !QFile::exists(m_cfg.lineup.base_feed))
                throw ZbError(QStringLiteral("找不到出战表底图（带投食二维码）：") + m_cfg.lineup.base_feed);
            variants.append(Variant{m_cfg.lineup.base_feed, QStringLiteral("出战表%1-投食.png").arg(tag)});
        }
        else
        {
            if (m_cfg.lineup.base_plain.isEmpty() || !QFile::exists(m_cfg.lineup.base_plain))
                throw ZbError(QStringLiteral("找不到出战表底图（无投食二维码）：") + m_cfg.lineup.base_plain);
            variants.append(Variant{m_cfg.lineup.base_plain, QStringLiteral("出战表%1.png").arg(tag)});
            if (m_cfg.lineup.make_feed)
            {
                if (m_cfg.lineup.base_feed.isEmpty() || !QFile::exists(m_cfg.lineup.base_feed))
                    warnings << QStringLiteral("未找到带投食二维码底图，已跳过投食版");
                else
                    variants.append(Variant{m_cfg.lineup.base_feed, QStringLiteral("出战表%1-投食.png").arg(tag)});
            }
        }

        QStringList generated;
        for (const Variant& v : variants)
        {
            QImage img = Renderer::renderLineup(v.base, data, m_cfg.options.draw_meta, m_cfg.styles, true);
            QString path = QDir(outDir).filePath(v.file);
            if (!img.save(path, "PNG"))
                throw ZbError(QStringLiteral("保存图片失败：") + path);
            generated << QDir::toNativeSeparators(path);
        }
        saveCfgNow();
        setStatus(QStringLiteral("生成完成：出战表 %1（%2 个版本）").arg(tag).arg(generated.size()));
        QString msg = QStringLiteral("出战表已生成到：\n") + generated.join(QStringLiteral("\n"));
        if (!warnings.isEmpty()) msg += QStringLiteral("\n\n注意：\n") + warnings.join(QStringLiteral("\n"));
        QMessageBox::information(this, QStringLiteral("出战表生成完成"), msg);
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
