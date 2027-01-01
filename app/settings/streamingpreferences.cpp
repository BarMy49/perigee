#include "streamingpreferences.h"
#include "localshortcuts.h"
#include "utils.h"

#include <QSettings>
#include <QMetaProperty>
#include <QRegularExpression>
#include <QTranslator>
#include <QCoreApplication>
#include <QLocale>
#include <QReadWriteLock>
#include <QUuid>
#include <QtMath>

#include <QtDebug>

#define SER_STREAMSETTINGS "streamsettings"
#define SER_WIDTH "width"
#define SER_HEIGHT "height"
#define SER_FPS "fps"
#define SER_BITRATE "bitrate"
#define SER_UNLOCK_BITRATE "unlockbitrate"
#define SER_AUTOADJUSTBITRATE "autoadjustbitrate"
#define SER_FULLSCREEN "fullscreen"
#define SER_VSYNC "vsync"
#define SER_GAMEOPTS "gameopts"
#define SER_HOSTAUDIO "hostaudio"
#define SER_MULTICONT "multicontroller"
#define SER_AUDIOCFG "audiocfg"
#define SER_VIDEOCFG "videocfg"
#define SER_HDR "hdr"
#define SER_YUV444 "yuv444"
#define SER_VIDEODEC "videodec"
#define SER_WINDOWMODE "windowmode"
#define SER_MDNS "mdns"
#define SER_QUITAPPAFTER "quitAppAfter"
#define SER_ABSMOUSEMODE "mouseacceleration"
#define SER_ABSTOUCHMODE "abstouchmode"
#define SER_STARTWINDOWED "startwindowed"
#define SER_FRAMEPACING "framepacing"
#define SER_CONNWARNINGS "connwarnings"
#define SER_CONFWARNINGS "confwarnings"
#define SER_UIDISPLAYMODE "uidisplaymode"
#define SER_UITHEME "uitheme"
#define SER_RICHPRESENCE "richpresence"
#define SER_GAMEPADMOUSE "gamepadmouse"
#define SER_DEFAULTVER "defaultver"
#define SER_PACKETSIZE "packetsize"
#define SER_DETECTNETBLOCKING "detectnetblocking"
#define SER_SHOWPERFOVERLAY "showperfoverlay"
#define SER_SWAPMOUSEBUTTONS "swapmousebuttons"
#define SER_MUTEONFOCUSLOSS "muteonfocusloss"
#define SER_BACKGROUNDGAMEPAD "backgroundgamepad"
#define SER_REVERSESCROLL "reversescroll"
#define SER_SWAPFACEBUTTONS "swapfacebuttons"
#define SER_CAPTURESYSKEYS "capturesyskeys"
#define SER_KEEPAWAKE "keepawake"
#define SER_LANGUAGE "language"
#define SER_RENDERER "renderer"

#define CURRENT_DEFAULT_VER 2

static StreamingPreferences* s_GlobalPrefs;

Q_GLOBAL_STATIC(QReadWriteLock, s_GlobalPrefsLock)

namespace {
constexpr int MaximumProfileNameLength = 40;

QStringList storedProfiles(const QSettings& settings)
{
    if (!settings.contains("sessionprofilelist")) return {"programming", "gaming"};
    static const QRegularExpression identifier("\\A[a-z0-9]{1,32}\\z");
    QStringList profiles;
    for (const auto& profile : settings.value("sessionprofilelist").toStringList()) {
        if (identifier.match(profile).hasMatch() && !profiles.contains(profile)) profiles.append(profile);
    }
    return profiles;
}

QString builtInProfileName(const QString& profile)
{
    if (profile == QLatin1String("programming")) return QCoreApplication::translate("SettingsView", "Programming");
    if (profile == QLatin1String("gaming")) return QCoreApplication::translate("SettingsView", "Gaming");
    return {};
}

bool storeProfileSettings(const QVariantMap& changes)
{
    QSettings settings;
    QVariantMap previous;
    const auto store = [&settings](const QString& key, const QVariant& value) {
        if (value.isValid()) settings.setValue(key, value);
        else settings.remove(key);
    };
    for (auto change = changes.cbegin(); change != changes.cend(); ++change) {
        if (settings.contains(change.key())) {
            const QVariant value = settings.value(change.key());
            previous[change.key()] = value.isValid() ? value : QVariant(QStringList());
        }
        store(change.key(), change.value());
    }
    settings.sync();
    if (settings.status() == QSettings::NoError) return true;
    for (auto change = changes.cbegin(); change != changes.cend(); ++change) {
        store(change.key(), previous.value(change.key()));
    }
    settings.sync();
    return false;
}
}

