#include "settingswidget.h"
#include "changedform.h"
#include "uqtheme.h"

#include "xzramcli.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {
constexpr auto kSettingsOrg = "XZram";
constexpr auto kSettingsApp = "xzram-qt";
constexpr auto kKeyRefreshMs = "refreshIntervalMs";
constexpr auto kKeyConfirmApply = "confirmBeforeApply";
constexpr auto kKeyLinkedOptimize = "linkedOptimize";
constexpr auto kKeyPruneKeep = "pruneKeepDefault";

// What each preference starts as.
constexpr int kDefaultRefreshMs = 5000;
constexpr bool kDefaultConfirmApply = true;
constexpr bool kDefaultLinkedOptimize = true;
constexpr int kDefaultPruneKeep = 50;
} // namespace

SettingsWidget::SettingsWidget(QWidget *parent) : QWidget(parent) {
    auto *layout = new QVBoxLayout(this);

    auto *intro = new QLabel(
        tr("Preferences for the XZram GUI. Native reads and changes use the xzram CLI; "
           "xzramd is optional for other clients."),
        this);
    intro->setWordWrap(true);
    UqTheme::setRole(intro, "muted");
    layout->addWidget(intro);

    auto *prefs = m_prefs = new ChangedForm(tr("Preferences"), this);
    // The default of a check box, as its own text says it.
    const auto onOff = [](bool on) { return on ? tr("On") : tr("Off"); };

    m_intervalCombo = new QComboBox(prefs);
    m_intervalCombo->addItem(tr("Off"), 0);
    m_intervalCombo->addItem(tr("2 seconds"), 2000);
    m_intervalCombo->addItem(tr("5 seconds"), 5000);
    m_intervalCombo->addItem(tr("10 seconds"), 10000);
    prefs->addSetting(
        tr("Auto-refresh"), m_intervalCombo,
        [this] { return refreshIntervalMs() != kDefaultRefreshMs; },
        m_intervalCombo->itemText(m_intervalCombo->findData(kDefaultRefreshMs)),
        [this] { m_intervalCombo->setCurrentIndex(m_intervalCombo->findData(kDefaultRefreshMs)); });

    m_confirmApplyCheck = new QCheckBox(tr("Ask before applying pending changes"), prefs);
    prefs->addSetting(
        tr("Safety"), m_confirmApplyCheck,
        [this] { return confirmBeforeApply() != kDefaultConfirmApply; }, onOff(kDefaultConfirmApply),
        [this] { m_confirmApplyCheck->setChecked(kDefaultConfirmApply); });

    m_linkedOptimizeCheck =
        new QCheckBox(tr("Keep linked settings optimized (adjust related fields while editing)"),
                      prefs);
    m_linkedOptimizeCheck->setToolTip(
        tr("When enabled, editing ZRAM, sysctl, or swapfile fields updates related "
           "recommended settings. Invalid values are replaced with safe recommendations."));
    prefs->addSetting(
        tr("Linked optimize"), m_linkedOptimizeCheck,
        [this] { return linkedOptimize() != kDefaultLinkedOptimize; }, onOff(kDefaultLinkedOptimize),
        [this] { m_linkedOptimizeCheck->setChecked(kDefaultLinkedOptimize); });

    m_pruneKeepSpin = new QSpinBox(prefs);
    m_pruneKeepSpin->setRange(1, 1000);
    m_pruneKeepSpin->setValue(kDefaultPruneKeep);
    prefs->addSetting(
        tr("Default prune keep"), m_pruneKeepSpin,
        [this] { return pruneKeepDefault() != kDefaultPruneKeep; }, QString::number(kDefaultPruneKeep),
        [this] { m_pruneKeepSpin->setValue(kDefaultPruneKeep); });

    layout->addWidget(prefs);

    auto *status = new QGroupBox(tr("Status"), this);
    auto *statusForm = new QFormLayout(status);
    m_cliPathLabel = new QLabel(status);
    m_cliPathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_cliPathLabel->setWordWrap(true);
    statusForm->addRow(tr("xzram CLI"), m_cliPathLabel);

    m_daemonStatusLabel = new QLabel(tr("checking…"), status);
    statusForm->addRow(tr("xzramd"), m_daemonStatusLabel);

    m_versionLabel = new QLabel(status);
    m_versionLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    statusForm->addRow(tr("Version"), m_versionLabel);
    layout->addWidget(status);
    layout->addStretch();

    loadSettings();
    refreshStatus();

    connect(m_intervalCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &SettingsWidget::onIntervalChanged);
    connect(m_confirmApplyCheck, &QCheckBox::toggled, this, &SettingsWidget::onConfirmToggled);
    connect(m_linkedOptimizeCheck, &QCheckBox::toggled, this,
            &SettingsWidget::onLinkedOptimizeToggled);
    connect(m_pruneKeepSpin, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &SettingsWidget::onPruneKeepChanged);
}

