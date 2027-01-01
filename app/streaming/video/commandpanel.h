#pragma once

#include <QSize>
#include <QString>
#include <QVector>

#include "SDL_compat.h"

namespace Overlay {

struct CommandPanelItem {
    QString key;
    QString label;
    bool destructive;
};

struct CommandPanel {
    QString title;
    QString shortcut;
    QVector<CommandPanelItem> items;
    QString closeHint;

    QString toText() const;
};

qreal commandPanelScale(const CommandPanel& panel, const QSize& outputSize, qreal pixelRatio);
SDL_Surface* renderCommandPanel(const CommandPanel& panel, qreal scale);

}