StreamingPreferences::StreamingPreferences(QQmlEngine *qmlEngine)
    : m_QmlEngine(qmlEngine)
{
    reload();
}

StreamingPreferences* StreamingPreferences::get(QQmlEngine *qmlEngine)
{
    {
        QReadLocker readGuard(s_GlobalPrefsLock);

        // If we have a preference object and it's associated with a QML engine or
        // if the caller didn't specify a QML engine, return the existing object.
        if (s_GlobalPrefs && (s_GlobalPrefs->m_QmlEngine || !qmlEngine)) {
            // The lifetime logic here relies on the QML engine also being a singleton.
            Q_ASSERT(!qmlEngine || s_GlobalPrefs->m_QmlEngine == qmlEngine);
            return s_GlobalPrefs;
        }
    }

    {
        QWriteLocker writeGuard(s_GlobalPrefsLock);

        // If we already have an preference object but the QML engine is now available,
        // associate the QML engine with the preferences.
        if (s_GlobalPrefs) {
            if (!s_GlobalPrefs->m_QmlEngine) {
                s_GlobalPrefs->m_QmlEngine = qmlEngine;
            }
            else {
                // We could reach this codepath if another thread raced with us
                // and created the object while we were outside the pref lock.
                Q_ASSERT(!qmlEngine || s_GlobalPrefs->m_QmlEngine == qmlEngine);
            }
        }
        else {
            s_GlobalPrefs = new StreamingPreferences(qmlEngine);
        }

        return s_GlobalPrefs;
    }
}

