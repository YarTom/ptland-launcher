// SPDX-License-Identifier: GPL-3.0-only

#include "PtlandHomeWidget.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QImage>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>

#include "Application.h"
#include "BuildConfig.h"
#include "InstanceList.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/auth/AccountList.h"
#include "minecraft/auth/MinecraftAccount.h"
#include "minecraft/launch/MinecraftTarget.h"
#include "ptland/PtlandSyncTask.h"
#include "ui/dialogs/ChooseOfflineNameDialog.h"
#include "ui/dialogs/MSALoginDialog.h"

PtlandHomeWidget::PtlandHomeWidget(QWidget* parent) : QWidget(parent)
{
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(32, 28, 32, 24);
    rootLayout->setSpacing(18);

    // Header card
    auto* headerFrame = new QFrame(this);
    headerFrame->setFrameShape(QFrame::StyledPanel);
    auto* headerLayout = new QVBoxLayout(headerFrame);
    headerLayout->setContentsMargins(20, 18, 20, 18);
    headerLayout->setSpacing(6);

    m_titleLabel = new QLabel(QStringLiteral("Ptland Launcher"), headerFrame);
    QFont titleFont = m_titleLabel->font();
    titleFont.setPointSize(20);
    titleFont.setBold(true);
    m_titleLabel->setFont(titleFont);

    m_subtitleLabel = new QLabel(tr("Официальный лаунчер сервера • Автообновление сборки"), headerFrame);
    m_versionLabel = new QLabel(tr("Версия сборки: не проверена"), headerFrame);
    m_serverLabel = new QLabel(tr("Сервер: ожидание манифеста..."), headerFrame);

    headerLayout->addWidget(m_titleLabel);
    headerLayout->addWidget(m_subtitleLabel);
    headerLayout->addSpacing(4);
    headerLayout->addWidget(m_versionLabel);
    headerLayout->addWidget(m_serverLabel);
    rootLayout->addWidget(headerFrame);

    // Account card
    auto* accountFrame = new QFrame(this);
    accountFrame->setFrameShape(QFrame::StyledPanel);
    auto* accountLayout = new QVBoxLayout(accountFrame);
    accountLayout->setContentsMargins(20, 14, 20, 14);
    accountLayout->setSpacing(10);

    auto* accountTitle = new QLabel(tr("Аккаунт игрока"), accountFrame);
    QFont accFont = accountTitle->font();
    accFont.setBold(true);
    accountTitle->setFont(accFont);
    accountLayout->addWidget(accountTitle);

    auto* accountRow = new QHBoxLayout();
    m_accountCombo = new QComboBox(accountFrame);
    m_accountCombo->setMinimumHeight(34);
    m_addOfflineBtn = new QPushButton(tr("+ Ник (Оффлайн)"), accountFrame);
    m_addOfflineBtn->setMinimumHeight(34);
    m_addMsaBtn = new QPushButton(tr("+ Microsoft"), accountFrame);
    m_addMsaBtn->setMinimumHeight(34);
    m_skinBtn = new QPushButton(tr("Скин"), accountFrame);
    m_skinBtn->setMinimumHeight(34);

    accountRow->addWidget(m_accountCombo, 1);
    accountRow->addWidget(m_addOfflineBtn);
    accountRow->addWidget(m_addMsaBtn);
    accountRow->addWidget(m_skinBtn);
    accountLayout->addLayout(accountRow);
    rootLayout->addWidget(accountFrame);

    rootLayout->addStretch(1);

    // Launch section
    m_autoConnectCheck = new QCheckBox(tr("Сразу подключаться к серверу при запуске"), this);
    m_autoConnectCheck->setChecked(APPLICATION->settings()->get(QStringLiteral("PtlandAutoConnect")).toBool());
    connect(m_autoConnectCheck, &QCheckBox::toggled, this,
            [](bool checked) { APPLICATION->settings()->set(QStringLiteral("PtlandAutoConnect"), checked); });

    m_playBtn = new QPushButton(tr("ИГРАТЬ"), this);
    m_playBtn->setMinimumHeight(54);
    QFont playFont = m_playBtn->font();
    playFont.setPointSize(14);
    playFont.setBold(true);
    m_playBtn->setFont(playFont);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setVisible(false);

    m_statusLabel = new QLabel(tr("Готов к запуску"), this);
    m_statusLabel->setAlignment(Qt::AlignCenter);

    rootLayout->addWidget(m_autoConnectCheck);
    rootLayout->addWidget(m_playBtn);
    rootLayout->addWidget(m_progressBar);
    rootLayout->addWidget(m_statusLabel);

    rootLayout->addStretch(1);

    // Bottom toolbar
    auto* bottomRow = new QHBoxLayout();
    m_checkUpdatesBtn = new QPushButton(tr("Проверить обновления"), this);
    m_settingsBtn = new QPushButton(tr("Настройки"), this);
    m_openFolderBtn = new QPushButton(tr("Папка сборки"), this);

    bottomRow->addWidget(m_checkUpdatesBtn);
    bottomRow->addWidget(m_settingsBtn);
    bottomRow->addWidget(m_openFolderBtn);
    bottomRow->addStretch(1);
    rootLayout->addLayout(bottomRow);

    connect(m_playBtn, &QPushButton::clicked, this, &PtlandHomeWidget::onPlayClicked);
    connect(m_checkUpdatesBtn, &QPushButton::clicked, this, &PtlandHomeWidget::onCheckUpdatesClicked);
    connect(m_addOfflineBtn, &QPushButton::clicked, this, &PtlandHomeWidget::onAddOfflineClicked);
    connect(m_addMsaBtn, &QPushButton::clicked, this, &PtlandHomeWidget::onAddMicrosoftClicked);
    connect(m_skinBtn, &QPushButton::clicked, this, &PtlandHomeWidget::onSkinClicked);
    connect(m_accountCombo, &QComboBox::currentIndexChanged, this, &PtlandHomeWidget::onAccountChanged);
    connect(m_settingsBtn, &QPushButton::clicked, this, &PtlandHomeWidget::onSettingsClicked);
    connect(m_openFolderBtn, &QPushButton::clicked, this, &PtlandHomeWidget::onOpenFolderClicked);

    connect(APPLICATION->accounts(), &AccountList::listChanged, this, &PtlandHomeWidget::refreshAccounts);
    connect(APPLICATION->accounts(), &AccountList::defaultAccountChanged, this, &PtlandHomeWidget::refreshAccounts);

    refreshAccounts();
    refreshInstanceInfo();
}

