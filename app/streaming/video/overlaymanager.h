#pragma once

#include <QByteArray>
#include <QHash>
#include <QMutex>
#include <QString>
#include <QStringList>

#include <atomic>
#include <string>

#include "SDL_compat.h"
#include <SDL_ttf.h>

#include "commandpanel.h"

namespace Overlay {

enum OverlayType {
    OverlayDebug,
    OverlayStatusUpdate,
    OverlayMax
};

class IOverlayRenderer
{
public:
    virtual ~IOverlayRenderer() = default;

    virtual void notifyOverlayUpdated(OverlayType type) = 0;
};

class OverlayManager
{
public:
    OverlayManager();
    ~OverlayManager();

    bool isOverlayEnabled(OverlayType type);
    std::string getOverlayText(OverlayType type);
    void updateOverlayText(OverlayType type, const char* text);
    void setOverlayState(OverlayType type, bool enabled);
    SDL_Color getOverlayColor(OverlayType type);
    int getOverlayFontSize(OverlayType type);
    SDL_Surface* getUpdatedOverlaySurface(OverlayType type);

    void setOverlayRenderer(IOverlayRenderer* renderer);
    void prepareCommandPanel(const CommandPanel& panel);
    void fitCommandPanel(const QSize& outputSize, qreal pixelRatio);
    bool setCommandPanelVisible(bool visible);
    bool isCommandPanelVisible() const;
    void prepareNotifications(const QStringList& texts);
    void showNotification(const QString& text, Uint32 now = SDL_GetTicks());
    void expireNotification(Uint32 now = SDL_GetTicks());
    int notificationTimeout(int maximum, Uint32 now = SDL_GetTicks());

private:
    bool isNoticeShownLocked(OverlayType type) const;
    const char* getOverlayTextLocked(OverlayType type) const;
    void notifyOverlayUpdatedLocked(OverlayType type);
    SDL_Surface* RenderTextOutlinedWrapped(TTF_Font* font, const char* text, SDL_Color textColor, SDL_Color outlineColor, int outlineWidth, int wrapWidth);

    struct {
        std::atomic<bool> enabled {false};
        int fontSize = 0;
        SDL_Color color = {};
        char text[1024] = {};

        TTF_Font* font = nullptr;
        SDL_Surface* surface = nullptr;
    } m_Overlays[OverlayMax];
    IOverlayRenderer* m_Renderer;
    QByteArray m_FontData;
    std::atomic<bool> m_NotificationActive {false};
    std::atomic<bool> m_CommandPanelActive {false};
    char m_CommandPanelText[1024] = {};
    CommandPanel m_CommandPanel;
    qreal m_CommandPanelScale = 1;
    SDL_Surface* m_CommandPanelSurface = nullptr;
    Uint32 m_NotificationDeadline = 0;
    char m_NotificationText[1024] = {};
    QHash<QString, SDL_Surface*> m_NotificationSurfaces;

    // Not recursive, and held while the renderer is notified. Renderers may only
    // call isOverlayEnabled() and getUpdatedOverlaySurface() from that callback.
    QMutex m_OverlayLock;
};

}
