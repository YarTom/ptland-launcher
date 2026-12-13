// SPDX-License-Identifier: GPL-3.0-only

#include "PtlandSyncTask.h"

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QUrl>

#include "Application.h"
#include "FileSystem.h"
#include "InstanceList.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "net/ChecksumValidator.h"
#include "net/Request.h"
#include "settings/INISettingsObject.h"

namespace {
constexpr const char* kStateFileName = ".ptland-state.json";
}

PtlandSyncTask::PtlandSyncTask(QString manifestUrl, bool checkOnly, QObject* parent)
    : Task(parent), m_manifestUrl(std::move(manifestUrl)), m_checkOnly(checkOnly)
{}

QString PtlandSyncTask::readInstalledVersion(MinecraftInstance* inst)
{
    if (!inst) {
        return {};
    }
    QFile f(FS::PathCombine(inst->instanceRoot(), kStateFileName));
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    auto doc = QJsonDocument::fromJson(f.readAll());
    return doc.object().value(QStringLiteral("version")).toString();
}

QString PtlandSyncTask::readSavedServerAddress(MinecraftInstance* inst)
{
    if (!inst) {
        return {};
    }
    QFile f(FS::PathCombine(inst->instanceRoot(), kStateFileName));
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    auto doc = QJsonDocument::fromJson(f.readAll());
    return doc.object().value(QStringLiteral("serverAddress")).toString();
}

void PtlandSyncTask::executeTask()
{
    if (m_manifestUrl.trimmed().isEmpty()) {
        emitFailed(tr("Modpack manifest URL is not configured."));
        return;
    }

    setStatus(tr("Checking for modpack updates..."));
    setProgress(0, 100);

    auto job = makeShared<NetJob>(tr("Fetch PTLand manifest"), APPLICATION->network());
    auto [req, buf] = Net::Request::makeByteArray(QUrl(m_manifestUrl));
    m_manifestBuffer = buf;
    job->addNetAction(req);

    connect(job.get(), &NetJob::succeeded, this, &PtlandSyncTask::onManifestDownloaded);
    connect(job.get(), &NetJob::failed, this, [this](const QString& reason) {
        m_currentJob.reset();
        emitFailed(tr("Failed to fetch modpack manifest: %1").arg(reason));
    });
    connect(job.get(), &NetJob::aborted, this, [this]() {
        m_currentJob.reset();
        emitAborted();
    });

    m_currentJob = job;
    job->start();
}

bool PtlandSyncTask::abort()
{
    if (m_currentJob) {
        return m_currentJob->abort();
    }
    return Task::abort();
}

void PtlandSyncTask::onManifestDownloaded()
{
    const QByteArray payload = m_manifestBuffer ? *m_manifestBuffer : QByteArray();
    m_currentJob.reset();
    m_manifestBuffer = nullptr;

    QString error;
    if (!parseManifest(payload, error)) {
        emitFailed(error);
        return;
    }

    m_instance = ensureInstance(error);
    if (!m_instance) {
        emitFailed(error);
        return;
    }

    syncFiles();
}

bool PtlandSyncTask::parseManifest(const QByteArray& data, QString& errorOut)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        errorOut = tr("Invalid modpack manifest JSON: %1").arg(parseError.errorString());
        return false;
    }

    const QJsonObject obj = doc.object();
    m_manifest.formatVersion = obj.value(QStringLiteral("formatVersion")).toInt(1);
    m_manifest.id = obj.value(QStringLiteral("id")).toString(QStringLiteral("ptland-create-plus"));
    m_manifest.name = obj.value(QStringLiteral("name")).toString(QStringLiteral("Create+ Ptland"));
    m_manifest.version = obj.value(QStringLiteral("version")).toString();
    m_manifest.minecraftVersion = obj.value(QStringLiteral("minecraftVersion")).toString();
    m_manifest.modLoader = obj.value(QStringLiteral("modLoader")).toString(QStringLiteral("neoforge"));
    m_manifest.modLoaderVersion = obj.value(QStringLiteral("modLoaderVersion")).toString();
    m_manifest.serverAddress = obj.value(QStringLiteral("serverAddress")).toString();
    m_manifest.recommendedMemoryMb = obj.value(QStringLiteral("recommendedMemoryMb")).toInt(6144);

    m_manifest.managedDirs.clear();
    const QJsonArray managedArr = obj.value(QStringLiteral("managedDirs")).toArray();
    for (const auto& val : managedArr) {
        const QString dir = val.toString().trimmed();
        if (!dir.isEmpty()) {
            m_manifest.managedDirs.append(dir);
        }
    }
    if (m_manifest.managedDirs.isEmpty()) {
        m_manifest.managedDirs << QStringLiteral("mods");
    }

    m_manifest.files.clear();
    const QJsonArray filesArr = obj.value(QStringLiteral("files")).toArray();
    m_manifest.files.reserve(filesArr.size());
    for (const auto& val : filesArr) {
        const QJsonObject fObj = val.toObject();
        PtlandFileEntry entry;
        entry.path = QDir::cleanPath(fObj.value(QStringLiteral("path")).toString());
        entry.sha1 = fObj.value(QStringLiteral("sha1")).toString().toLower();
        entry.size = fObj.value(QStringLiteral("size")).toInteger();
        entry.url = fObj.value(QStringLiteral("url")).toString();
        if (entry.path.isEmpty() || entry.path.startsWith(QStringLiteral("..")) || QDir::isAbsolutePath(entry.path)) {
            continue;
        }
        if (entry.url.isEmpty()) {
            continue;
        }
        m_manifest.files.append(std::move(entry));
    }

    if (m_manifest.minecraftVersion.isEmpty()) {
        errorOut = tr("Manifest is missing minecraftVersion.");
        return false;
    }

    return true;
}

