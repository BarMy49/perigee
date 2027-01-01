#include <QtTest>
#include <QSettings>
#include <QTemporaryDir>
#include <QProcess>
#include <QMetaProperty>
#include <QScopeGuard>
#include "settings/streamingpreferences.h"
#include "utils.h"

bool WMUtils::isRunningWayland() { return false; }
bool WMUtils::isGpuSlow() { return false; }

class SessionProfilesTest : public QObject
{
    Q_OBJECT
    QTemporaryDir m_Profile;
private slots:
    void initTestCase()
    {
        QVERIFY(m_Profile.isValid());
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_Profile.path());
        QCoreApplication::setOrganizationName("PerigeeSyntheticProfiles");
        QCoreApplication::setApplicationName("SnapshotChecks");
    }
    void init()
    {
        QFile::remove(QSettings().fileName());
        StreamingPreferences::get()->reload();
    }
    void snapshotIsolation()
    {
        auto prefs = StreamingPreferences::get();
        const auto snapshot = prefs->sessionPreferencesSnapshot();
        QCOMPARE(snapshot.size(), 12);
        auto draft = snapshot;
        draft["width"] = 3840;
        draft["fps"] = 60;
        QCOMPARE(prefs->sessionPreferencesSnapshot(), snapshot);
        const int width = prefs->width;
        prefs->width++;
        QCOMPARE(snapshot.value("width").toInt(), width);
        prefs->width = width;
        QCOMPARE(prefs->sessionPreferencesSnapshot(), snapshot);
        for (const auto& key : {"certificate", "key", "uniqueid", "hosts", "localshortcuts", "clipboardenabled"})
            QVERIFY(!snapshot.contains(key));
        QVERIFY(!QFile::exists(QSettings().fileName()));
    }
    void presetsAndValidation()
    {
        auto prefs = StreamingPreferences::get();
        prefs->fps = 120;
        prefs->enableHdr = true;
        prefs->enableYUV444 = true;
        const auto original = prefs->sessionPreferencesSnapshot();
        const auto programming = prefs->sessionProfileDefaults("programming");
        QCOMPARE(programming.value("fps").toInt(), 60);
        QVERIFY(!programming.value("hdr").toBool());
        QVERIFY(!programming.value("yuv444").toBool());
        QCOMPARE(programming.value("videocfg").toInt(), int(StreamingPreferences::VCC_AUTO));
        QCOMPARE(programming.value("bitrate").toInt(), StreamingPreferences::getDefaultBitrate(prefs->width, prefs->height, 60, false));
        QCOMPARE(prefs->sessionProfileDefaults("gaming"), original);
        QVERIFY(prefs->sessionProfileDefaults("../escape").isEmpty());
        QVERIFY(StreamingPreferences::validSessionProfile(programming));
        for (const auto& change : QList<QVariantMap>{{{"width", 0}}, {{"fps", 481}}, {{"bitrate", -1}},
                    {{"width", true}}, {{"fps", 60.5}}, {{"hdr", "true"}}, {{"videocfg", 3}}, {{"videodec", 9}}, {{"unknown", 1}}}) {
            auto invalid = programming;
            for (auto field = change.cbegin(); field != change.cend(); ++field) invalid[field.key()] = field.value();
            QVERIFY(!StreamingPreferences::validSessionProfile(invalid));
            QVERIFY(!prefs->saveSessionProfile("programming", invalid));
        }
        QCOMPARE(prefs->sessionPreferencesSnapshot(), original);
    }

    void selectingProfileLoadsAndKeepsItsSettings()
    {
        auto prefs = StreamingPreferences::get();
        prefs->packetSize = 1300;
        auto programming = prefs->sessionProfileDefaults("programming");
        programming["width"] = 2560;
        QVERIFY(prefs->saveSessionProfile("programming", programming));
        auto gaming = prefs->sessionProfileDefaults("gaming");
        gaming["width"] = 1280;
        gaming["fps"] = 120;
        QVERIFY(prefs->saveSessionProfile("gaming", gaming));
        QVERIFY(prefs->selectSessionProfile("programming"));
        QCOMPARE(prefs->sessionPreferencesSnapshot(), programming);
        QCOMPARE(QSettings().value("width").toInt(), 2560);
        auto first = prefs->createSessionPreferences();
        QCOMPARE(first->width, 2560);
        QCOMPARE(first->packetSize, 1300);
        prefs->width = 3840;
        prefs->save();
        QCOMPARE(QSettings().value("sessionprofiles/programming").toMap().value("width").toInt(), 3840);
        QCOMPARE(prefs->sessionProfileValues("gaming"), gaming);
        auto second = prefs->createSessionPreferences();
        QCOMPARE(first->width, 2560);
        QCOMPARE(second->width, 3840);
        first->width = 1280;
        QCOMPARE(second->width, 3840);
        QProcess probe;
        probe.start(QCoreApplication::applicationFilePath(), {"--profile-probe", m_Profile.path()});
        QVERIFY(probe.waitForFinished(5000));
        QCOMPARE(probe.exitStatus(), QProcess::NormalExit);
        QCOMPARE(probe.exitCode(), 0);
        prefs->fps = 90;
        QVERIFY(prefs->selectSessionProfile("gaming"));
        QCOMPARE(prefs->sessionPreferencesSnapshot(), gaming);
        QCOMPARE(prefs->sessionProfileValues("programming").value("fps").toInt(), 90);
        QVERIFY(prefs->selectSessionProfile("programming"));
        QCOMPARE(prefs->width, 3840);
        QCOMPARE(prefs->fps, 90);
        QVERIFY(!prefs->selectSessionProfile("unknown"));
        QCOMPARE(prefs->sessionProfile(), QString("programming"));
        QVERIFY(prefs->selectSessionProfile(""));
        QCOMPARE(prefs->width, 3840);
        prefs->width = 1920;
        prefs->save();
        QCOMPARE(prefs->sessionProfileValues("programming").value("width").toInt(), 3840);
        prefs->reload();
        QCOMPARE(prefs->width, 1920);
        QCOMPARE(prefs->createSessionPreferences()->width, 1920);
    }

    void editingActiveProfileUpdatesSettings()
    {
        auto prefs = StreamingPreferences::get();
        QVERIFY(prefs->selectSessionProfile("gaming"));
        prefs->fps = 144;
        auto shown = prefs->sessionProfileValues("gaming");
        QCOMPARE(shown.value("fps").toInt(), 144);
        shown["width"] = 2560;
        QVERIFY(prefs->saveSessionProfile("gaming", shown));
        QCOMPARE(prefs->width, 2560);
        QCOMPARE(prefs->fps, 144);
        QCOMPARE(QSettings().value("width").toInt(), 2560);
        auto programming = prefs->sessionProfileDefaults("programming");
        programming["width"] = 1280;
        QVERIFY(prefs->saveSessionProfile("programming", programming));
        QCOMPARE(prefs->width, 2560);
    }

    void storedProfileWinsOverOlderSettings()
    {
        auto prefs = StreamingPreferences::get();
        auto stored = prefs->sessionProfileDefaults("programming");
        stored["width"] = 2560;
        {
            QSettings settings;
            settings.setValue("width", 1280);
            settings.setValue("sessionprofile", "programming");
            settings.setValue("sessionprofiles/programming", stored);
        }
        prefs->reload();
        QCOMPARE(prefs->width, 2560);
        QCOMPARE(prefs->sessionPreferencesSnapshot(), stored);
        QSettings().setValue("sessionprofile", "../escape");
        prefs->reload();
        QCOMPARE(prefs->width, 1280);
    }

    void customProfilesCreateRenameDelete()
    {
        auto prefs = StreamingPreferences::get();
        const auto keys = [&] {
            QStringList list;
            for (const auto& profile : prefs->sessionProfiles()) list.append(profile.toMap().value("key").toString());
            return list;
        };
        QCOMPARE(keys(), QStringList({"programming", "gaming"}));
        QCOMPARE(prefs->sessionProfileTitle("programming"), QString("Programming"));
        QVERIFY(prefs->selectSessionProfile("gaming"));
        prefs->fps = 90;
        auto values = prefs->sessionPreferencesSnapshot();
        values["width"] = "2560";
        values["fps"] = 144;
        QSignalSpy listChanges(prefs, &StreamingPreferences::sessionProfilesChanged);
        QSignalSpy selectionChanges(prefs, &StreamingPreferences::sessionProfileChanged);
        const QString title = QString::fromUtf8("Praca, \"R&D\" \u017c\u00f3\u0142w");
        QVERIFY(prefs->createSessionProfile("  " + title + " \n", values));
        QCOMPARE(listChanges.size(), 1);
        QCOMPARE(selectionChanges.size(), 1);
        const QString custom = prefs->sessionProfile();
        QCOMPARE(keys(), QStringList({"programming", "gaming", custom}));
        QCOMPARE(prefs->sessionProfileTitle(custom), title);
        QCOMPARE(prefs->width, 2560);
        QCOMPARE(prefs->fps, 144);
        QCOMPARE(prefs->sessionProfileValues("gaming").value("fps").toInt(), 90);

        prefs->fps = 75;
        prefs->save();
        QVERIFY(prefs->selectSessionProfile("gaming"));
        QCOMPARE(prefs->fps, 90);
        QVERIFY(prefs->selectSessionProfile(custom));
        QCOMPARE(prefs->fps, 75);
        prefs->fps = 30;
        prefs->reload();
        QCOMPARE(prefs->fps, 75);

        QVERIFY(prefs->renameSessionProfile(custom, "Travel"));
        QCOMPARE(prefs->sessionProfileTitle(custom), QString("Travel"));
        QCOMPARE(prefs->sessionProfile(), custom);
        QVERIFY(prefs->renameSessionProfile("gaming", "Couch"));
        QCOMPARE(QSettings().value("sessionprofilenames/gaming").toString(), QString("Couch"));
        QVERIFY(prefs->renameSessionProfile("gaming", "Gaming"));
        QVERIFY(!QSettings().contains("sessionprofilenames/gaming"));
        for (const auto& refused : {"", "   ", "travel", "PROGRAMMING", "Current settings"}) {
            QVERIFY(!prefs->validSessionProfileTitle("gaming", refused));
            QVERIFY(!prefs->renameSessionProfile("gaming", refused));
            QVERIFY(!prefs->createSessionProfile(refused, values));
        }
        QVERIFY(prefs->validSessionProfileTitle("gaming", "gaming"));
        QVERIFY(!prefs->validSessionProfileTitle("", QString(41, 'a')));
        auto invalid = values;
        invalid["width"] = 0;
        QVERIFY(!prefs->createSessionProfile("Broken", invalid));
        QVERIFY(!prefs->renameSessionProfile("unknown", "Anything"));
        QCOMPARE(keys().size(), 3);

        QVERIFY(prefs->deleteSessionProfile("programming"));
        QCOMPARE(prefs->sessionProfile(), custom);
        QVERIFY(!prefs->selectSessionProfile("programming"));
        QVERIFY(prefs->deleteSessionProfile(custom));
        QVERIFY(!prefs->deleteSessionProfile(custom));
        QVERIFY(prefs->sessionProfile().isEmpty());
        QCOMPARE(prefs->width, 2560);
        QCOMPARE(prefs->fps, 75);
        QVERIFY(!QSettings().contains("sessionprofiles/" + custom));
        QVERIFY(!QSettings().contains("sessionprofilenames/" + custom));
        QVERIFY(prefs->deleteSessionProfile("gaming"));
        QVERIFY(keys().isEmpty());
        prefs->reload();
        QCOMPARE(prefs->width, 2560);
        QVERIFY(prefs->createSessionProfile("Programming", values));
        QCOMPARE(keys(), QStringList({prefs->sessionProfile()}));
    }

    void corruptProfileListIsFiltered()
    {
        auto prefs = StreamingPreferences::get();
        QSettings().setValue("sessionprofilelist", QStringList({"gaming", "../escape", "gaming", "", "abc123"}));
        QSettings().setValue("sessionprofile", "../escape");
        QCOMPARE(prefs->sessionProfiles().size(), 2);
        QCOMPARE(prefs->sessionProfiles().last().toMap().value("name").toString(), QString("abc123"));
        QVERIFY(prefs->sessionProfile().isEmpty());
    }

    void detachedBasePreferences()
    {
        auto prefs = StreamingPreferences::get();
        prefs->playAudioOnHost = true;
        prefs->multiController = false;
        prefs->connectionWarnings = false;
        prefs->absoluteMouseMode = true;
        prefs->captureSysKeysMode = StreamingPreferences::CSK_ALWAYS;
        prefs->rendererSelection = StreamingPreferences::RS_VULKAN;
        prefs->packetSize = 1300;
        prefs->localShortcutKeys[3] = "t";
        const auto detached = prefs->createSessionPreferences();
        for (int index = QObject::staticMetaObject.propertyCount(); index < prefs->metaObject()->propertyCount(); index++) {
            const QMetaProperty property = prefs->metaObject()->property(index);
            if (property.isWritable()) QCOMPARE(property.read(detached.get()), property.read(prefs));
        }
        QCOMPARE(detached->packetSize, 1300);
        QCOMPARE(detached->localShortcutKeys, prefs->localShortcutKeys);
        prefs->playAudioOnHost = false;
        prefs->localShortcutKeys[3] = "s";
        QVERIFY(detached->playAudioOnHost);
        QCOMPARE(detached->localShortcutKeys[3], QString("t"));
    }

    void failedStorageDoesNotApplyDraft()
    {
        const QString blocked = m_Profile.filePath("not-a-directory");
        QFile file(blocked);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, blocked);
        auto restore = qScopeGuard([&] {
            QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_Profile.path());
        });
        auto prefs = StreamingPreferences::get();
        const auto original = prefs->sessionPreferencesSnapshot();
        QVERIFY(!prefs->selectSessionProfile("programming"));
        QVERIFY(prefs->sessionProfile().isEmpty());
        auto draft = prefs->sessionProfileDefaults("programming");
        draft["width"] = 3840;
        QVERIFY(!prefs->saveSessionProfile("programming", draft));
        QVERIFY(!QSettings().value("sessionprofiles/programming").isValid());
        QVERIFY(!prefs->createSessionProfile("Travel", draft));
        QVERIFY(!prefs->renameSessionProfile("gaming", "Couch"));
        QVERIFY(!prefs->deleteSessionProfile("gaming"));
        QCOMPARE(prefs->sessionProfiles().size(), 2);
        QCOMPARE(prefs->sessionProfileTitle("gaming"), QString("Gaming"));
        QCOMPARE(prefs->sessionPreferencesSnapshot(), original);
        QCOMPARE(prefs->createSessionPreferences()->sessionPreferencesSnapshot(), original);
    }

    void corruptProfileFallback()
    {
        auto prefs = StreamingPreferences::get();
        auto stored = prefs->sessionProfileDefaults("programming");
        stored["certificate"] = "not-an-identity";
        QSettings().setValue("sessionprofiles/programming", stored);
        QVERIFY(prefs->selectSessionProfile("programming"));
        QCOMPARE(prefs->sessionProfileValues("programming"), prefs->sessionProfileDefaults("programming"));
        QCOMPARE(prefs->sessionPreferencesSnapshot(), prefs->sessionProfileDefaults("programming"));
        QVERIFY(!QSettings().value("sessionprofiles/programming").toMap().contains("certificate"));
        QVERIFY(!prefs->createSessionPreferences()->sessionPreferencesSnapshot().contains("certificate"));
    }

};
int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    if (app.arguments().size() == 3 && app.arguments()[1] == "--profile-probe") {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, app.arguments()[2]);
        app.setOrganizationName("PerigeeSyntheticProfiles");
        app.setApplicationName("SnapshotChecks");
        auto prefs = StreamingPreferences::get();
        return prefs->sessionProfile() == "programming" && prefs->createSessionPreferences()->width == 3840 ? 0 : 1;
    }
    SessionProfilesTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_sessionprofiles.moc"