void StreamingPreferences::reload()
{
    QSettings settings;

    int defaultVer = settings.value(SER_DEFAULTVER, 0).toInt();

#ifdef Q_OS_DARWIN
    recommendedFullScreenMode = WindowMode::WM_FULLSCREEN_DESKTOP;
#else
    // Wayland doesn't support modesetting, so use fullscreen desktop mode
    // unless we have a slow GPU (which can take advantage of wp_viewporter
    // to reduce GPU load with lower resolution video streams).
    if (WMUtils::isRunningWayland() && !WMUtils::isGpuSlow()) {
        recommendedFullScreenMode = WindowMode::WM_FULLSCREEN_DESKTOP;
    }
    else {
        recommendedFullScreenMode = WindowMode::WM_FULLSCREEN;
    }
#endif

    width = settings.value(SER_WIDTH, 1920).toInt();
    height = settings.value(SER_HEIGHT, 1080).toInt();
    fps = settings.value(SER_FPS, 60).toInt();
    enableYUV444 = settings.value(SER_YUV444, false).toBool();
    bitrateKbps = settings.value(SER_BITRATE, getDefaultBitrate(width, height, fps, enableYUV444)).toInt();
    unlockBitrate = settings.value(SER_UNLOCK_BITRATE, false).toBool();
    autoAdjustBitrate = settings.value(SER_AUTOADJUSTBITRATE, true).toBool();
    enableVsync = settings.value(SER_VSYNC, true).toBool();
    gameOptimizations = settings.value(SER_GAMEOPTS, true).toBool();
    playAudioOnHost = settings.value(SER_HOSTAUDIO, false).toBool();
    multiController = settings.value(SER_MULTICONT, true).toBool();
    enableMdns = settings.value(SER_MDNS, true).toBool();
    quitAppAfter = settings.value(SER_QUITAPPAFTER, false).toBool();
    absoluteMouseMode = settings.value(SER_ABSMOUSEMODE, false).toBool();
    absoluteTouchMode = settings.value(SER_ABSTOUCHMODE, true).toBool();
    framePacing = settings.value(SER_FRAMEPACING, false).toBool();
    connectionWarnings = settings.value(SER_CONNWARNINGS, true).toBool();
    configurationWarnings = settings.value(SER_CONFWARNINGS, true).toBool();
    richPresence = settings.value(SER_RICHPRESENCE, true).toBool();
    gamepadMouse = settings.value(SER_GAMEPADMOUSE, true).toBool();
    detectNetworkBlocking = settings.value(SER_DETECTNETBLOCKING, true).toBool();
    showPerformanceOverlay = settings.value(SER_SHOWPERFOVERLAY, false).toBool();
    packetSize = settings.value(SER_PACKETSIZE, 0).toInt();
    swapMouseButtons = settings.value(SER_SWAPMOUSEBUTTONS, false).toBool();
    muteOnFocusLoss = settings.value(SER_MUTEONFOCUSLOSS, false).toBool();
    backgroundGamepad = settings.value(SER_BACKGROUNDGAMEPAD, false).toBool();
    reverseScrollDirection = settings.value(SER_REVERSESCROLL, false).toBool();
    swapFaceButtons = settings.value(SER_SWAPFACEBUTTONS, false).toBool();
    keepAwake = settings.value(SER_KEEPAWAKE, true).toBool();
    enableHdr = settings.value(SER_HDR, false).toBool();
    captureSysKeysMode = static_cast<CaptureSysKeysMode>(settings.value(SER_CAPTURESYSKEYS,
                                                         static_cast<int>(CaptureSysKeysMode::CSK_OFF)).toInt());
    audioConfig = static_cast<AudioConfig>(settings.value(SER_AUDIOCFG,
                                                  static_cast<int>(AudioConfig::AC_STEREO)).toInt());
    videoCodecConfig = static_cast<VideoCodecConfig>(settings.value(SER_VIDEOCFG,
                                                  static_cast<int>(VideoCodecConfig::VCC_AUTO)).toInt());
    videoDecoderSelection = static_cast<VideoDecoderSelection>(settings.value(SER_VIDEODEC,
                                                  static_cast<int>(VideoDecoderSelection::VDS_AUTO)).toInt());
    rendererSelection = static_cast<RendererSelection>(settings.value(SER_RENDERER,
                                                  static_cast<int>(RendererSelection::RS_AUTO)).toInt());
    windowMode = static_cast<WindowMode>(settings.value(SER_WINDOWMODE,
                                                        // Try to load from the old preference value too
                                                        static_cast<int>(settings.value(SER_FULLSCREEN, true).toBool() ?
                                                                             recommendedFullScreenMode : WindowMode::WM_WINDOWED)).toInt());
    uiDisplayMode = static_cast<UIDisplayMode>(settings.value(SER_UIDISPLAYMODE,
                                               static_cast<int>(settings.value(SER_STARTWINDOWED, true).toBool() ? UIDisplayMode::UI_WINDOWED
                                                                                                                 : UIDisplayMode::UI_MAXIMIZED)).toInt());
    uiTheme = settings.value(SER_UITHEME, UI_THEME_DARK).toInt() == UI_THEME_LIGHT ? UI_THEME_LIGHT : UI_THEME_DARK;
    if (!LocalShortcuts::load(settings, localShortcutKeys)) {
        qWarning() << "Invalid local shortcut configuration; using defaults";
    }

    language = static_cast<Language>(settings.value(SER_LANGUAGE,
                                                    static_cast<int>(Language::LANG_AUTO)).toInt());


    // Perform default settings updates as required based on last default version
    if (defaultVer < 1) {
#ifdef Q_OS_DARWIN
        // Update window mode setting on macOS from full-screen (old default) to borderless windowed (new default)
        if (windowMode == WindowMode::WM_FULLSCREEN) {
            windowMode = WindowMode::WM_FULLSCREEN_DESKTOP;
        }
#endif
    }
    if (defaultVer < 2) {
        if (windowMode == WindowMode::WM_FULLSCREEN && WMUtils::isRunningWayland() && !WMUtils::isGpuSlow()) {
            windowMode = WindowMode::WM_FULLSCREEN_DESKTOP;
        }
    }

    // Fixup VCC value to the new settings format with codec and HDR separate
    if (videoCodecConfig == VCC_FORCE_HEVC_HDR_DEPRECATED) {
        videoCodecConfig = VCC_AUTO;
        enableHdr = true;
    }

    const QString profile = settings.value("sessionprofile").toString();
    if (storedProfiles(settings).contains(profile)) {
        const QVariantMap values = settings.value("sessionprofiles/" + profile).toMap();
        if (validSessionProfile(values)) applySessionProfileValues(values);
    }
}