void PtlandHomeWidget::refreshAccounts()
{
    m_accountCombo->blockSignals(true);
    m_accountCombo->clear();

    auto* accounts = APPLICATION->accounts();
    const auto defaultAcc = accounts->defaultAccount();
    int selectedIndex = -1;

    for (int i = 0; i < accounts->count(); ++i) {
        const auto acc = accounts->at(i);
        const QString typeTag = acc->accountType() == AccountType::Offline ? tr("Оффлайн") : QStringLiteral("Microsoft");
        const QString label = QStringLiteral("%1 (%2)").arg(acc->profileName(), typeTag);
        m_accountCombo->addItem(label, acc->internalId());
        if (defaultAcc && acc->internalId() == defaultAcc->internalId()) {
            selectedIndex = i;
        }
    }

    if (accounts->count() == 0) {
        m_accountCombo->addItem(tr("Нет аккаунта — нажмите «+ Ник» или «+ Microsoft»"));
    } else if (selectedIndex >= 0) {
        m_accountCombo->setCurrentIndex(selectedIndex);
    }

    m_accountCombo->blockSignals(false);
}

void PtlandHomeWidget::refreshInstanceInfo()
{
    auto* inst = APPLICATION->instances()->getInstanceById(PtlandSyncTask::instanceId());
    if (!inst) {
        m_versionLabel->setText(tr("Версия сборки: ещё не установлена"));
        m_openFolderBtn->setEnabled(false);
        return;
    }

    m_openFolderBtn->setEnabled(true);
    const QString installedVer = PtlandSyncTask::readInstalledVersion(inst);
    if (!installedVer.isEmpty()) {
        m_versionLabel->setText(tr("Установленная версия: %1").arg(installedVer));
    } else {
        m_versionLabel->setText(tr("Сборка установлена (версия не зафиксирована)"));
    }

    const QString savedAddr = PtlandSyncTask::readSavedServerAddress(inst);
    if (!savedAddr.isEmpty()) {
        m_knownServerAddress = savedAddr;
        m_serverLabel->setText(tr("Сервер: %1").arg(savedAddr));
    }
}

