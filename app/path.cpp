#include "path.h"

#include <QtDebug>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

QString Path::s_CacheDir;
QString Path::s_LogDir;
QString Path::s_BoxArtCacheDir;

QString Path::getLogDir()
{
    Q_ASSERT(!s_LogDir.isEmpty());
    return s_LogDir;
}

QString Path::getBoxArtCacheDir()
{
    Q_ASSERT(!s_BoxArtCacheDir.isEmpty());
    return s_BoxArtCacheDir;
}

QByteArray Path::readDataFile(QString fileName)
{
    QFile dataFile(":/data/" + fileName);
    if (!dataFile.open(QIODevice::ReadOnly)) {
        Q_ASSERT(false);
        return {};
    }
    return dataFile.readAll();
}

QByteArray Path::readCacheFile(QString fileName)
{
    Q_ASSERT(!s_CacheDir.isEmpty());

    if (!s_CacheDir.isEmpty()) {
        QString cachePath = QDir(s_CacheDir).absoluteFilePath(fileName);
        QFile cacheFile(cachePath);
        if (cacheFile.open(QIODevice::ReadOnly)) {
            qInfo() << "Found" << fileName << "at" << cachePath;
            return cacheFile.readAll();
        }
    }

    return readDataFile(fileName);
}

void Path::writeCacheFile(QString fileName, QByteArray data)
{
    QDir cacheDir(s_CacheDir);

    // Create the cache path if it does not exist
    if (!cacheDir.exists()) {
        cacheDir.mkpath(".");
    }

    QFile dataFile(cacheDir.absoluteFilePath(fileName));
    if (dataFile.open(QIODevice::WriteOnly)) {
        dataFile.write(data);
    }
}

void Path::deleteCacheFile(QString fileName)
{
    QFile dataFile(QDir(s_CacheDir).absoluteFilePath(fileName));
    dataFile.remove();
}

QFileInfo Path::getCacheFileInfo(QString fileName)
{
    return QFileInfo(QDir(s_CacheDir), fileName);
}

void Path::initialize(bool portable)
{
    if (portable) {
#if defined(Q_OS_LINUX) || defined(Q_OS_WIN32)
        const QString portableRoot = QDir::currentPath() + "/perigee-data";
        s_LogDir = portableRoot + "/logs";
        s_BoxArtCacheDir = portableRoot + "/boxart";
        s_CacheDir = portableRoot + "/cache";
        for (const QString& directory : {portableRoot + "/config", s_LogDir, s_BoxArtCacheDir, s_CacheDir}) {
            if (!QDir().mkpath(directory)) {
                qFatal("Unable to create Perigee portable directory");
            }
        }
#else
        s_LogDir = QDir::currentPath();
        s_BoxArtCacheDir = QDir::currentPath() + "/boxart";

        // In order for the If-Modified-Since logic to work in MappingFetcher,
        // the cache directory must be different than the current directory.
        s_CacheDir = QDir::currentPath() + "/cache";
#endif
    }
    else {
#ifdef Q_OS_DARWIN
        // On macOS, $TMPDIR is some random folder under /var/folders/ that nobody can
        // easily find, so use the system's global tmp directory instead.
        s_LogDir = "/tmp";
#else
        s_LogDir = QDir::tempPath();
#endif
        s_CacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        s_BoxArtCacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/boxart";
    }
}
