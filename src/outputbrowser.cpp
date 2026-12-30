#include "outputbrowser.h"
#include "ui.h"
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>
#include <QHeaderView>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QPainter>
#include <QClipboard>
#include <QApplication>
#include <QDesktopServices>
#include <QUrl>
#include <QIcon>
#include <algorithm>

namespace
{
QString formatSize(qint64 n)
{
    if (n < 1024) return QStringLiteral("%1 B").arg(n);
    if (n < 1024 * 1024) return QString::number(n / 1024.0, 'f', 1) + QStringLiteral(" KB");
    return QString::number(n / 1024.0 / 1024.0, 'f', 2) + QStringLiteral(" MB");
}

QPushButton* makeButton(QWidget* parent, const QString& text, bool primary = false)
{
    QPushButton* b = new QPushButton(text, parent);
    if (primary) b->setProperty("primary", true);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}
} // namespace

// ---------------- ImagePreview ----------------
ImagePreview::ImagePreview(QWidget* parent) : QWidget(parent)
{
    setMinimumSize(200, 200);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void ImagePreview::setImage(const QImage& img)
{
    m_image = img;
    update();
}

void ImagePreview::clearImage()
{
    m_image = QImage();
    update();
}

void ImagePreview::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), Ui::PREVIEW_BG);
    if (m_image.isNull())
    {
        p.setPen(QColor(170, 160, 145));
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("选择一个文件即可在右侧预览。"));
        return;
    }
    QSize scaled = m_image.size().scaled(size(), Qt::KeepAspectRatio);
    QSizeF s(scaled);
    QRectF target((width() - s.width()) / 2.0, (height() - s.height()) / 2.0, s.width(), s.height());
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.drawImage(target, m_image);
}

// ---------------- OutputBrowser ----------------
OutputBrowser::OutputBrowser(const QString& dir, QWidget* parent) : QDialog(parent), m_dir(dir)
{
    setWindowTitle(QStringLiteral("输出文件夹"));
    setWindowIcon(QIcon(QCoreApplication::applicationDirPath() + QStringLiteral("/图标.ico")));
    resize(1000, 660);
    setMinimumSize(780, 500);
    setModal(true);

    QVBoxLayout* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // 顶部
    QWidget* top = new QWidget(this);
    top->setObjectName(QStringLiteral("obTop"));
    top->setStyleSheet(QStringLiteral("QWidget#obTop { background: #FFFDF8; }"));
    top->setFixedHeight(60);
    QVBoxLayout* topLay = new QVBoxLayout(top);
    topLay->setContentsMargins(14, 7, 14, 6);
    topLay->setSpacing(4);
    m_lblPath = new QLabel(dir, top);
    m_lblPath->setStyleSheet(QStringLiteral("color: #2B241A;"));
    m_lblPath->setTextInteractionFlags(Qt::TextSelectableByMouse);
    topLay->addWidget(m_lblPath);
    QHBoxLayout* btnRow = new QHBoxLayout();
    btnRow->setSpacing(8);
    QPushButton* btnExplorer = makeButton(top, QStringLiteral("用资源管理器打开"));
    QPushButton* btnRefresh = makeButton(top, QStringLiteral("刷新"));
    QPushButton* btnCopy = makeButton(top, QStringLiteral("复制路径"));
    QPushButton* btnClose = makeButton(top, QStringLiteral("关闭"), true);
    btnRow->addWidget(btnExplorer);
    btnRow->addWidget(btnRefresh);
    btnRow->addWidget(btnCopy);
    btnRow->addStretch(1);
    btnRow->addWidget(btnClose);
    topLay->addLayout(btnRow);
    root->addWidget(top);

    // 主体
    QWidget* body = new QWidget(this);
    QHBoxLayout* bodyLay = new QHBoxLayout(body);
    bodyLay->setContentsMargins(0, 0, 0, 0);
    bodyLay->setSpacing(0);

    m_list = new QTreeWidget(body);
    m_list->setColumnCount(3);
    m_list->setHeaderLabels({QStringLiteral("文件名"), QStringLiteral("修改时间"), QStringLiteral("大小")});
    m_list->setRootIsDecorated(false);
    m_list->setUniformRowHeights(true);
    m_list->setAlternatingRowColors(false);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setFixedWidth(376);
    m_list->setColumnWidth(0, 176);
    m_list->setColumnWidth(1, 134);
    m_list->setColumnWidth(2, 60);
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setSectionsClickable(false);
    bodyLay->addWidget(m_list);

    m_preview = new ImagePreview(body);
    bodyLay->addWidget(m_preview, 1);
    root->addWidget(body, 1);

    // 底部信息
    QWidget* bottom = new QWidget(this);
    bottom->setObjectName(QStringLiteral("obBottom"));
    bottom->setStyleSheet(QStringLiteral("QWidget#obBottom { background: #FFFDF8; }"));
    bottom->setFixedHeight(36);
    QHBoxLayout* botLay = new QHBoxLayout(bottom);
    botLay->setContentsMargins(14, 6, 14, 6);
    m_lblInfo = new QLabel(QStringLiteral("选择一个文件即可在右侧预览。"), bottom);
    m_lblInfo->setStyleSheet(QStringLiteral("color: #2B241A;"));
    botLay->addWidget(m_lblInfo, 1);
    root->addWidget(bottom);

    connect(btnExplorer, &QPushButton::clicked, this, [this]() { tryExplorer(); });
    connect(btnRefresh, &QPushButton::clicked, this, [this]() { loadFiles(); });
    connect(btnCopy, &QPushButton::clicked, this, [this]() {
        QString p = selectedPath();
        QString text = p.isEmpty() ? m_dir : p;
        QApplication::clipboard()->setText(text);
        m_lblInfo->setText(QStringLiteral("已复制路径：") + text);
    });
    connect(btnClose, &QPushButton::clicked, this, [this]() { close(); });
    connect(m_list, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem*, QTreeWidgetItem*) { updatePreview(); });

    loadFiles();
}

