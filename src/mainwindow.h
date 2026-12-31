#pragma once
#include <QMainWindow>
#include <QStringList>
#include <QMap>
#include <QHash>
#include <QVector>
#include <QSize>
#include "config.h"
#include "reportdata.h"
#include "lineup.h"

class QLineEdit;
class QComboBox;
class QSpinBox;
class QDoubleSpinBox;
class QCheckBox;
class QPushButton;
class QLabel;
class QTabWidget;
class QTimer;
class QRadioButton;
class QDialog;
class PreviewWidget;
class SampleWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    void closeEvent(QCloseEvent* e) override;

private:
    // ---------- 初始化 / 布局 ----------
    void ensureDefaults();
    QString firstExisting(const QStringList& names) const;
    QString firstExistingUp(const QStringList& names, bool wantDir) const;
    QString findDaily() const;
    static QString deriveDate(const QString& stem);
    static QString dateTag(const QString& date);
    static QString fileDateTag(const QString& path);
    static QSize imageSize(const QString& path);
    RegionCfg scaledDefault(const QString& key) const;
    void buildUi();
    QWidget* buildContentPage();
    QWidget* buildFactionPage();
    QWidget* buildStylePage();
    QWidget* buildGridPage();
    QWidget* buildLogoPage();
    QWidget* buildRegionPage();
    QWidget* buildLineupPage();
    QWidget* buildLineupAdvancedPage();
    void buildSettingsDialog();
    void openAppearanceSettings(int tabIndex = 0);
    QWidget* wrapPage(QWidget* inner);
    void loadCfgToUi();
    void loadLogoIndivUi();
    void loadStyleToUi();
    void updateSample();
    void loadGeoToUi();
    void loadGridToUi();
    void loadLineupUi();
    void loadLineupPhotoUi();
    void refreshLineupPhotoCombo();
    void attachEvents();

    // ---------- 定时器 / 保存 ----------
    void schedulePreview();
    void schedulePreviewForce();
    void scheduleSave();
    void saveCfgNow();
    void updateZoomLabel();
    void setStatus(const QString& s);
    void onContentChanged();

    // ---------- 样式 / 网格 / logo / 区域 ----------
    void applyStyleFromUi();
    void pickColor(bool stroke);
    void resetCurrentStyle();
    void resetAllStyles();
    void applyGridFromUi();
    void pickGridColor(int which);
    void resetGrid();
    void applyGeoFromUi();
    void resetCurrentGeo();
    void onRegionSelected(const QRectF& rect);
    void applyLineupPhotoFromUi();
    void onLineupPhotoSelected(int index);
    void onLineupPhotoChanged(int index, double x, double y, double scale,
                              double cropX, double cropY, double cropW, double cropH);
    void onLineupLogoSelected(int index);
    void onLineupLogoChanged(int index, double x, double y, double scale);
    void resetSelectedPhoto();
    void resetSelectedLogo();
    void clearSelectedCrop();
    void resetAllPhotos();
    void onManualLineupIdsChanged();
    void importLineupIdsFromXlsx();
    void clearManualLineupIds();

    // ---------- 文件 / 输出 ----------
    void browseFile(QLineEdit* edit, const QString& title, const QString& filter);
    void browseFolder(QLineEdit* edit, const QString& title);
    void openOutDir(bool personal);
    void openPathSettings();
    void writeLineupTemplate(const QString& path);

    // ---------- 数据 / 预览 / 生成 ----------
    QVector<Player> getPlayers();
    QVector<FactionGroup> getGroups();
    QHash<QString, RosterEntry> getRoster();
    void buildLineupData(QString& line1, QString& line2, QVector<LineupPhoto>& photos,
                         QVector<QImage>& logos, QStringList& warnings);
    void layoutLineupLogos(QVector<LineupPhoto>& photos, const QVector<QImage>& logos) const;
    QString lineupOutputDir() const;
    void openLineupOutDir();
    void composeLines(QString& line1, QString& line2, QString& fline) const;
    void updateLineupMetaUi();
    void updateFactionInfoUi();
    void updatePreviewModeLabel();
    void syncPreviewModeFromTab(int tabIndex);
    void updatePreviewNow();
    void assignPreview(const QImage& img);
    void generate();
    void generateFaction();
    void generateLineup();

    // ---------- 成员 ----------
    QString m_appDir, m_cfgPath, m_logoDir;
    Config m_cfg;
    bool m_loading = true;
    bool m_suppressStyle = false, m_suppressLogo = false, m_suppressRegion = false, m_suppressGrid = false;
    QTimer* m_previewTimer = nullptr;
    QTimer* m_saveTimer = nullptr;

    QTabWidget* m_tabs = nullptr;
    QDialog* m_settingsDialog = nullptr;
    QTabWidget* m_settingsTabs = nullptr;
    PreviewWidget* m_preview = nullptr;
    QLabel* m_lblStatus = nullptr;
    QLabel* m_lblZoom = nullptr;
    QLabel* m_lblPreviewMode = nullptr;

    // 预览工具条
    QRadioButton* m_rbPersonal = nullptr;
    QRadioButton* m_rbFaction = nullptr;
    QRadioButton* m_rbLineup = nullptr;
    QCheckBox* m_chkAutoRefresh = nullptr;
    QCheckBox* m_chkShowRegions = nullptr;
    QPushButton* m_btnRefresh = nullptr;
    QPushButton* m_btnFit = nullptr;
    QPushButton* m_btnZoomIn = nullptr;
    QPushButton* m_btnZoomOut = nullptr;

    // 内容页
    QLineEdit* m_edDate = nullptr;
    QLineEdit* m_edTime = nullptr;
    QLineEdit* m_edStage = nullptr;
    QLineEdit* m_edRound = nullptr;
    QLineEdit* m_edGroup = nullptr;
    QLineEdit* m_edS1 = nullptr;
    QLineEdit* m_edS2 = nullptr;
    QLineEdit* m_edS3 = nullptr;
    QCheckBox* m_chkDrawMeta = nullptr;
    QCheckBox* m_chkMakeFaction = nullptr;
    QLabel* m_lblFactionTitle = nullptr;

    // 样式页
    QComboBox* m_cbRegion = nullptr;
    QComboBox* m_cbFont = nullptr;
    QSpinBox* m_spSize = nullptr;
    QSpinBox* m_spStrokeW = nullptr;
    QCheckBox* m_chkBold = nullptr;
    QCheckBox* m_chkItalic = nullptr;
    QCheckBox* m_chkUnderline = nullptr;
    QPushButton* m_btnColor = nullptr;
    QPushButton* m_btnStrokeColor = nullptr;
    SampleWidget* m_sample = nullptr;
    QStringList m_styleKeys, m_styleLabels;

    // 网格页
    QCheckBox* m_chkGridShow = nullptr;
    QPushButton* m_btnGridInnerColor = nullptr;
    QPushButton* m_btnGridOuterColor = nullptr;
    QPushButton* m_btnGridExtraColor = nullptr;
    QPushButton* m_btnGridHeaderSepColor = nullptr;
    QPushButton* m_btnGridHeaderBg = nullptr;
    QDoubleSpinBox* m_spGridInnerW = nullptr;
    QDoubleSpinBox* m_spGridOuterW = nullptr;
    QDoubleSpinBox* m_spGridExtraW = nullptr;
    QDoubleSpinBox* m_spGridHeaderSepW = nullptr;
    QComboBox* m_cbGridInnerStyle = nullptr;
    QComboBox* m_cbGridOuterStyle = nullptr;
    QComboBox* m_cbGridExtraStyle = nullptr;
    QComboBox* m_cbGridHeaderSepStyle = nullptr;
    QCheckBox* m_chkGridInnerBold = nullptr;
    QCheckBox* m_chkGridOuterBold = nullptr;
    QCheckBox* m_chkGridExtraBold = nullptr;
    QCheckBox* m_chkGridHeaderSepBold = nullptr;

    // Logo/输出页
    QSpinBox* m_spLogoGlobal = nullptr;
    QSpinBox* m_spLogoIndiv = nullptr;
    QComboBox* m_cbLogoFaction = nullptr;
    QCheckBox* m_chkLogoIndiv = nullptr;
    QPushButton* m_btnLogoReset = nullptr;

    // 区域页
    QComboBox* m_cbRegions = nullptr;
    QSpinBox* m_spRX = nullptr;
    QSpinBox* m_spRY = nullptr;
    QSpinBox* m_spRW = nullptr;
    QSpinBox* m_spRH = nullptr;
    QCheckBox* m_chkRegionMode = nullptr;
    QPushButton* m_btnRegionApply = nullptr;
    QPushButton* m_btnRegionReset = nullptr;
    QStringList m_geoKeys, m_geoLabels;

    // 出战表页
    QComboBox* m_cbLpBase = nullptr;
    QComboBox* m_cbLpPhoto = nullptr;
    QCheckBox* m_chkLpMakeFeed = nullptr;
    QCheckBox* m_chkLpCropMode = nullptr;
    QCheckBox* m_chkLpAutoFace = nullptr;
    QCheckBox* m_chkLpAutoHeight = nullptr;
    QCheckBox* m_chkLpAutoCenter = nullptr;
    QCheckBox* m_chkLpAutoLogo = nullptr;
    QCheckBox* m_chkLpCustomMeta = nullptr;
    QCheckBox* m_chkLpUseManualIds = nullptr;
    QVector<QLineEdit*> m_edLpIds;
    QLineEdit* m_edLpMeta1 = nullptr;
    QLineEdit* m_edLpMeta2 = nullptr;
    QSpinBox* m_spLpX = nullptr;
    QSpinBox* m_spLpY = nullptr;
    QSpinBox* m_spLpScale = nullptr;
    QPushButton* m_btnLpReset = nullptr;
    QPushButton* m_btnLpLogoReset = nullptr;
    QPushButton* m_btnLpClearCrop = nullptr;
    QPushButton* m_btnLpResetAll = nullptr;
    QPushButton* m_btnLpGen = nullptr;
    QPushButton* m_btnLpOpen = nullptr;
    QLabel* m_lblLpInfo = nullptr;
    bool m_suppressLineup = false;
    int m_lineupSelected = -1;
    QVector<LineupPhoto> m_lineupPhotos;
    QVector<QImage> m_lineupLogos;
    QString m_lineupNumBase;
    QImage m_lineupNumOverlay;

    // 数据缓存
    QString m_kPlayers, m_kGroups, m_kRoster;
    QVector<Player> m_cPlayers;
    QVector<FactionGroup> m_cGroups;
    QHash<QString, RosterEntry> m_cRoster;
    bool m_hasPlayers = false, m_hasGroups = false, m_hasRoster = false;

    QStringList m_sampleTexts;
};