bool StreamingPreferences::retranslate()
{
    static QTranslator* translator = nullptr;

#if QT_VERSION < QT_VERSION_CHECK(5, 10, 0)
    if (m_QmlEngine != nullptr) {
        // Dynamic retranslation is not supported until Qt 5.10
        return false;
    }
#endif

    QTranslator* newTranslator = new QTranslator();
    QString languageSuffix = getSuffixFromLanguage(language);

    // Remove the old translator, even if we can't load a new one.
    // Otherwise we'll be stuck with the old translated values instead
    // of defaulting to English.
    if (translator != nullptr) {
        QCoreApplication::removeTranslator(translator);
        delete translator;
        translator = nullptr;
    }

    if (newTranslator->load(QString(":/languages/qml_") + languageSuffix)) {
        qInfo() << "Successfully loaded translation for" << languageSuffix;

        translator = newTranslator;
        QCoreApplication::installTranslator(translator);
    }
    else {
        qInfo() << "No translation available for" << languageSuffix;
        delete newTranslator;
    }

    if (m_QmlEngine != nullptr) {
#if QT_VERSION >= QT_VERSION_CHECK(5, 10, 0)
        // This is a dynamic retranslation from the settings page.
        // We have to kick the QML engine into reloading our text.
        m_QmlEngine->retranslate();
#else
        // Unreachable below Qt 5.10 due to the check above
        Q_ASSERT(false);
#endif
    }
    else {
        // This is a translation from a non-QML context, which means
        // it is probably app startup. There's nothing to refresh.
    }

    emit localShortcutsChanged();
    emit sessionProfilesChanged();
    return true;
}

QString StreamingPreferences::getSuffixFromLanguage(StreamingPreferences::Language lang)
{
    switch (lang)
    {
    case LANG_DE:
        return "de";
    case LANG_EN:
        return "en";
    case LANG_FR:
        return "fr";
    case LANG_ZH_CN:
        return "zh_CN";
    case LANG_NB_NO:
        return "nb_NO";
    case LANG_RU:
        return "ru";
    case LANG_ES:
        return "es";
    case LANG_JA:
        return "ja";
    case LANG_VI:
        return "vi";
    case LANG_TH:
        return "th";
    case LANG_KO:
        return "ko";
    case LANG_HU:
        return "hu";
    case LANG_NL:
        return "nl";
    case LANG_SV:
        return "sv";
    case LANG_TR:
        return "tr";
    case LANG_UK:
        return "uk";
    case LANG_ZH_TW:
        return "zh_TW";
    case LANG_PT:
        return "pt";
    case LANG_PT_BR:
        return "pt_BR";
    case LANG_EL:
        return "el";
    case LANG_IT:
        return "it";
    case LANG_HI:
        return "hi";
    case LANG_PL:
        return "pl";
    case LANG_CS:
        return "cs";
    case LANG_HE:
        return "he";
    case LANG_CKB:
        return "ckb";
    case LANG_LT:
        return "lt";
    case LANG_ET:
        return "et";
    case LANG_BG:
        return "bg";
    case LANG_EO:
        return "eo";
    case LANG_TA:
        return "ta";
    case LANG_AUTO:
    default:
        return QLocale::system().name();
    }
}