void PtlandHomeWidget::checkUpdatesInBackground()
{
    startSync(false, true);
}

void PtlandHomeWidget::onAccountChanged(int index)
{
    if (index < 0) {
        return;
    }
    const QString internalId = m_accountCombo->itemData(index).toString();
    if (internalId.isEmpty()) {
        return;
    }
    auto* accounts = APPLICATION->accounts();
    for (int i = 0; i < accounts->count(); ++i) {
        if (accounts->at(i)->internalId() == internalId) {
            accounts->setDefaultAccount(accounts->at(i));
            break;
        }
    }
}

void PtlandHomeWidget::onAddOfflineClicked()
{
    ChooseOfflineNameDialog dialog(tr("Введите желаемый игровой ник для входа на сервер:"), this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    if (const auto account = MinecraftAccount::createOffline(dialog.getUsername())) {
        account->login()->start();
        auto* accounts = APPLICATION->accounts();
        accounts->addAccount(account);
        accounts->setDefaultAccount(account);
        refreshAccounts();
    }
}

void PtlandHomeWidget::onAddMicrosoftClicked()
{
    if (const auto account = MSALoginDialog::newAccount(this)) {
        auto* accounts = APPLICATION->accounts();
        accounts->addAccount(account);
        accounts->setDefaultAccount(account);
        refreshAccounts();
    }
}

void PtlandHomeWidget::onPlayClicked()
{
    if (!APPLICATION->accounts()->anyAccountIsValid()) {
        onAddOfflineClicked();
        if (!APPLICATION->accounts()->anyAccountIsValid()) {
            return;
        }
    }
    startSync(true, false);
}

void PtlandHomeWidget::onCheckUpdatesClicked()
{
    startSync(false, false);
}

void PtlandHomeWidget::startSync(bool launchAfter, bool checkOnly)
{
    if (m_syncTask && m_syncTask->isRunning()) {
        return;
    }

    QString manifestUrl = APPLICATION->settings()->get(QStringLiteral("PtlandManifestUrl")).toString().trimmed();
    if (manifestUrl.isEmpty()) {
        manifestUrl = BuildConfig.PTLAND_MANIFEST_URL;
    }

    setBusy(!checkOnly);
    if (!checkOnly) {
        m_progressBar->setVisible(true);
        m_progressBar->setValue(0);
    }

    auto* task = new PtlandSyncTask(manifestUrl, checkOnly, this);
    m_syncTask = task;

    connect(task, &Task::status, this, [this](const QString& status) { m_statusLabel->setText(status); });
    connect(task, &Task::progress, this, [this](qint64 current, qint64 total) {
        if (total > 0) {
            m_progressBar->setRange(0, 100);
            m_progressBar->setValue(static_cast<int>((current * 100) / total));
        } else {
            m_progressBar->setRange(0, 0);
        }
    });

    connect(task, &Task::succeeded, this, [this, task, launchAfter, checkOnly]() {
        setBusy(false);
        m_progressBar->setVisible(false);

        const auto& manifest = task->manifest();
        m_knownServerAddress = manifest.serverAddress;
        if (!manifest.serverAddress.isEmpty()) {
            m_serverLabel->setText(tr("Сервер: %1").arg(manifest.serverAddress));
        }
        m_subtitleLabel->setText(tr("Minecraft %1 • NeoForge %2").arg(manifest.minecraftVersion, manifest.modLoaderVersion));

        refreshInstanceInfo();

        if (checkOnly) {
            if (task->updateAvailable()) {
                m_statusLabel->setText(tr("Доступно обновление (%1, файлов: %2). Нажмите «ИГРАТЬ» для установки.")
                                           .arg(manifest.version)
                                           .arg(task->filesToDownloadCount()));
            } else {
                m_statusLabel->setText(tr("Сборка актуальна (%1)").arg(manifest.version));
            }
        } else {
            m_statusLabel->setText(tr("Сборка готова (%1)").arg(manifest.version));
            if (launchAfter) {
                launchPtlandInstance(manifest.serverAddress);
            }
        }
        task->deleteLater();
    });

    connect(task, &Task::failed, this, [this, task, launchAfter, checkOnly](const QString& reason) {
        setBusy(false);
        m_progressBar->setVisible(false);

        if (checkOnly) {
            m_statusLabel->setText(tr("Не удалось проверить обновления (проверьте интернет/сервер)"));
            task->deleteLater();
            return;
        }

        m_statusLabel->setText(tr("Ошибка обновления: %1").arg(reason));
        auto* existingInst = APPLICATION->instances()->getInstanceById(PtlandSyncTask::instanceId());
        if (launchAfter && existingInst) {
            const auto reply = QMessageBox::question(
                this, tr("Ошибка обновления"),
                tr("Не удалось обновить сборку:\n%1\n\nЗапустить уже установленную версию?").arg(reason),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
            if (reply == QMessageBox::Yes) {
                launchPtlandInstance(m_knownServerAddress);
            }
        } else {
            QMessageBox::warning(this, tr("Ошибка"), reason);
        }
        task->deleteLater();
    });

    task->start();
}

void PtlandHomeWidget::launchPtlandInstance(const QString& serverAddress)
{
    auto* inst = APPLICATION->instances()->getInstanceById(PtlandSyncTask::instanceId());
    if (!inst) {
        QMessageBox::warning(this, tr("Ошибка"), tr("Инстанс PTLand не найден."));
        return;
    }

    MinecraftTarget::Ptr target;
    if (m_autoConnectCheck->isChecked() && !serverAddress.trimmed().isEmpty()) {
        target = std::make_shared<MinecraftTarget>(MinecraftTarget::parse(serverAddress.trimmed(), false));
    }

    const auto account = APPLICATION->accounts()->defaultAccount();
    APPLICATION->launch(inst, LaunchMode::Normal, target, account);
}

void PtlandHomeWidget::setBusy(bool busy)
{
    m_playBtn->setEnabled(!busy);
    m_checkUpdatesBtn->setEnabled(!busy);
    m_accountCombo->setEnabled(!busy);
    m_addOfflineBtn->setEnabled(!busy);
    m_addMsaBtn->setEnabled(!busy);
    m_skinBtn->setEnabled(!busy);
}

void PtlandHomeWidget::onSkinClicked()
{
    const auto account = APPLICATION->accounts()->defaultAccount();
    if (!account || account->profileName().isEmpty()) {
        QMessageBox::information(this, tr("Скин"), tr("Сначала выберите или добавьте аккаунт."));
        return;
    }

    const QString username = account->profileName();
    QString manifestUrl = APPLICATION->settings()->get(QStringLiteral("PtlandManifestUrl")).toString().trimmed();
    if (manifestUrl.isEmpty()) {
        manifestUrl = BuildConfig.PTLAND_MANIFEST_URL;
    }

    QUrl skinBaseUrl(manifestUrl);
    skinBaseUrl.setPath(QStringLiteral("/skins/"));
    skinBaseUrl.setQuery(QString());
    skinBaseUrl.setFragment(QString());

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Скин игрока: %1").arg(username));
    dlg.setMinimumWidth(380);

    auto* layout = new QVBoxLayout(&dlg);
    layout->setSpacing(12);

    auto* previewLabel = new QLabel(tr("Нет превью"), &dlg);
    previewLabel->setFixedSize(96, 96);
    previewLabel->setAlignment(Qt::AlignCenter);
    previewLabel->setFrameShape(QFrame::StyledPanel);
    layout->addWidget(previewLabel, 0, Qt::AlignHCenter);

    auto* statusLbl = new QLabel(tr("Загрузка текущего скина..."), &dlg);
    statusLbl->setAlignment(Qt::AlignCenter);
    layout->addWidget(statusLbl);

    auto* form = new QFormLayout();
    auto* modelCombo = new QComboBox(&dlg);
    modelCombo->addItem(tr("Классический (Steve)"), QStringLiteral("default"));
    modelCombo->addItem(tr("Тонкий (Alex)"), QStringLiteral("slim"));
    form->addRow(tr("Модель рук:"), modelCombo);
    layout->addLayout(form);

    QByteArray selectedPngData;
    auto updatePreview = [previewLabel](const QByteArray& pngBytes) {
        QImage img;
        if (!img.loadFromData(pngBytes, "PNG")) {
            return false;
        }
        if (img.width() >= 16 && img.height() >= 16) {
            QImage face = img.copy(8, 8, 8, 8);
            previewLabel->setPixmap(QPixmap::fromImage(face.scaled(96, 96, Qt::KeepAspectRatio, Qt::FastTransformation)));
        }
        return true;
    };

    // Fetch existing skin from server if present
    {
        QUrl profileUrl = skinBaseUrl;
        profileUrl.setPath(QStringLiteral("/skins/%1.json").arg(username));
        auto* reply = APPLICATION->network()->get(QNetworkRequest(profileUrl));
        connect(reply, &QNetworkReply::finished, &dlg, [reply, &dlg, skinBaseUrl, statusLbl, modelCombo, updatePreview]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                statusLbl->setText(tr("Кастомный скин на сервере не установлен"));
                return;
            }
            const auto doc = QJsonDocument::fromJson(reply->readAll());
            const auto skinsObj = doc.object().value(QStringLiteral("skins")).toObject();
            QString texHash = skinsObj.value(QStringLiteral("slim")).toString();
            if (!texHash.isEmpty()) {
                modelCombo->setCurrentIndex(1);
            } else {
                texHash = skinsObj.value(QStringLiteral("default")).toString();
                modelCombo->setCurrentIndex(0);
            }
            if (texHash.isEmpty()) {
                statusLbl->setText(tr("Кастомный скин не найден"));
                return;
            }
            QUrl texUrl = skinBaseUrl;
            texUrl.setPath(QStringLiteral("/skins/textures/%1").arg(texHash));
            auto* texReply = APPLICATION->network()->get(QNetworkRequest(texUrl));
            connect(texReply, &QNetworkReply::finished, &dlg, [texReply, statusLbl, updatePreview]() {
                texReply->deleteLater();
                if (texReply->error() == QNetworkReply::NoError && updatePreview(texReply->readAll())) {
                    statusLbl->setText(tr("Текущий скин на сервере"));
                }
            });
        });
    }

    auto* btnRow = new QHBoxLayout();
    auto* chooseBtn = new QPushButton(tr("Выбрать PNG..."), &dlg);
    auto* uploadBtn = new QPushButton(tr("Загрузить на сервер"), &dlg);
    auto* resetBtn = new QPushButton(tr("Сбросить"), &dlg);
    uploadBtn->setEnabled(false);

    btnRow->addWidget(chooseBtn);
    btnRow->addWidget(uploadBtn);
    btnRow->addWidget(resetBtn);
    layout->addLayout(btnRow);

    connect(chooseBtn, &QPushButton::clicked, &dlg, [&dlg, &selectedPngData, uploadBtn, statusLbl, updatePreview]() {
        const QString filePath = QFileDialog::getOpenFileName(&dlg, tr("Выберите PNG-файл скина"), QString(), tr("PNG Images (*.png)"));
        if (filePath.isEmpty()) {
            return;
        }
        QFile f(filePath);
        if (!f.open(QIODevice::ReadOnly)) {
            QMessageBox::warning(&dlg, tr("Ошибка"), tr("Не удалось открыть файл."));
            return;
        }
        const QByteArray data = f.readAll();
        if (data.isEmpty() || data.size() > 256 * 1024) {
            QMessageBox::warning(&dlg, tr("Ошибка"), tr("Файл скина должен быть не больше 256 КБ."));
            return;
        }
        if (!updatePreview(data)) {
            QMessageBox::warning(&dlg, tr("Ошибка"), tr("Файл не является корректным PNG-изображением."));
            return;
        }
        selectedPngData = data;
        uploadBtn->setEnabled(true);
        statusLbl->setText(tr("Выбран новый скин (%1 КБ)").arg((data.size() + 1023) / 1024));
    });

    connect(uploadBtn, &QPushButton::clicked, &dlg, [&dlg, &selectedPngData, skinBaseUrl, username, modelCombo, uploadBtn, statusLbl]() {
        if (selectedPngData.isEmpty()) {
            return;
        }
        uploadBtn->setEnabled(false);
        statusLbl->setText(tr("Загрузка на сервер..."));

        QUrl uploadUrl = skinBaseUrl;
        uploadUrl.setPath(QStringLiteral("/skins/upload"));
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("username"), username);
        q.addQueryItem(QStringLiteral("model"), modelCombo->currentData().toString());
        uploadUrl.setQuery(q);

        QNetworkRequest req(uploadUrl);
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("image/png"));
        auto* reply = APPLICATION->network()->post(req, selectedPngData);
        connect(reply, &QNetworkReply::finished, &dlg, [reply, &dlg, uploadBtn, statusLbl]() {
            reply->deleteLater();
            uploadBtn->setEnabled(true);
            if (reply->error() != QNetworkReply::NoError) {
                const QString err = reply->errorString();
                statusLbl->setText(tr("Ошибка загрузки: %1").arg(err));
                QMessageBox::warning(&dlg, tr("Ошибка"), tr("Не удалось загрузить скин:\n%1").arg(err));
                return;
            }
            statusLbl->setText(tr("Скин успешно загружен на сервер!"));
        });
    });

    connect(resetBtn, &QPushButton::clicked, &dlg, [&dlg, skinBaseUrl, username, previewLabel, statusLbl]() {
        QUrl delUrl = skinBaseUrl;
        delUrl.setPath(QStringLiteral("/skins/skin"));
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("username"), username);
        delUrl.setQuery(q);

        auto* reply = APPLICATION->network()->deleteResource(QNetworkRequest(delUrl));
        connect(reply, &QNetworkReply::finished, &dlg, [reply, previewLabel, statusLbl]() {
            reply->deleteLater();
            if (reply->error() == QNetworkReply::NoError) {
                previewLabel->setPixmap(QPixmap());
                previewLabel->setText(tr("Нет превью"));
                statusLbl->setText(tr("Кастомный скин сброшен"));
            } else {
                statusLbl->setText(tr("Ошибка сброса: %1").arg(reply->errorString()));
            }
        });
    });

    auto* closeBox = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    connect(closeBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(closeBox);

    dlg.exec();
}

