// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QPointer>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;
class PtlandSyncTask;

class PtlandHomeWidget : public QWidget {
    Q_OBJECT

   public:
    explicit PtlandHomeWidget(QWidget* parent = nullptr);
    ~PtlandHomeWidget() override = default;

    void refreshAccounts();
    void refreshInstanceInfo();
    void checkUpdatesInBackground();

   private slots:
    void onPlayClicked();
    void onCheckUpdatesClicked();
    void onAddOfflineClicked();
    void onAddMicrosoftClicked();
    void onSkinClicked();
    void onAccountChanged(int index);
    void onSettingsClicked();
    void onOpenFolderClicked();

   private:
    void startSync(bool launchAfter, bool checkOnly);
    void setBusy(bool busy);
    void launchPtlandInstance(const QString& serverAddress);

    QLabel* m_titleLabel = nullptr;
    QLabel* m_subtitleLabel = nullptr;
    QLabel* m_versionLabel = nullptr;
    QLabel* m_serverLabel = nullptr;

    QComboBox* m_accountCombo = nullptr;
    QPushButton* m_addOfflineBtn = nullptr;
    QPushButton* m_addMsaBtn = nullptr;
    QPushButton* m_skinBtn = nullptr;

    QCheckBox* m_autoConnectCheck = nullptr;
    QPushButton* m_playBtn = nullptr;
    QProgressBar* m_progressBar = nullptr;
    QLabel* m_statusLabel = nullptr;

    QPushButton* m_checkUpdatesBtn = nullptr;
    QPushButton* m_settingsBtn = nullptr;
    QPushButton* m_openFolderBtn = nullptr;

    QPointer<PtlandSyncTask> m_syncTask;
    QString m_knownServerAddress;
};