void OutputBrowser::loadFiles()
{
    m_list->clear();
    QDir d(m_dir);
    if (!d.exists()) d.mkpath(QStringLiteral("."));
    QFileInfoList files = d.entryInfoList(QDir::Files | QDir::NoDotAndDotDot | QDir::Hidden);
    std::sort(files.begin(), files.end(), [](const QFileInfo& a, const QFileInfo& b) {
        return a.lastModified() > b.lastModified();
    });
    for (const QFileInfo& fi : files)
    {
        if (fi.fileName().startsWith(QStringLiteral("~$"))) continue;
        QTreeWidgetItem* it = new QTreeWidgetItem(m_list);
        it->setText(0, fi.fileName());
        it->setText(1, fi.lastModified().toString(QStringLiteral("yyyy-MM-dd HH:mm")));
        it->setText(2, formatSize(fi.size()));
        it->setData(0, Qt::UserRole, fi.absoluteFilePath());
        it->setToolTip(0, fi.absoluteFilePath());
    }
    m_lblPath->setText(m_dir);
    if (m_list->topLevelItemCount() > 0)
    {
        m_list->setCurrentItem(m_list->topLevelItem(0));
        updatePreview();
    }
    else
    {
        m_preview->clearImage();
        m_lblInfo->setText(QStringLiteral("该文件夹目前没有文件。"));
    }
}

QString OutputBrowser::selectedPath() const
{
    QTreeWidgetItem* it = m_list->currentItem();
    if (!it) return QString();
    return it->data(0, Qt::UserRole).toString();
}

void OutputBrowser::updatePreview()
{
    QString path = selectedPath();
    if (path.isEmpty() || !QFile::exists(path)) { m_preview->clearImage(); return; }
    QImage img(path);
    if (img.isNull())
    {
        m_preview->clearImage();
        m_lblInfo->setText(QStringLiteral("无法预览该文件：") + QFileInfo(path).fileName());
        return;
    }
    m_preview->setImage(img);
    m_lblInfo->setText(QStringLiteral("%1    %2×%3    %4")
                           .arg(QFileInfo(path).fileName())
                           .arg(img.width())
                           .arg(img.height())
                           .arg(formatSize(QFileInfo(path).size())));
}

void OutputBrowser::tryExplorer()
{
    bool ok = QDesktopServices::openUrl(QUrl::fromLocalFile(m_dir));
    if (ok)
        m_lblInfo->setText(QStringLiteral("已尝试用系统资源管理器打开；若系统限制未能打开，可直接在此窗口查看与预览。"));
    else
        m_lblInfo->setText(QStringLiteral("无法调用系统资源管理器（可能被系统策略限制），可直接在此窗口预览。"));
}