void StreamingPreferences::save()
{
    QSettings settings;

    settings.setValue(SER_WIDTH, width);
    settings.setValue(SER_HEIGHT, height);
    settings.setValue(SER_FPS, fps);
    settings.setValue(SER_BITRATE, bitrateKbps);
    settings.setValue(SER_UNLOCK_BITRATE, unlockBitrate);
    settings.setValue(SER_AUTOADJUSTBITRATE, autoAdjustBitrate);
    settings.setValue(SER_VSYNC, enableVsync);
    settings.setValue(SER_GAMEOPTS, gameOptimizations);
    settings.setValue(SER_HOSTAUDIO, playAudioOnHost);
    settings.setValue(SER_MULTICONT, multiController);
    settings.setValue(SER_MDNS, enableMdns);
    settings.setValue(SER_QUITAPPAFTER, quitAppAfter);
    settings.setValue(SER_ABSMOUSEMODE, absoluteMouseMode);
    settings.setValue(SER_ABSTOUCHMODE, absoluteTouchMode);
    settings.setValue(SER_FRAMEPACING, framePacing);
    settings.setValue(SER_CONNWARNINGS, connectionWarnings);
    settings.setValue(SER_CONFWARNINGS, configurationWarnings);
    settings.setValue(SER_RICHPRESENCE, richPresence);
    settings.setValue(SER_GAMEPADMOUSE, gamepadMouse);
    settings.setValue(SER_PACKETSIZE, packetSize);
    settings.setValue(SER_DETECTNETBLOCKING, detectNetworkBlocking);
    settings.setValue(SER_SHOWPERFOVERLAY, showPerformanceOverlay);
    settings.setValue(SER_AUDIOCFG, static_cast<int>(audioConfig));
    settings.setValue(SER_HDR, enableHdr);
    settings.setValue(SER_YUV444, enableYUV444);
    settings.setValue(SER_VIDEOCFG, static_cast<int>(videoCodecConfig));
    settings.setValue(SER_VIDEODEC, static_cast<int>(videoDecoderSelection));
    settings.setValue(SER_RENDERER, static_cast<int>(rendererSelection));
    settings.setValue(SER_WINDOWMODE, static_cast<int>(windowMode));
    settings.setValue(SER_UIDISPLAYMODE, static_cast<int>(uiDisplayMode));
    settings.setValue(SER_UITHEME, static_cast<int>(uiTheme));
    settings.setValue(SER_LANGUAGE, static_cast<int>(language));
    settings.setValue(SER_DEFAULTVER, CURRENT_DEFAULT_VER);
    settings.setValue(SER_SWAPMOUSEBUTTONS, swapMouseButtons);
    settings.setValue(SER_MUTEONFOCUSLOSS, muteOnFocusLoss);
    settings.setValue(SER_BACKGROUNDGAMEPAD, backgroundGamepad);
    settings.setValue(SER_REVERSESCROLL, reverseScrollDirection);
    settings.setValue(SER_SWAPFACEBUTTONS, swapFaceButtons);
    settings.setValue(SER_CAPTURESYSKEYS, captureSysKeysMode);
    settings.setValue(SER_KEEPAWAKE, keepAwake);

    const QString profile = settings.value("sessionprofile").toString();
    const QVariantMap values = sessionPreferencesSnapshot();
    if (storedProfiles(settings).contains(profile) && validSessionProfile(values)) {
        settings.setValue("sessionprofiles/" + profile, values);
    }
}

