#include <QApplication>
#include <QStyleFactory>
#include <QPalette>
#include <QFont>
#include <QIcon>
#include <QFile>
#include <QDir>
#include <QMessageBox>
#include <QTextStream>
#include <QStringConverter>
#include <QTranslator>
#include <QLibraryInfo>
#include "mainwindow.h"
#include "ui.h"
#include "version.h"

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral(ZB_APP_NAME));
    QCoreApplication::setApplicationVersion(QStringLiteral(ZB_APP_VERSION));
    QCoreApplication::setOrganizationName(QStringLiteral("Zhanbao"));
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QFont f(QStringLiteral("Microsoft YaHei UI"));
    f.setPointSizeF(9.5);
    app.setFont(f);

    QPalette pal = app.palette();
    pal.setColor(QPalette::Window, Ui::BG);
    pal.setColor(QPalette::WindowText, Ui::TEXT);
    pal.setColor(QPalette::Base, QColor(Qt::white));
    pal.setColor(QPalette::AlternateBase, Ui::CARD);
    pal.setColor(QPalette::Text, Ui::TEXT);
    pal.setColor(QPalette::Button, Ui::SOFT);
    pal.setColor(QPalette::ButtonText, Ui::TEXT);
    pal.setColor(QPalette::Highlight, Ui::ACCENT);
    pal.setColor(QPalette::HighlightedText, QColor(Qt::white));
    pal.setColor(QPalette::ToolTipBase, Ui::CARD);
    pal.setColor(QPalette::ToolTipText, Ui::TEXT);
    pal.setColor(QPalette::PlaceholderText, Ui::MUTED);
    pal.setColor(QPalette::Mid, Ui::BORDER);
    pal.setColor(QPalette::Dark, Ui::BORDER);
    pal.setColor(QPalette::Light, QColor(Qt::white));
    app.setPalette(pal);
    app.setStyleSheet(Ui::styleSheet());

    const QString appDir = QCoreApplication::applicationDirPath();
    app.setWindowIcon(QIcon(QDir(appDir).filePath(QStringLiteral("图标.ico"))));

    // 让 Qt 自带的标准对话框/按钮（颜色、消息框等）也显示中文
    QTranslator qtTranslator;
    bool transLoaded = qtTranslator.load(QStringLiteral("qtbase_zh_CN"), QDir(appDir).filePath(QStringLiteral("translations")));
    if (!transLoaded)
        transLoaded = qtTranslator.load(QStringLiteral("qtbase_zh_CN"), QLibraryInfo::path(QLibraryInfo::TranslationsPath));
    if (transLoaded) app.installTranslator(&qtTranslator);

    try
    {
        MainWindow w;
        w.showMaximized();
        return app.exec();
    }
    catch (const std::exception& e)
    {
        const QString msg = QString::fromLocal8Bit(e.what());
        QFile log(QDir(appDir).filePath(QStringLiteral("界面错误日志.txt")));
        if (log.open(QIODevice::WriteOnly | QIODevice::Text))
        {
            QTextStream ts(&log);
            ts.setEncoding(QStringConverter::Utf8);
            ts << msg << "\n";
        }
        QMessageBox::critical(nullptr, QStringLiteral(ZB_APP_NAME) + QStringLiteral(" ") + QStringLiteral(ZB_APP_VERSION_TAG),
                              QStringLiteral("程序出错：") + msg);
        return 1;
    }
}
