#include "overlaymanager.h"
#include "path.h"

#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QTextDocument>
#include <QTextCursor>
#include <QtMath>
#include <cstring>

namespace {
SDL_Surface* renderNotification(const char* text)
{
    QTextDocument document;
    QFont font = QGuiApplication::font();
    font.setPixelSize(24);
    document.setDefaultFont(font);
    document.setPlainText(QString::fromUtf8(text));
    QTextCursor cursor(&document);
    cursor.select(QTextCursor::Document);
    QTextCharFormat format;
    format.setForeground(QColor(238, 238, 238));
    format.setTextOutline(QPen(Qt::black, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    cursor.mergeCharFormat(format);
    document.setTextWidth(1024);
    const int width = qBound(8, qCeil(document.idealWidth()), 1024);
    document.setTextWidth(width);
    const int height = qMax(1, qCeil(document.size().height()));
    if (height > 2048) return nullptr;
    QImage image(width, height, QImage::Format_ARGB32);
    if (image.isNull()) return nullptr;
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);
    document.drawContents(&painter);
    format.setTextOutline(QPen(Qt::NoPen));
    cursor.mergeCharFormat(format);
    document.drawContents(&painter);
    painter.end();
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) return nullptr;
    for (int row = 0; row < height; row++) {
        memcpy(static_cast<char*>(surface->pixels) + row * surface->pitch, image.constScanLine(row), width * 4);
    }
    SDL_SetSurfaceBlendMode(surface, SDL_BLENDMODE_BLEND);
    return surface;
}
}

using namespace Overlay;

OverlayManager::OverlayManager() :
    m_Renderer(nullptr),
    m_FontData(Path::readDataFile("ModeSeven.ttf"))
{
    m_Overlays[OverlayType::OverlayDebug].color = {0xD0, 0xD0, 0x00, 0xFF};
    m_Overlays[OverlayType::OverlayDebug].fontSize = 20;

    m_Overlays[OverlayType::OverlayStatusUpdate].color = {0xCC, 0x00, 0x00, 0xFF};
    m_Overlays[OverlayType::OverlayStatusUpdate].fontSize = 36;

    // While TTF will usually not be initialized here, it is valid for that not to
    // be the case, since Session destruction is deferred and could overlap with
    // the lifetime of a new Session object.
    //SDL_assert(TTF_WasInit() == 0);

    if (TTF_Init() != 0) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                    "TTF_Init() failed: %s",
                    TTF_GetError());
        return;
    }
}

OverlayManager::~OverlayManager()
{
    SDL_FreeSurface(m_CommandPanelSurface);
    for (SDL_Surface* surface : std::as_const(m_NotificationSurfaces)) SDL_FreeSurface(surface);
    for (int i = 0; i < OverlayType::OverlayMax; i++) {
        if (m_Overlays[i].surface != nullptr) {
            SDL_FreeSurface(m_Overlays[i].surface);
        }
        if (m_Overlays[i].font != nullptr) {
            TTF_CloseFont(m_Overlays[i].font);
        }
    }

    TTF_Quit();

    // For similar reasons to the comment in the constructor, this will usually,
    // but not always, deinitialize TTF. In the cases where Session objects overlap
    // in lifetime, there may be an additional reference on TTF for the new Session
    // that means it will not be cleaned up here.
    //SDL_assert(TTF_WasInit() == 0);
}

bool OverlayManager::isOverlayEnabled(OverlayType type)
{
    return m_Overlays[type].enabled.load(std::memory_order_acquire) ||
            (type == OverlayStatusUpdate && (m_NotificationActive.load() || m_CommandPanelActive.load()));
}

// Returns whether a notification or the command panel is shown in place of the overlay's own text.
// m_OverlayLock must be held.
bool OverlayManager::isNoticeShownLocked(OverlayType type) const
{
    return type == OverlayStatusUpdate && !m_Overlays[type].enabled.load(std::memory_order_relaxed) &&
            (m_NotificationActive.load() || m_CommandPanelActive.load());
}

// m_OverlayLock must be held
const char* OverlayManager::getOverlayTextLocked(OverlayType type) const
{
    if (isNoticeShownLocked(type)) {
        return m_CommandPanelActive.load() ? m_CommandPanelText : m_NotificationText;
    }
    return m_Overlays[type].text;
}

std::string OverlayManager::getOverlayText(OverlayType type)
{
    QMutexLocker lock(&m_OverlayLock);
    return getOverlayTextLocked(type);
}

void OverlayManager::updateOverlayText(OverlayType type, const char* text)
{
    QMutexLocker lock(&m_OverlayLock);
    SDL_utf8strlcpy(m_Overlays[type].text, text, sizeof(m_Overlays[0].text));

    // Only update the overlay state if it's enabled. If it's not enabled,
    // the renderer has already been notified by setOverlayState().
    if (m_Overlays[type].enabled.load(std::memory_order_relaxed)) {
        notifyOverlayUpdatedLocked(type);
    }
}