int StreamingPreferences::getDefaultBitrate(int width, int height, int fps, bool yuv444)
{
    // Don't scale bitrate linearly beyond 60 FPS. It's definitely not a linear
    // bitrate increase for frame rate once we get to values that high.
    float frameRateFactor = (fps <= 60 ? fps : (qSqrt(fps / 60.f) * 60.f)) / 30.f;

    // TODO: Collect some empirical data to see if these defaults make sense.
    // We're just using the values that the Shield used, as we have for years.
    static const struct resTable {
        int pixels;
        int factor;
    } resTable[] {
        { 640 * 360, 1 },
        { 854 * 480, 2 },
        { 1280 * 720, 5 },
        { 1920 * 1080, 10 },
        { 2560 * 1440, 20 },
        { 3840 * 2160, 40 },
        { -1, -1 },
    };

    // Calculate the resolution factor by linear interpolation of the resolution table
    float resolutionFactor;
    int pixels = width * height;
    for (int i = 0;; i++) {
        if (pixels == resTable[i].pixels) {
            // We can bail immediately for exact matches
            resolutionFactor = resTable[i].factor;
            break;
        }
        else if (pixels < resTable[i].pixels) {
            if (i == 0) {
                // Never go below the lowest resolution entry
                resolutionFactor = resTable[i].factor;
            }
            else {
                // Interpolate between the entry greater than the chosen resolution (i) and the entry less than the chosen resolution (i-1)
                resolutionFactor = ((float)(pixels - resTable[i-1].pixels) / (resTable[i].pixels - resTable[i-1].pixels)) * (resTable[i].factor - resTable[i-1].factor) + resTable[i-1].factor;
            }
            break;
        }
        else if (resTable[i].pixels == -1) {
            // Never go above the highest resolution entry
            resolutionFactor = resTable[i-1].factor;
            break;
        }
    }

    if (yuv444) {
        // This is rough estimation based on the fact that 4:4:4 doubles the amount of raw YUV data compared to 4:2:0
        resolutionFactor *= 2;
    }

    return qRound(resolutionFactor * frameRateFactor) * 1000;
}

QVariantList StreamingPreferences::localShortcuts() const
{
    QVariantList actions;
    const auto names = LocalShortcuts::actionNames();
    const auto labels = LocalShortcuts::labels();
    const auto defaults = LocalShortcuts::defaults();
    for (int index = 0; index < names.size(); index++) {
        actions.append(QVariantMap{{"name", names[index]}, {"label", labels[index]},
                                   {"key", localShortcutKeys.value(index)},
                                   {"defaultKey", defaults[index]},
                                   {"editable", index != 0 && index != 1 && index != 11 && index != 13}});
    }
    return actions;
}

bool StreamingPreferences::setLocalShortcuts(const QVariantList& keys)
{
    const auto defaults = LocalShortcuts::defaults();
    const auto names = LocalShortcuts::actionNames();
    if (keys.size() != defaults.size()) return false;
    QMap<QString, QString> overrides;
    for (int index = 0; index < keys.size(); index++) {
        if (keys[index].toString() != defaults[index]) overrides.insert(names[index], keys[index].toString());
    }
    QStringList resolved;
    if (!LocalShortcuts::resolve(overrides, resolved)) return false;
    QSettings settings;
    settings.beginGroup("localshortcuts");
    settings.remove("");
    for (auto entry = overrides.cbegin(); entry != overrides.cend(); ++entry) settings.setValue(entry.key(), entry.value());
    settings.endGroup();
    settings.sync();
    if (settings.status() != QSettings::NoError) return false;
    localShortcutKeys = resolved;
    emit localShortcutsChanged();
    return true;
}

bool StreamingPreferences::resetLocalShortcuts()
{
    QVariantList keys;
    for (const auto& key : LocalShortcuts::defaults()) keys.append(key);
    return setLocalShortcuts(keys);
}

QVariantMap StreamingPreferences::sessionPreferencesSnapshot() const
{
    return {{"width", width}, {"height", height}, {"fps", fps},
            {"bitrate", bitrateKbps}, {"videocfg", static_cast<int>(videoCodecConfig)},
            {"videodec", static_cast<int>(videoDecoderSelection)},
            {"hdr", enableHdr}, {"yuv444", enableYUV444},
            {"vsync", enableVsync}, {"framepacing", framePacing},
            {"audiocfg", static_cast<int>(audioConfig)},
            {"windowmode", static_cast<int>(windowMode)}};
}

