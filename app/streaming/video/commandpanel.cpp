#include "commandpanel.h"

#include <QFontMetricsF>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QStringList>
#include <QtMath>
#include <cstring>

namespace {
constexpr qreal kReferenceHeight = 1080;
constexpr qreal kMaximumScale = 3;
constexpr qreal kMargin = 24;
constexpr qreal kInset = 12;
constexpr qreal kCardRadius = 18;
constexpr qreal kGroupRadius = 12;
constexpr qreal kHeaderHeight = 62;
constexpr qreal kRowHeight = 48;
constexpr qreal kFooterHeight = 52;
constexpr qreal kRowPadding = 12;
constexpr qreal kSpacing = 14;
constexpr qreal kTitleSpacing = 40;
constexpr qreal kKeySize = 30;
constexpr qreal kMinimumCardWidth = 400;
constexpr int kTitlePixels = 22;
constexpr int kLabelPixels = 20;
constexpr int kKeyPixels = 17;
constexpr int kHintPixels = 16;
constexpr int kShadowReduction = 4;

const QColor kCard(0x2e, 0x2e, 0x32, 0xf5);
const QColor kCardBorder(0xff, 0xff, 0xff, 0x24);
const QColor kGroup(0x3d, 0x3d, 0x41);
const QColor kSeparator(0xff, 0xff, 0xff, 0x14);
const QColor kKey(0x54, 0x54, 0x59);
const QColor kKeyEdge(0x1e, 0x1e, 0x22);
const QColor kForeground(0xff, 0xff, 0xff);
const QColor kDimForeground(0xc0, 0xbf, 0xc4);
const QColor kDestructiveKey(0xc0, 0x1c, 0x28);
const QColor kDestructiveForeground(0xff, 0x93, 0x8c);

QFont panelFont(int pixels, QFont::Weight weight = QFont::Normal)
{
    QFont font = QGuiApplication::font();
    font.setPixelSize(pixels);
    font.setWeight(weight);
    return font;
}

qreal textWidth(const QFont& font, const QString& text)
{
    return QFontMetricsF(font).size(Qt::TextSingleLine, text).width();
}

struct Layout {
    QFont titleFont = panelFont(kTitlePixels, QFont::Bold);
    QFont labelFont = panelFont(kLabelPixels);
    QFont keyFont = panelFont(kKeyPixels, QFont::DemiBold);
    QFont hintFont = panelFont(kHintPixels);
    QString closeKey;
    QString closeLabel;
    qreal closeKeyWidth;
    QRectF card;
    QRectF group;
    bool mirrored;

    explicit Layout(const Overlay::CommandPanel& panel)
    {
        const int separator = panel.closeHint.indexOf(QLatin1String(": "));
        if (separator > 0) closeKey = panel.closeHint.left(separator);
        closeLabel = separator > 0 ? panel.closeHint.mid(separator + 2) : panel.closeHint;
        closeKeyWidth = closeKey.isEmpty() ? 0 : qMax(kKeySize, textWidth(keyFont, closeKey) + 2 * kRowPadding);
        mirrored = panel.title.isRightToLeft();

        qreal width = kMinimumCardWidth;
        width = qMax(width, 2 * (kInset + kRowPadding) + textWidth(titleFont, panel.title) +
                            kTitleSpacing + textWidth(hintFont, panel.shortcut));
        width = qMax(width, 2 * (kInset + kRowPadding) + closeKeyWidth + kSpacing + textWidth(hintFont, closeLabel));
        for (const auto& item : panel.items) {
            width = qMax(width, 2 * (kInset + kRowPadding) + kKeySize + kSpacing + textWidth(labelFont, item.label));
        }
        const qreal groupHeight = kRowHeight * panel.items.size();
        card = QRectF(kMargin, kMargin, qCeil(width), kHeaderHeight + groupHeight + kFooterHeight);
        group = QRectF(card.left() + kInset, card.top() + kHeaderHeight, card.width() - 2 * kInset, groupHeight);
    }

    QSizeF size() const
    {
        return QSizeF(card.width() + 2 * kMargin, card.height() + 2 * kMargin);
    }