int OverlayManager::getOverlayFontSize(OverlayType type)
{
    QMutexLocker lock(&m_OverlayLock);
    return isNoticeShownLocked(type) ? 24 : m_Overlays[type].fontSize;
}

SDL_Surface* OverlayManager::getUpdatedOverlaySurface(OverlayType type)
{
    // If a new surface is available, return it. If not, return nullptr.
    // Caller must free the surface on success.
    return (SDL_Surface*)SDL_AtomicSetPtr((void**)&m_Overlays[type].surface, nullptr);
}

void OverlayManager::setOverlayState(OverlayType type, bool enabled)
{
    QMutexLocker lock(&m_OverlayLock);
    if (type == OverlayStatusUpdate && enabled) m_CommandPanelActive.store(false);
    bool stateChanged = m_Overlays[type].enabled.load(std::memory_order_relaxed) != enabled;

    m_Overlays[type].enabled.store(enabled, std::memory_order_release);

    if (stateChanged) {
        if (!enabled) {
            // Set the text to empty string on disable
            m_Overlays[type].text[0] = 0;
        }

        notifyOverlayUpdatedLocked(type);
    }
}

SDL_Color OverlayManager::getOverlayColor(OverlayType type)
{
    QMutexLocker lock(&m_OverlayLock);
    if (isNoticeShownLocked(type)) return {0xEE, 0xEE, 0xEE, 0xFF};
    return m_Overlays[type].color;
}

void OverlayManager::setOverlayRenderer(IOverlayRenderer* renderer)
{
    QMutexLocker lock(&m_OverlayLock);
    m_Renderer = renderer;

    if (m_Renderer != nullptr) {
        // Notify the new renderer of any overlays that are already enabled,
        // including a notification or the command panel
        for (int i = 0; i < OverlayType::OverlayMax; i++) {
            if (isOverlayEnabled((OverlayType)i) && getOverlayTextLocked((OverlayType)i)[0] != '\0') {
                notifyOverlayUpdatedLocked((OverlayType)i);
            }
        }
    }
}

void OverlayManager::prepareCommandPanel(const CommandPanel& panel)
{
    QMutexLocker lock(&m_OverlayLock);
    SDL_FreeSurface(m_CommandPanelSurface);
    m_CommandPanelSurface = nullptr;
    const auto utf8 = panel.toText().toUtf8();
    if (utf8.size() >= int(sizeof(m_CommandPanelText))) return;
    SDL_utf8strlcpy(m_CommandPanelText, utf8.constData(), sizeof(m_CommandPanelText));
    m_CommandPanel = panel;
    m_CommandPanelScale = 1;
    m_CommandPanelSurface = renderCommandPanel(panel, m_CommandPanelScale);
}

void OverlayManager::fitCommandPanel(const QSize& outputSize, qreal pixelRatio)
{
    if (!m_CommandPanelSurface) return;
    const qreal scale = commandPanelScale(m_CommandPanel, outputSize, pixelRatio);
    if (qFuzzyCompare(scale, m_CommandPanelScale)) return;
    SDL_Surface* surface = renderCommandPanel(m_CommandPanel, scale);
    if (!surface) return;
    QMutexLocker lock(&m_OverlayLock);
    SDL_FreeSurface(m_CommandPanelSurface);
    m_CommandPanelSurface = surface;
    m_CommandPanelScale = scale;
}

bool OverlayManager::isCommandPanelVisible() const
{
    return m_CommandPanelActive.load();
}

bool OverlayManager::setCommandPanelVisible(bool visible)
{
    QMutexLocker lock(&m_OverlayLock);
    visible = visible && m_Renderer && m_CommandPanelSurface &&
            !m_Overlays[OverlayStatusUpdate].enabled.load(std::memory_order_relaxed);
    if (visible != m_CommandPanelActive.exchange(visible)) {
        notifyOverlayUpdatedLocked(OverlayStatusUpdate);
    }
    return visible;
}

void OverlayManager::prepareNotifications(const QStringList& texts)
{
    QMutexLocker lock(&m_OverlayLock);
    for (SDL_Surface* surface : std::as_const(m_NotificationSurfaces)) SDL_FreeSurface(surface);
    m_NotificationSurfaces.clear();
    for (const auto& text : texts.mid(0, 16)) {
        if (m_NotificationSurfaces.contains(text)) continue;
        SDL_Surface* surface = renderNotification(text.toUtf8().constData());
        if (surface) m_NotificationSurfaces.insert(text, surface);
    }
}