bool StreamingPreferences::validSessionProfile(const QVariantMap& values)
{
    const QMap<QString, QPair<int, int>> ranges{
        {"width", {1, 16384}}, {"height", {1, 16384}}, {"fps", {10, 480}},
        {"bitrate", {500, 500000}}, {"videocfg", {0, 4}}, {"videodec", {0, 2}},
        {"audiocfg", {0, 2}}, {"windowmode", {0, 2}}};
    if (values.size() != 12) return false;
    const QRegularExpression decimal("^[0-9]+$");
    for (auto field = ranges.cbegin(); field != ranges.cend(); ++field) {
        const auto value = values.value(field.key());
        bool ok;
        const int number = value.toString().toInt(&ok);
        if (value.userType() == QMetaType::Bool || !ok || !decimal.match(value.toString()).hasMatch() ||
                number < field->first || number > field->second) return false;
    }
    if (values.value("videocfg").toInt() == VCC_FORCE_HEVC_HDR_DEPRECATED) return false;
    for (const auto& field : {"hdr", "yuv444", "vsync", "framepacing"}) {
        if (values.value(field).userType() != QMetaType::Bool) return false;
    }
    return true;
}

QString StreamingPreferences::sessionProfile() const
{
    const QSettings settings;
    const auto name = settings.value("sessionprofile").toString();
    return storedProfiles(settings).contains(name) ? name : QString();
}

QVariantList StreamingPreferences::sessionProfiles() const
{
    QVariantList profiles;
    for (const auto& profile : storedProfiles(QSettings())) {
        profiles.append(QVariantMap{{"key", profile}, {"name", sessionProfileTitle(profile)}});
    }
    return profiles;
}

QString StreamingPreferences::sessionProfileTitle(QString name) const
{
    if (name.isEmpty()) return QCoreApplication::translate("SettingsView", "Current settings");
    const QString title = QSettings().value("sessionprofilenames/" + name).toString();
    if (!title.isEmpty()) return title;
    const QString builtIn = builtInProfileName(name);
    return builtIn.isEmpty() ? name : builtIn;
}

bool StreamingPreferences::validSessionProfileTitle(QString name, QString title) const
{
    title = title.simplified();
    if (title.isEmpty() || title.size() > MaximumProfileNameLength) return false;
    if (title.compare(sessionProfileTitle(QString()), Qt::CaseInsensitive) == 0) return false;
    for (const auto& profile : storedProfiles(QSettings())) {
        if (profile != name && title.compare(sessionProfileTitle(profile), Qt::CaseInsensitive) == 0) return false;
    }
    return true;
}

bool StreamingPreferences::createSessionProfile(QString title, QVariantMap values)
{
    if (!validSessionProfileTitle(QString(), title) || !validSessionProfile(values)) return false;
    save();
    const QString name = QUuid::createUuid().toString(QUuid::Id128);
    if (!storeProfileSettings({{"sessionprofilelist", storedProfiles(QSettings()) << name},
                               {"sessionprofilenames/" + name, title.simplified()},
                               {"sessionprofiles/" + name, values},
                               {"sessionprofile", name}})) return false;
    applySessionProfileValues(values);
    save();
    emit sessionProfilesChanged();
    emit sessionProfileChanged();
    return true;
}

bool StreamingPreferences::renameSessionProfile(QString name, QString title)
{
    if (!storedProfiles(QSettings()).contains(name) || !validSessionProfileTitle(name, title)) return false;
    title = title.simplified();
    if (title == sessionProfileTitle(name)) return true;
    const QVariant stored = title == builtInProfileName(name) ? QVariant() : QVariant(title);
    if (!storeProfileSettings({{"sessionprofilenames/" + name, stored}})) return false;
    emit sessionProfilesChanged();
    return true;
}

bool StreamingPreferences::deleteSessionProfile(QString name)
{
    auto profiles = storedProfiles(QSettings());
    if (!profiles.removeOne(name)) return false;
    const bool selected = name == sessionProfile();
    QVariantMap changes{{"sessionprofilelist", profiles},
                        {"sessionprofilenames/" + name, QVariant()},
                        {"sessionprofiles/" + name, QVariant()}};
    if (selected) changes["sessionprofile"] = QString();
    if (!storeProfileSettings(changes)) return false;
    if (selected) save();
    emit sessionProfilesChanged();
    if (selected) emit sessionProfileChanged();
    return true;
}