void PtlandHomeWidget::onSettingsClicked()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Настройки PTLand"));
    dlg.setMinimumWidth(460);

    auto* layout = new QVBoxLayout(&dlg);
    auto* form = new QFormLayout();

    auto* urlEdit = new QLineEdit(APPLICATION->settings()->get(QStringLiteral("PtlandManifestUrl")).toString(), &dlg);
    form->addRow(tr("URL манифеста:"), urlEdit);

    auto* inst = APPLICATION->instances()->getInstanceById(PtlandSyncTask::instanceId());
    auto* ramSpin = new QSpinBox(&dlg);
    ramSpin->setRange(1024, 65536);
    ramSpin->setSingleStep(512);
    ramSpin->setSuffix(QStringLiteral(" MB"));
    if (inst) {
        ramSpin->setValue(inst->settings()->get(QStringLiteral("MaxMemAlloc")).toInt());
    } else {
        ramSpin->setValue(6144);
        ramSpin->setEnabled(false);
    }
    form->addRow(tr("Макс. память (RAM):"), ramSpin);

    auto* javaBtn = new QPushButton(tr("Открыть настройки Java и Prism..."), &dlg);
    connect(javaBtn, &QPushButton::clicked, &dlg, [this, &dlg]() {
        dlg.accept();
        APPLICATION->ShowGlobalSettings(this, QStringLiteral("java"));
    });
    form->addRow(QString(), javaBtn);

    layout->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);

    if (dlg.exec() == QDialog::Accepted) {
        APPLICATION->settings()->set(QStringLiteral("PtlandManifestUrl"), urlEdit->text().trimmed());
        if (inst && ramSpin->isEnabled()) {
            inst->settings()->set(QStringLiteral("OverrideMemory"), true);
            inst->settings()->set(QStringLiteral("MaxMemAlloc"), ramSpin->value());
            inst->settings()->set(QStringLiteral("MinMemAlloc"), std::min(2048, ramSpin->value()));
        }
    }
}

void PtlandHomeWidget::onOpenFolderClicked()
{
    auto* inst = APPLICATION->instances()->getInstanceById(PtlandSyncTask::instanceId());
    if (!inst) {
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(inst->gameRoot()));
}
