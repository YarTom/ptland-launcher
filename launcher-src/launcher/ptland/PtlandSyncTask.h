// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include "net/NetJob.h"
#include "tasks/Task.h"

class MinecraftInstance;

struct PtlandFileEntry {
    QString path;
    QString sha1;
    qint64 size = 0;
    QString url;
};

struct PtlandManifest {
    int formatVersion = 1;
    QString id;
    QString name;
    QString version;
    QString minecraftVersion;
    QString modLoader;
    QString modLoaderVersion;
    QString serverAddress;
    int recommendedMemoryMb = 6144;
    QStringList managedDirs;
    QVector<PtlandFileEntry> files;
};

class PtlandSyncTask : public Task {
    Q_OBJECT

   public:
    explicit PtlandSyncTask(QString manifestUrl, bool checkOnly = false, QObject* parent = nullptr);
    ~PtlandSyncTask() override = default;

    const PtlandManifest& manifest() const { return m_manifest; }
    MinecraftInstance* instance() const { return m_instance; }
    int filesToDownloadCount() const { return m_filesToDownloadCount; }
    bool updateAvailable() const { return m_updateAvailable; }

    static QString instanceId() { return QStringLiteral("PTLand"); }
    static QString readInstalledVersion(MinecraftInstance* inst);
    static QString readSavedServerAddress(MinecraftInstance* inst);

   protected:
    void executeTask() override;
    bool canAbort() const override { return true; }
    bool abort() override;

   private:
    void onManifestDownloaded();
    bool parseManifest(const QByteArray& data, QString& errorOut);
    MinecraftInstance* ensureInstance(QString& errorOut);
    void syncFiles();
    void cleanupStaleManagedFiles(const QString& gameRoot);
    void writeInstalledState();

    static QString loaderComponentUid(const QString& modLoader);
    static QString computeFileSha1(const QString& filePath);

    QString m_manifestUrl;
    bool m_checkOnly = false;

    NetJob::Ptr m_currentJob;
    QByteArray* m_manifestBuffer = nullptr;

    PtlandManifest m_manifest;
    MinecraftInstance* m_instance = nullptr;
    int m_filesToDownloadCount = 0;
    bool m_updateAvailable = false;
};