// m_OverlayLock must be held
void OverlayManager::notifyOverlayUpdatedLocked(OverlayType type)
{
    if (m_Renderer == nullptr) {
        return;
    }

    SDL_Surface* surface = nullptr;
    if (isNoticeShownLocked(type)) {
        const char* text = getOverlayTextLocked(type);
        SDL_Surface* cached = m_CommandPanelActive.load() ?
                    m_CommandPanelSurface : m_NotificationSurfaces.value(QString::fromUtf8(text), nullptr);
        surface = cached ? SDL_DuplicateSurface(cached) : renderNotification(text);
    }
    else if (m_Overlays[type].enabled.load(std::memory_order_relaxed)) {
        // Construct the required font to render the overlay
        if (m_Overlays[type].font == nullptr) {
            if (m_FontData.isEmpty()) {
                SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                             "SDL overlay font failed to load");
                return;
            }

            // m_FontData must stay around until the font is closed
            m_Overlays[type].font = TTF_OpenFontRW(SDL_RWFromConstMem(m_FontData.constData(), m_FontData.size()),
                                                   1,
                                                   m_Overlays[type].fontSize);
            if (m_Overlays[type].font == nullptr) {
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION,
                            "TTF_OpenFont() failed: %s",
                            TTF_GetError());

                // Can't proceed without a font
                return;
            }
        }

        // The _Wrapped variant is required for line breaks to work
        surface = RenderTextOutlinedWrapped(m_Overlays[type].font,
                                            m_Overlays[type].text,
                                            m_Overlays[type].color,
                                            {0, 0, 0, 255},
                                            4,
                                            1024);
    }

    // Exchange the old surface with the new one
    SDL_Surface* oldSurface = (SDL_Surface*)SDL_AtomicSetPtr((void**)&m_Overlays[type].surface, surface);

    // Notify the renderer
    m_Renderer->notifyOverlayUpdated(type);

    // Free the old surface
    SDL_FreeSurface(oldSurface);
}

void OverlayManager::showNotification(const QString& text, Uint32 now)
{
    QMutexLocker lock(&m_OverlayLock);
    const auto utf8 = text.toUtf8();
    char nextText[sizeof(m_NotificationText)];
    SDL_utf8strlcpy(nextText, utf8.constData(), sizeof(nextText));
    const bool changed = !m_NotificationActive.load() || SDL_strcmp(m_NotificationText, nextText) != 0;
    SDL_utf8strlcpy(m_NotificationText, nextText, sizeof(m_NotificationText));
    m_NotificationDeadline = now + 5000;
    m_NotificationActive.store(true);
    if (changed && !m_Overlays[OverlayStatusUpdate].enabled.load(std::memory_order_relaxed)) {
        notifyOverlayUpdatedLocked(OverlayStatusUpdate);
    }
}

void OverlayManager::expireNotification(Uint32 now)
{
    if (!m_NotificationActive.load()) return;
    QMutexLocker lock(&m_OverlayLock);
    if (!m_NotificationActive.load() || !SDL_TICKS_PASSED(now, m_NotificationDeadline)) return;
    m_NotificationActive.store(false);
    if (!m_Overlays[OverlayStatusUpdate].enabled.load(std::memory_order_relaxed)) {
        notifyOverlayUpdatedLocked(OverlayStatusUpdate);
    }
}

int OverlayManager::notificationTimeout(int maximum, Uint32 now)
{
    if (!m_NotificationActive.load()) return maximum;
    QMutexLocker lock(&m_OverlayLock);
    if (SDL_TICKS_PASSED(now, m_NotificationDeadline)) return 0;
    return qMin(maximum, int(m_NotificationDeadline - now));
}


SDL_Surface* OverlayManager::RenderTextOutlinedWrapped(TTF_Font* font, const char* text, SDL_Color textColor, SDL_Color outlineColor, int outlineWidth, int wrapWidth) {
    if (text == nullptr || text[0] == '\0') {
        return nullptr;
    }

    int oldOutline = TTF_GetFontOutline(font);
    TTF_SetFontOutline(font, outlineWidth);

    // Verify that the string won't require wrapping (which could cause the outline and the text
    // to diverge due to different wrapping positions).
    //
    // FIXME: We do this rather than just disabling wrapping entirely (wrapWidth = 0) because we
    // need further testing to ensure that all renderers can handle non-NPOT overlay textures.
    for (const QString& line : QString(text).split('\n')) {
        int extent, count;
        if (TTF_MeasureUTF8(font, line.toUtf8(), wrapWidth, &extent, &count) == 0 && count < line.size()) {
            // If it requires wrapping, render it without the outline
            TTF_SetFontOutline(font, oldOutline);
            return TTF_RenderUTF8_Blended_Wrapped(font, text, textColor, wrapWidth);
        }
    }

    // Draw text twice, but outline is a bit bigger
    auto outlineSurface = TTF_RenderUTF8_Blended_Wrapped(font, text, outlineColor, wrapWidth);
    TTF_SetFontOutline(font, 0);
    auto textSurface = TTF_RenderUTF8_Blended_Wrapped(font, text, textColor, wrapWidth);
    TTF_SetFontOutline(font, oldOutline);

    if (outlineSurface == nullptr || textSurface == nullptr) {
        SDL_FreeSurface(outlineSurface);
        SDL_FreeSurface(textSurface);
        return nullptr;
    }

    // Merge the texts
    SDL_Rect dst = { outlineWidth, outlineWidth, textSurface->w, textSurface->h };
    SDL_BlitSurface(textSurface, nullptr, outlineSurface, &dst);

    SDL_FreeSurface(textSurface);
    return outlineSurface;
}
