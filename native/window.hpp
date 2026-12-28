#pragma once
#include "engine.hpp"
#include <QMainWindow>
#include <QLabel>
#include <QComboBox>
#include <QPushButton>
#include <QCheckBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QTimer>
#include <QLineEdit>
#include <QSlider>
#include <QTabWidget>
#include <QJsonObject>
#include <QFile>
#include <QShortcut>
#include <QKeySequenceEdit>
#include "portable_player.hpp"
namespace sw {
class Monitor:public QWidget {
public:
    explicit Monitor(QString title,QWidget* parent=nullptr);
    void updateImage(const Image&,QString status,QColor accent,bool newImage=true);
protected:
    void paintEvent(QPaintEvent*) override;
private:
    QString title_,status_="STOPPED";
    QColor accent_="#4c5664";
    QImage image_;
};
class Window:public QMainWindow {
public:
    explicit Window(int receiver=0);
    ~Window() override;
    void startDemo();
    void startSdi(int program,bool unmute,bool uhd,const QStringList& ports);
    void startMediaDemo(const QString& path,bool uhd,bool play);
    void showPortablePlayer();
    void setDiagnosticsPath(QString path) {diagnosticsPath_=std::move(path);}
    bool savePreview(const QString&);
    bool verifyStableLayout();
protected:
    void closeEvent(QCloseEvent*) override;
private:
    Engine engine_;
    QTimer timer_;
    std::array<Monitor*,6> monitors_{};
    std::array<QPushButton*,4> previewButtons_{};
    std::array<QComboBox*,6> ports_{};
    QComboBox *mode_,*sourceMode_,*dveSource_;
    QPushButton *start_,*stop_,*refresh_,*cut_,*auto_;
    QPushButton *headerStart_,*headerStop_;
    QLabel *sessionBadge_,*shortcutHint_;
    QWidget *videoArea_,*operationPanel_;
    QTabWidget* effectsTabs_;
    QSpinBox* duration_;
    QCheckBox *dveEnabled_,*mute_;
    std::array<QDoubleSpinBox*,11> dveValues_{};
    QLabel *status_,*hardware_;
    QWidget *session_,*dvePanel_;
    QLabel* routingHint_;
    std::vector<Endpoint> devices_;
    bool syncing_=false;
    uint64_t lastMonitorFrames_=0;
    std::chrono::steady_clock::time_point nextControls_{};
    std::chrono::steady_clock::time_point nextDiagnostics_{};
    QString diagnosticsPath_;
    int previousRoutingMode_=-1;
    QLabel* audioStatus_;
    QCheckBox *mediaEnabled_,*mediaLoop_;
    QLineEdit* mediaFile_;
    QPushButton *mediaBrowse_,*mediaPlay_,*mediaPause_,*mediaCue_;
    QSlider* mediaSeek_;
    QLabel* mediaStatus_;
    bool mediaAutoPlay_=false;
    QTabWidget* tabs_;
    QWidget* playerPage_;
    Monitor* playerMonitor_;
    PortablePlayer* portablePlayer_;
    QComboBox* playerMode_;
    void refreshDevices();
    void startSession();
    void update();
    void applyDve();
    void applyKeyFill();
    QWidget* keyFillPanel_;
    QCheckBox *keyFillEnabled_,*keyInvert_,*keyPremultiplied_;
    QComboBox *fillSource_,*keySource_;
    QDoubleSpinBox* keyOpacity_;
    QLabel* keyFillStatus_;
    QPushButton *cgOn_,*cgOff_;
    QLabel* cgOnAir_;
    QComboBox* monitorRate_;
    QPushButton* loadSettings_;
    QLabel *settingsStatus_,*previewFps_;
    QJsonObject captureSettings() const;
    bool applySettings(const QJsonObject&);
    void saveSettings();
    void loadSettings();
    static constexpr int shortcutCount=9;
    using ShortcutKeys=std::array<QKeySequence,shortcutCount>;
    std::array<QShortcut*,shortcutCount> shortcuts_{};
    std::array<QKeySequenceEdit*,shortcutCount> shortcutEditors_{};
    QLabel* shortcutStatus_=nullptr;
    void setupShortcuts(QTabWidget*);
    ShortcutKeys shortcutKeys() const;
    bool validateShortcuts(const ShortcutKeys&,QString&) const;
    bool decodeShortcuts(const QByteArray&,ShortcutKeys&,QString&) const;
    QByteArray encodeShortcuts(const ShortcutKeys&) const;
    void applyShortcuts(const ShortcutKeys&);
    void refreshShortcutAvailability();
    bool verifyShortcuts();
    QCheckBox* logEnabled_;
    QLabel* logStatus_;
    QFile sessionLog_;
    QString logDirectory_,lastLogPath_;
    bool logFailed_=false;
    uint64_t baselineMisses_=0,lastMisses_=0,recentMisses_=0;
    std::array<uint64_t,6> baselineDrops_{},lastDrops_{},recentDrops_{};
    std::chrono::steady_clock::time_point nextCounterSample_{};
    QLabel* diagnosticsSummary_=nullptr;
    void recordLog(QJsonObject report);
};
}
