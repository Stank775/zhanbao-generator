#pragma once
#include <QDialog>
#include <QImage>

class QLabel;
class QTreeWidget;
class QWidget;

// 仅画出图片的小部件（等比例缩放、居中）
class ImagePreview : public QWidget
{
public:
    explicit ImagePreview(QWidget* parent = nullptr);
    void setImage(const QImage& img);
    void clearImage();
protected:
    void paintEvent(QPaintEvent* e) override;
private:
    QImage m_image;
};

// 程序内置的「输出文件夹」窗口：文件列表 + 图片预览 + 复制路径 + 可选的外部打开。
// 不依赖系统资源管理器，避免本机环境下打开外部资源管理器报错的问题。
class OutputBrowser : public QDialog
{
    Q_OBJECT
public:
    explicit OutputBrowser(const QString& dir, QWidget* parent = nullptr);

private:
    void loadFiles();
    void updatePreview();
    QString selectedPath() const;
    void tryExplorer();

    QString m_dir;
    QLabel* m_lblPath = nullptr;
    QLabel* m_lblInfo = nullptr;
    QTreeWidget* m_list = nullptr;
    ImagePreview* m_preview = nullptr;
};