bool StreamingPreferences::selectSessionProfile(QString name)
{
    if (!name.isEmpty() && !storedProfiles(QSettings()).contains(name)) return false;
    save();
    QVariantMap values;
    if (!name.isEmpty()) {
        values = sessionProfileValues(name);
        if (!validSessionProfile(values)) return false;
    }
    if (!storeProfileSettings({{"sessionprofile", name}})) return false;
    if (!values.isEmpty()) {
        applySessionProfileValues(values);
        save();
    }
    emit sessionProfileChanged();
    return true;
}

void StreamingPreferences::applySessionProfileValues(const QVariantMap& values)
{
    width = values.value("width").toInt();
    height = values.value("height").toInt();
    fps = values.value("fps").toInt();
    bitrateKbps = values.value("bitrate").toInt();
    videoCodecConfig = static_cast<VideoCodecConfig>(values.value("videocfg").toInt());
    videoDecoderSelection = static_cast<VideoDecoderSelection>(values.value("videodec").toInt());
    enableHdr = values.value("hdr").toBool();
    enableYUV444 = values.value("yuv444").toBool();
    enableVsync = values.value("vsync").toBool();
    framePacing = values.value("framepacing").toBool();
    audioConfig = static_cast<AudioConfig>(values.value("audiocfg").toInt());
    windowMode = static_cast<WindowMode>(values.value("windowmode").toInt());
    emit displayModeChanged();
    emit bitrateChanged();
    emit videoCodecConfigChanged();
    emit videoDecoderSelectionChanged();
    emit enableHdrChanged();
    emit enableYUV444Changed();
    emit enableVsyncChanged();
    emit framePacingChanged();
    emit audioConfigChanged();
    emit windowModeChanged();
}

QVariantMap StreamingPreferences::sessionProfileDefaults(QString name) const
{
    if (!storedProfiles(QSettings()).contains(name)) return {};
    auto values = sessionPreferencesSnapshot();
    if (name == QLatin1String("programming")) {
        values["fps"] = 60;
        values["hdr"] = false;
        values["yuv444"] = false;
        values["videocfg"] = static_cast<int>(VCC_AUTO);
        values["bitrate"] = getDefaultBitrate(width, height, 60, false);
    }
    return values;
}

QVariantMap StreamingPreferences::sessionProfileValues(QString name) const
{
    if (!storedProfiles(QSettings()).contains(name)) return {};
    if (name == sessionProfile() && validSessionProfile(sessionPreferencesSnapshot())) return sessionPreferencesSnapshot();
    const QVariant stored = QSettings().value("sessionprofiles/" + name);
    if (stored.isValid() && validSessionProfile(stored.toMap())) return stored.toMap();
    return sessionProfileDefaults(name);
}

bool StreamingPreferences::saveSessionProfile(QString name, QVariantMap values)
{
    if (!storedProfiles(QSettings()).contains(name) || !validSessionProfile(values)) return false;
    if (!storeProfileSettings({{"sessionprofiles/" + name, values}})) return false;
    if (name == sessionProfile()) {
        applySessionProfileValues(values);
        save();
    }
    emit sessionProfileChanged();
    return true;
}

std::unique_ptr<StreamingPreferences> StreamingPreferences::createSessionPreferences() const
{
    auto snapshot = std::unique_ptr<StreamingPreferences>(new StreamingPreferences(nullptr));
    for (int index = QObject::staticMetaObject.propertyCount(); index < staticMetaObject.propertyCount(); index++) {
        const QMetaProperty property = staticMetaObject.property(index);
        if (property.isWritable()) property.write(snapshot.get(), property.read(this));
    }
    snapshot->recommendedFullScreenMode = recommendedFullScreenMode;
    snapshot->localShortcutKeys = localShortcutKeys;
    snapshot->packetSize = packetSize;
    return snapshot;
}