void SettingsWidget::loadSettings() {
    QSettings settings(QString::fromUtf8(kSettingsOrg), QString::fromUtf8(kSettingsApp));
    const int ms = settings.value(QString::fromUtf8(kKeyRefreshMs), kDefaultRefreshMs).toInt();
    int index = m_intervalCombo->findData(ms);
    if (index < 0) {
        index = m_intervalCombo->findData(kDefaultRefreshMs);
    }
    m_intervalCombo->setCurrentIndex(index >= 0 ? index : 2);
    m_confirmApplyCheck->setChecked(
        settings.value(QString::fromUtf8(kKeyConfirmApply), kDefaultConfirmApply).toBool());
    m_linkedOptimizeCheck->setChecked(
        settings.value(QString::fromUtf8(kKeyLinkedOptimize), kDefaultLinkedOptimize).toBool());
    m_pruneKeepSpin->setValue(
        settings.value(QString::fromUtf8(kKeyPruneKeep), kDefaultPruneKeep).toInt());
    m_prefs->refresh();
}

void SettingsWidget::saveSettings() {
    QSettings settings(QString::fromUtf8(kSettingsOrg), QString::fromUtf8(kSettingsApp));
    settings.setValue(QString::fromUtf8(kKeyRefreshMs), refreshIntervalMs());
    settings.setValue(QString::fromUtf8(kKeyConfirmApply), confirmBeforeApply());
    settings.setValue(QString::fromUtf8(kKeyLinkedOptimize), linkedOptimize());
    settings.setValue(QString::fromUtf8(kKeyPruneKeep), pruneKeepDefault());
    m_prefs->refresh();
}

int SettingsWidget::refreshIntervalMs() const {
    return m_intervalCombo->currentData().toInt();
}

bool SettingsWidget::confirmBeforeApply() const {
    return m_confirmApplyCheck->isChecked();
}

bool SettingsWidget::linkedOptimize() const {
    return m_linkedOptimizeCheck->isChecked();
}

int SettingsWidget::pruneKeepDefault() const {
    return m_pruneKeepSpin->value();
}

void SettingsWidget::refreshStatus() {
    m_cliPathLabel->setText(XzramCli::findBinary());
    const QString guiVersion = QApplication::applicationVersion();
    m_versionLabel->setText(guiVersion.isEmpty() ? tr("unknown") : guiVersion);
    m_versionLabel->setToolTip(
        tr("xzram-qt application version (should match the xzram CLI package version)."));
}

void SettingsWidget::setDaemonActive(bool active) {
    m_daemonStatusLabel->setText(active ? tr("running (optional)")
                                        : tr("not running (optional)"));
}

void SettingsWidget::onIntervalChanged(int) {
    saveSettings();
    emit refreshIntervalChanged(refreshIntervalMs());
}

void SettingsWidget::onConfirmToggled(bool /*checked*/) {
    saveSettings();
}

void SettingsWidget::onLinkedOptimizeToggled(bool checked) {
    saveSettings();
    emit linkedOptimizeChanged(checked);
}

void SettingsWidget::onPruneKeepChanged(int value) {
    saveSettings();
    emit pruneKeepDefaultChanged(value);
}