QString PtlandSyncTask::loaderComponentUid(const QString& modLoader)
{
    const QString lower = modLoader.toLower();
    if (lower == QStringLiteral("neoforge")) {
        return QStringLiteral("net.neoforged");
    }
    if (lower == QStringLiteral("forge")) {
        return QStringLiteral("net.minecraftforge");
    }
    if (lower == QStringLiteral("fabric")) {
        return QStringLiteral("net.fabricmc.fabric-loader");
    }
    if (lower == QStringLiteral("quilt")) {
        return QStringLiteral("org.quiltmc.quilt-loader");
    }
    return {};
}

MinecraftInstance* PtlandSyncTask::ensureInstance(QString& errorOut)
{
    auto* instances = APPLICATION->instances();
    auto* inst = instances->getInstanceById(instanceId());

    const QString loaderUid = loaderComponentUid(m_manifest.modLoader);

    if (!inst) {
        const QString baseDir = instances->primaryDir();
        if (baseDir.isEmpty()) {
            errorOut = tr("No primary instances directory configured.");
            return nullptr;
        }
        const QString instDir = FS::PathCombine(baseDir, instanceId());
        if (!QDir().mkpath(instDir)) {
            errorOut = tr("Failed to create instance directory: %1").arg(instDir);
            return nullptr;
        }

        auto tempInst = std::make_unique<MinecraftInstance>(
            APPLICATION->settings(), std::make_unique<INISettingsObject>(FS::PathCombine(instDir, QStringLiteral("instance.cfg"))), instDir);
        {
            const SettingsObject::Lock lock(tempInst->settings());
            auto* components = tempInst->getPackProfile();
            components->buildingFromScratch();
            components->setComponentVersion(QStringLiteral("net.minecraft"), m_manifest.minecraftVersion, true);
            if (!loaderUid.isEmpty() && !m_manifest.modLoaderVersion.isEmpty()) {
                components->setComponentVersion(loaderUid, m_manifest.modLoaderVersion, true);
            }
            tempInst->setName(m_manifest.name);
            tempInst->setIconKey(QStringLiteral("flame"));

            if (m_manifest.recommendedMemoryMb > 0) {
                tempInst->settings()->set(QStringLiteral("OverrideMemory"), true);
                tempInst->settings()->set(QStringLiteral("MinMemAlloc"), std::min(2048, m_manifest.recommendedMemoryMb));
                tempInst->settings()->set(QStringLiteral("MaxMemAlloc"), m_manifest.recommendedMemoryMb);
            }

            components->saveNow();
        }

        instances->loadList();
        inst = instances->getInstanceById(instanceId());
        if (!inst) {
            errorOut = tr("Failed to register PTLand instance after creation.");
            return nullptr;
        }
        return inst;
    }

    // Update Minecraft / ModLoader versions if manifest changed
    auto* components = inst->getPackProfile();
    bool profileChanged = false;
    if (components->getComponentVersion(QStringLiteral("net.minecraft")) != m_manifest.minecraftVersion) {
        components->setComponentVersion(QStringLiteral("net.minecraft"), m_manifest.minecraftVersion, true);
        profileChanged = true;
    }
    if (!loaderUid.isEmpty() && !m_manifest.modLoaderVersion.isEmpty() &&
        components->getComponentVersion(loaderUid) != m_manifest.modLoaderVersion) {
        components->setComponentVersion(loaderUid, m_manifest.modLoaderVersion, true);
        profileChanged = true;
    }
    if (profileChanged) {
        components->saveNow();
    }

    return inst;
}

QString PtlandSyncTask::computeFileSha1(const QString& filePath)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    QCryptographicHash hash(QCryptographicHash::Sha1);
    if (!hash.addData(&f)) {
        return {};
    }
    return QString::fromLatin1(hash.result().toHex()).toLower();
}