    QRectF placed(const QRectF& area) const
    {
        return mirrored ? QRectF(card.left() + card.right() - area.right(), area.top(), area.width(), area.height()) : area;
    }
};

void drawShadow(QPainter& painter, const Layout& layout)
{
    const QSizeF size = layout.size();
    QImage shadow(qCeil(size.width() / kShadowReduction), qCeil(size.height() / kShadowReduction),
                  QImage::Format_ARGB32_Premultiplied);
    if (shadow.isNull()) return;
    shadow.fill(Qt::transparent);
    QPainter shadowPainter(&shadow);
    shadowPainter.setRenderHint(QPainter::Antialiasing);
    shadowPainter.scale(1.0 / kShadowReduction, 1.0 / kShadowReduction);
    shadowPainter.setPen(Qt::NoPen);
    shadowPainter.setBrush(QColor(0, 0, 0, 9));
    for (qreal spread = kMargin - 4; spread > 0; spread -= 2) {
        const QRectF area = layout.card.adjusted(-spread, -spread, spread, spread).translated(0, 4);
        shadowPainter.drawRoundedRect(area, kCardRadius + spread, kCardRadius + spread);
    }
    shadowPainter.end();
    painter.drawImage(QRectF(0, 0, shadow.width() * kShadowReduction, shadow.height() * kShadowReduction), shadow);
}

void drawText(QPainter& painter, const Layout& layout, const QRectF& area, const QFont& font,
              const QColor& color, const QString& text, bool trailing = false)
{
    painter.setFont(font);
    painter.setPen(color);
    const Qt::Alignment side = trailing != layout.mirrored ? Qt::AlignRight : Qt::AlignLeft;
    painter.drawText(layout.placed(area), int(side | Qt::AlignAbsolute | Qt::AlignVCenter | Qt::TextSingleLine), text);
}

void drawKey(QPainter& painter, const Layout& layout, const QRectF& area, const QString& text, const QColor& fill)
{
    const QRectF key = layout.placed(area);
    painter.setPen(Qt::NoPen);
    painter.setBrush(kKeyEdge);
    painter.drawRoundedRect(key.translated(0, 2), 7, 7);
    painter.setBrush(fill);
    painter.drawRoundedRect(key, 7, 7);
    painter.setFont(layout.keyFont);
    painter.setPen(kForeground);
    painter.drawText(key, int(Qt::AlignCenter | Qt::TextSingleLine), text);
}
}

QString Overlay::CommandPanel::toText() const
{
    QStringList lines{title, shortcut};
    for (const auto& item : items) lines.append(item.key + "  " + item.label);
    lines.append(closeHint);
    return lines.join('\n');
}

qreal Overlay::commandPanelScale(const CommandPanel& panel, const QSize& outputSize, qreal pixelRatio)
{
    if (outputSize.isEmpty()) return 1;
    const QSizeF size = Layout(panel).size();
    const qreal preferred = qBound(qreal(1), qMax(pixelRatio, outputSize.height() / kReferenceHeight), kMaximumScale);
    return qMin(preferred, qMin(outputSize.width() / size.width(), outputSize.height() / size.height()));
}

SDL_Surface* Overlay::renderCommandPanel(const CommandPanel& panel, qreal scale)
{
    const Layout layout(panel);
    const QSizeF size = layout.size() * scale;
    QImage image(qMax(1, qFloor(size.width())), qMax(1, qFloor(size.height())), QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) return nullptr;
    image.fill(Qt::transparent);

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.scale(scale, scale);

    drawShadow(painter, layout);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.setPen(Qt::NoPen);
    painter.setBrush(kCard);
    painter.drawRoundedRect(layout.card, kCardRadius, kCardRadius);
    painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
    painter.setPen(QPen(kCardBorder, 1));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(layout.card.adjusted(0.5, 0.5, -0.5, -0.5), kCardRadius, kCardRadius);

    const QRectF header(layout.group.left() + kRowPadding, layout.card.top(),
                        layout.group.width() - 2 * kRowPadding, kHeaderHeight);
    drawText(painter, layout, header, layout.titleFont, kForeground, panel.title);
    drawText(painter, layout, header, layout.hintFont, kDimForeground, panel.shortcut, true);

    painter.setPen(Qt::NoPen);
    painter.setBrush(kGroup);
    painter.drawRoundedRect(layout.group, kGroupRadius, kGroupRadius);
    for (int index = 0; index < panel.items.size(); index++) {
        const auto& item = panel.items[index];
        const QRectF row(header.left(), layout.group.top() + index * kRowHeight, header.width(), kRowHeight);
        if (index > 0) painter.fillRect(QRectF(layout.group.left(), row.top(), layout.group.width(), 1), kSeparator);
        drawKey(painter, layout, QRectF(row.left(), row.center().y() - kKeySize / 2, kKeySize, kKeySize),
                item.key, item.destructive ? kDestructiveKey : kKey);
        drawText(painter, layout, row.adjusted(kKeySize + kSpacing, 0, 0, 0), layout.labelFont,
                 item.destructive ? kDestructiveForeground : kForeground, item.label);
    }

    const QRectF footer(header.left(), layout.group.bottom(), header.width(), kFooterHeight);
    qreal labelOffset = 0;
    if (!layout.closeKey.isEmpty()) {
        drawKey(painter, layout, QRectF(footer.left(), footer.center().y() - kKeySize / 2, layout.closeKeyWidth, kKeySize),
                layout.closeKey, kKey);
        labelOffset = layout.closeKeyWidth + kSpacing;
    }
    drawText(painter, layout, footer.adjusted(labelOffset, 0, 0, 0), layout.hintFont, kDimForeground, layout.closeLabel);
    painter.end();

    image = image.convertToFormat(QImage::Format_ARGB32);
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, image.width(), image.height(), 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) return nullptr;
    for (int row = 0; row < image.height(); row++) {
        memcpy(static_cast<char*>(surface->pixels) + row * surface->pitch, image.constScanLine(row), image.width() * 4);
    }
    SDL_SetSurfaceBlendMode(surface, SDL_BLENDMODE_BLEND);
    return surface;
}