void PtlandSyncTask::syncFiles()
{
    const QString gameRoot = m_instance->gameRoot();
    QDir().mkpath(gameRoot);

    setStatus(tr("Verifying modpack files..."));

    QVector<PtlandFileEntry> toDownload;
    const int total = m_manifest.files.size();
    for (int i = 0; i < total; ++i) {
        const auto& entry = m_manifest.files.at(i);
        const QString destPath = FS::PathCombine(gameRoot, entry.path);
        const QFileInfo fi(destPath);
        bool needsDownload = !fi.exists() || !fi.isFile();
        if (!needsDownload && entry.size > 0 && fi.size() != entry.size) {
            needsDownload = true;
        }
        if (!needsDownload && !entry.sha1.isEmpty()) {
            const QString localSha1 = computeFileSha1(destPath);
            if (localSha1 != entry.sha1) {
                needsDownload = true;
            }
        }
        if (needsDownload) {
            toDownload.append(entry);
        }
        if (total > 0 && (i % 25 == 0 || i + 1 == total)) {
            setProgress(i + 1, total);
        }
    }

    m_filesToDownloadCount = toDownload.size();
    m_updateAvailable = !toDownload.isEmpty() || (readInstalledVersion(m_instance) != m_manifest.version);

    if (m_checkOnly) {
        setStatus(m_updateAvailable ? tr("Update available: %1").arg(m_manifest.version) : tr("Up to date"));
        emitSucceeded();
        return;
    }

    cleanupStaleManagedFiles(gameRoot);

    if (toDownload.isEmpty()) {
        writeInstalledState();
        setStatus(tr("Modpack is up to date."));
        setProgress(100, 100);
        emitSucceeded();
        return;
    }

    setStatus(tr("Downloading %1 modpack file(s)...").arg(toDownload.size()));
    auto job = makeShared<NetJob>(tr("Download PTLand modpack files"), APPLICATION->network());

    for (const auto& entry : toDownload) {
        const QString destPath = FS::PathCombine(gameRoot, entry.path);
        FS::ensureFilePathExists(destPath);
        auto req = Net::Request::makeFile(QUrl(entry.url), destPath);
        if (!entry.sha1.isEmpty()) {
            req->addValidator(new Net::ChecksumValidator(QCryptographicHash::Sha1, entry.sha1));
        }
        job->addNetAction(req);
    }

    connect(job.get(), &NetJob::progress, this, [this](qint64 current, qint64 totalBytes) { setProgress(current, totalBytes); });
    connect(job.get(), &NetJob::status, this, [this](const QString& status) { setStatus(status); });
    connect(job.get(), &NetJob::succeeded, this, [this]() {
        m_currentJob.reset();
        writeInstalledState();
        setStatus(tr("Modpack updated successfully."));
        emitSucceeded();
    });
    connect(job.get(), &NetJob::failed, this, [this](const QString& reason) {
        m_currentJob.reset();
        emitFailed(tr("Failed to download modpack files: %1").arg(reason));
    });
    connect(job.get(), &NetJob::aborted, this, [this]() {
        m_currentJob.reset();
        emitAborted();
    });

    m_currentJob = job;
    job->start();
}

void PtlandSyncTask::cleanupStaleManagedFiles(const QString& gameRoot)
{
    if (m_manifest.files.isEmpty()) {
        return;
    }

    QSet<QString> expectedPaths;
    expectedPaths.reserve(m_manifest.files.size());
    for (const auto& entry : m_manifest.files) {
        expectedPaths.insert(QDir::cleanPath(entry.path));
    }

    const QDir rootDir(gameRoot);
    for (const QString& managedDir : m_manifest.managedDirs) {
        const QString fullManaged = FS::PathCombine(gameRoot, managedDir);
        if (!QDir(fullManaged).exists()) {
            continue;
        }
        QDirIterator it(fullManaged, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString filePath = it.next();
            const QString relPath = QDir::cleanPath(rootDir.relativeFilePath(filePath));
            if (!expectedPaths.contains(relPath)) {
                QFile::remove(filePath);
            }
        }
    }
}

void PtlandSyncTask::writeInstalledState()
{
    QJsonObject state;
    state[QStringLiteral("version")] = m_manifest.version;
    state[QStringLiteral("serverAddress")] = m_manifest.serverAddress;
    state[QStringLiteral("minecraftVersion")] = m_manifest.minecraftVersion;
    state[QStringLiteral("modLoaderVersion")] = m_manifest.modLoaderVersion;

    const QString statePath = FS::PathCombine(m_instance->instanceRoot(), kStateFileName);
    QFile f(statePath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(state).toJson(QJsonDocument::Indented));
    }
}
