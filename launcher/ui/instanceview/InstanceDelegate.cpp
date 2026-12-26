// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "InstanceDelegate.h"
#include <QApplication>
#include <QDebug>
#include <QPainter>
#include <QTextLayout>
#include <QTextOption>
#include <QtMath>

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QTextEdit>
#include "BaseInstance.h"
#include "InstanceList.h"
#include "MMCTime.h"

#include "Application.h"
#include "settings/SettingsObject.h"

namespace {
constexpr int kModrinthCardPad = 12;
constexpr int kModrinthCardExtraHeight = 54;
constexpr int kModrinthCardRadius = 20;
constexpr int kModrinthTileRadius = 16;

QRect modrinthTileRect(const QRect& card)
{
    const int tile = qMax(0, card.width() - 2 * kModrinthCardPad);
    return QRect(card.left() + kModrinthCardPad, card.top() + kModrinthCardPad, tile, tile);
}

QColor modrinthTileTint(const BaseInstance* instance, const QString& fallbackName)
{
    const QString key = instance ? instance->id() : fallbackName;
    const int hue = int(qHash(key) % 360);
    return QColor::fromHsl(hue, 62, 60);
}

QColor modrinthAccent()
{
    QColor color(APPLICATION->settings()->get("AccentColor").toString());
    return color.isValid() ? color : QColor("#1bd96a");
}

QString modrinthSubtitle(const BaseInstance* instance)
{
    if (!instance)
        return QObject::tr("Minecraft");

    // Components are not resolved until the instance is opened, so read the pack file directly.
    struct PackLabel {
        qint64 mtime = 0;
        QString label;
    };
    static QHash<QString, PackLabel> cache;
    const QString path = instance->instanceRoot() + "/mmc-pack.json";
    const QFileInfo info(path);
    if (info.exists()) {
        const qint64 mtime = info.lastModified().toMSecsSinceEpoch();
        auto it = cache.find(path);
        if (it != cache.end() && it->mtime == mtime)
            return it->label;

        QFile file(path);
        if (file.open(QIODevice::ReadOnly)) {
            QString version;
            QSet<QString> present;
            for (const auto& value : QJsonDocument::fromJson(file.readAll()).object().value("components").toArray()) {
                const auto component = value.toObject();
                const QString uid = component.value("uid").toString();
                present.insert(uid);
                if (uid == "net.minecraft")
                    version = component.value("version").toString();
            }
            static const QList<QPair<QString, QString>> loaders = {
                { "net.neoforged", "NeoForge" },
                { "net.minecraftforge", "Forge" },
                { "net.fabricmc.fabric-loader", "Fabric" },
                { "org.quiltmc.quilt-loader", "Quilt" },
                { "com.mumfrey.liteloader", "LiteLoader" },
            };
            QString loader;
            for (const auto& [uid, name] : loaders) {
                if (present.contains(uid)) {
                    loader = name;
                    break;
                }
            }
            QString label;
            if (!version.isEmpty())
                label = (loader.isEmpty() ? QStringLiteral("Vanilla ") : loader + " ") + version;
            else
                label = loader;
            if (!label.isEmpty()) {
                cache.insert(path, { mtime, label });
                return label;
            }
        }
    }
    if (instance->totalTimePlayed() > 0)
        return QObject::tr("Played for %1").arg(Time::prettifyDuration(instance->totalTimePlayed(), true));
    return QObject::tr("Minecraft");
}
}

// Origin: Qt
static void viewItemTextLayout(QTextLayout& textLayout, int lineWidth, qreal& height, qreal& widthUsed)
{
    height = 0;
    widthUsed = 0;
    textLayout.beginLayout();
    QString str = textLayout.text();
    while (true) {
        QTextLine line = textLayout.createLine();
        if (!line.isValid())
            break;
        if (line.textLength() == 0)
            break;
        line.setLineWidth(lineWidth);
        line.setPosition(QPointF(0, height));
        height += line.height();
        widthUsed = qMax(widthUsed, line.naturalTextWidth());
    }
    textLayout.endLayout();
}

ListViewDelegate::ListViewDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

QRect ListViewDelegate::playButtonRect(const QRect& cardRect)
{
    const QRect tile = modrinthTileRect(cardRect);
    const int size = qBound(34, tile.width() * 30 / 100, 48);
    return QRect(tile.right() - 6 - size + 1, tile.bottom() - 6 - size + 1, size, size);
}

void drawSelectionRect(QPainter* painter, const QStyleOptionViewItem& option, const QRect& rect)
{
    if ((option.state & QStyle::State_Selected))
        painter->fillRect(rect, option.palette.brush(QPalette::Highlight));
    else {
        QColor backgroundColor = option.palette.color(QPalette::Window);
        backgroundColor.setAlpha(160);
        painter->fillRect(rect, QBrush(backgroundColor));
    }
}

void drawBadges(QPainter* painter, const QStyleOptionViewItem& option, BaseInstance* instance, QIcon::Mode mode, QIcon::State state)
{
    QList<QString> pixmaps;
    if (instance->isRunning()) {
        pixmaps.append("status-running");
    } else if (instance->hasCrashed() || instance->hasVersionBroken()) {
        pixmaps.append("status-bad");
    }

    static const int itemSide = 24;
    static const int spacing = 1;
    const int itemsPerRow = qMax(1, qFloor(double(option.rect.width() + spacing) / double(itemSide + spacing)));
    const int rows = qCeil((double)pixmaps.size() / (double)itemsPerRow);
    QListIterator<QString> it(pixmaps);
    painter->translate(option.rect.topLeft());
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < itemsPerRow; ++x) {
            if (!it.hasNext()) {
                return;
            }
            // FIXME: inject this.
            auto icon = QIcon::fromTheme(it.next());
            // opt.icon.paint(painter, iconbox, Qt::AlignCenter, mode, state);
            const QPixmap pixmap;
            // itemSide
            QRect badgeRect(option.rect.width() - x * itemSide + qMax(x - 1, 0) * spacing - itemSide,
                            y * itemSide + qMax(y - 1, 0) * spacing, itemSide, itemSide);
            icon.paint(painter, badgeRect, Qt::AlignCenter, mode, state);
        }
    }
    painter->translate(-option.rect.topLeft());
}

static QSize viewItemTextSize(const QStyleOptionViewItem* option)
{
    QStyle* style = option->widget ? option->widget->style() : QApplication::style();
    QTextOption textOption;
    textOption.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    QTextLayout textLayout;
    textLayout.setTextOption(textOption);
    textLayout.setFont(option->font);
    textLayout.setText(option->text);
    const int textMargin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, option, option->widget) + 1;
    QRect bounds(0, 0, 100 - 2 * textMargin, 600);
    qreal height = 0, widthUsed = 0;
    viewItemTextLayout(textLayout, bounds.width(), height, widthUsed);
    const QSize size(qCeil(widthUsed), qCeil(height));
    return QSize(size.width() + 2 * textMargin, size.height());
}

void ListViewDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    opt.text = index.data().toString();
    if (m_modrinth) {
        auto* instance = static_cast<BaseInstance*>(index.data(InstanceList::InstancePointerRole).value<void*>());
        const QRect card = opt.rect;
        const QRect tile = modrinthTileRect(card);
        const bool selected = opt.state & QStyle::State_Selected;
        const bool hover = opt.state & QStyle::State_MouseOver;

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);

        // Soft card shadow matching Modrinth's card-surface
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(0, 0, 0, 55));
        painter->drawRoundedRect(QRectF(card).translated(0, 2).adjusted(0.5, 0.5, -0.5, -0.5), kModrinthCardRadius, kModrinthCardRadius);

        const QColor cardBorder = selected ? QColor("#8b919c") : hover ? QColor("#4d515b") : QColor("#34363c");
        const QColor cardBg = selected ? QColor("#30333a") : hover ? QColor("#30333a") : QColor("#27292e");
        painter->setPen(QPen(cardBorder, 1));
        painter->setBrush(cardBg);
        painter->drawRoundedRect(QRectF(card).adjusted(0.5, 0.5, -0.5, -0.5), kModrinthCardRadius, kModrinthCardRadius);

        painter->setPen(QPen(QColor(255, 255, 255, 18), 1));
        painter->setBrush(modrinthTileTint(instance, opt.text));
        painter->drawRoundedRect(QRectF(tile).adjusted(0.5, 0.5, -0.5, -0.5), kModrinthTileRadius, kModrinthTileRadius);

        if (!opt.icon.isNull()) {
            const int iconSide = qRound(tile.width() * 0.68);
            QRect iconBox(0, 0, iconSide, iconSide);
            iconBox.moveCenter(tile.center());
            opt.icon.paint(painter, iconBox, Qt::AlignCenter, QIcon::Normal, QIcon::Off);
        }

        const int textLeft = card.left() + kModrinthCardPad + 2;
        const int textWidth = card.width() - 2 * kModrinthCardPad - 4;
        const int titleTop = tile.bottom() + 12;

        QFont titleFont = opt.font;
        titleFont.setPointSizeF(qMax(10.0, titleFont.pointSizeF() + 1.5));
        titleFont.setWeight(QFont::DemiBold);
        const QFontMetrics titleMetrics(titleFont);
        painter->setFont(titleFont);
        painter->setPen(QColor("#ffffff"));
        painter->drawText(QRect(textLeft, titleTop, textWidth, 20), Qt::AlignLeft | Qt::AlignVCenter,
                          titleMetrics.elidedText(opt.text, Qt::ElideRight, textWidth));

        QFont subFont = opt.font;
        subFont.setPointSizeF(qMax(8.0, subFont.pointSizeF() - 0.5));
        subFont.setWeight(QFont::Medium);
        const QFontMetrics subMetrics(subFont);
        painter->setFont(subFont);
        painter->setPen(QColor("#b0bac5"));
        painter->drawText(QRect(textLeft, titleTop + 22, textWidth, 18), Qt::AlignLeft | Qt::AlignVCenter,
                          subMetrics.elidedText(modrinthSubtitle(instance), Qt::ElideRight, textWidth));

        const bool running = instance && instance->isRunning();
        const bool crashed = instance && instance->hasCrashed();
        const bool broken = instance && !crashed && instance->hasVersionBroken();
        const bool canPlay = instance && instance->canLaunch() && !running && !crashed && !broken;

        if (canPlay && (selected || hover)) {
            const QRect playRect = playButtonRect(card);
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(0, 0, 0, 70));
            painter->drawEllipse(QRectF(playRect).translated(0, 2));
            const QColor accent = modrinthAccent();
            painter->setBrush(hover ? accent.lighter(115) : accent);
            painter->drawEllipse(playRect);
            const qreal cx = playRect.center().x() + 1.5;
            const qreal cy = playRect.center().y();
            const qreal r = playRect.width() * 0.21;
            QPolygonF triangle;
            triangle << QPointF(cx - r * 0.7, cy - r) << QPointF(cx + r * 1.1, cy) << QPointF(cx - r * 0.7, cy + r);
            painter->setBrush(QColor("#0d1116"));
            painter->drawPolygon(triangle);
        } else if (running || crashed || broken) {
            const QString status = running ? tr("Running") : crashed ? tr("Crashed") : tr("Broken");
            const QColor dot = running ? modrinthAccent() : crashed ? QColor("#ff6984") : QColor("#ffa347");
            const QColor text = running ? QColor("#b8fad2") : crashed ? QColor("#ffcad3") : QColor("#ffdba8");
            const QColor bg = running ? QColor(13, 17, 22, 210) : crashed ? QColor(13, 17, 22, 210) : QColor(13, 17, 22, 210);
            QFont statusFont = opt.font;
            statusFont.setPointSizeF(qMax(8.0, statusFont.pointSizeF() - 1.0));
            statusFont.setWeight(QFont::DemiBold);
            const QFontMetrics statusMetrics(statusFont);
            const int pillW = statusMetrics.horizontalAdvance(status) + 28;
            const int pillH = 24;
            const QRect pill(tile.left() + 8, tile.top() + 8, pillW, pillH);
            painter->setPen(QPen(QColor(255, 255, 255, 22), 1));
            painter->setBrush(bg);
            painter->drawRoundedRect(QRectF(pill).adjusted(0.5, 0.5, -0.5, -0.5), pillH / 2.0, pillH / 2.0);
            painter->setPen(Qt::NoPen);
            painter->setBrush(dot);
            painter->drawEllipse(QRect(pill.left() + 9, pill.top() + (pillH - 7) / 2, 7, 7));
            painter->setFont(statusFont);
            painter->setPen(text);
            painter->drawText(pill.adjusted(20, 0, -8, 0), Qt::AlignVCenter | Qt::AlignLeft, status);
        }

        painter->restore();
        return;
    }

    painter->save();
    painter->setClipRect(opt.rect);

    opt.features |= QStyleOptionViewItem::WrapText;
    opt.text = index.data().toString();
    opt.textElideMode = Qt::ElideRight;
    opt.displayAlignment = Qt::AlignTop | Qt::AlignHCenter;

    QStyle* style = opt.widget ? opt.widget->style() : QApplication::style();

    const int iconSize = 48;
    QRect iconbox = opt.rect;
    const int textMargin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, 0, opt.widget) + 1;
    QRect textRect = opt.rect;
    QRect textHighlightRect = textRect;
    // clip the decoration on top, remove width padding
    textRect.adjust(textMargin, iconSize + textMargin + 5, -textMargin, 0);

    textHighlightRect.adjust(0, iconSize + 5, 0, 0);

    // draw background
    drawSelectionRect(painter, opt, textHighlightRect);

    // icon mode and state, also used for badges
    QIcon::Mode mode = QIcon::Normal;
    if (!(opt.state & QStyle::State_Enabled))
        mode = QIcon::Disabled;
    else if (opt.state & QStyle::State_Selected)
        mode = QIcon::Selected;
    QIcon::State state = opt.state & QStyle::State_Open ? QIcon::On : QIcon::Off;

    // draw the icon
    {
        iconbox.setHeight(iconSize);
        opt.icon.paint(painter, iconbox, Qt::AlignCenter, mode, state);
    }
    // set the text colors
    QPalette::ColorGroup cg = opt.state & QStyle::State_Enabled ? QPalette::Normal : QPalette::Disabled;
    if (cg == QPalette::Normal && !(opt.state & QStyle::State_Active))
        cg = QPalette::Inactive;
    if (opt.state & QStyle::State_Selected) {
        painter->setPen(opt.palette.color(cg, QPalette::HighlightedText));
    } else {
        painter->setPen(opt.palette.color(cg, QPalette::Text));
    }

    // draw the text
    QTextOption textOption;
    textOption.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    textOption.setTextDirection(opt.direction);
    textOption.setAlignment(QStyle::visualAlignment(opt.direction, opt.displayAlignment));
    QTextLayout textLayout;
    textLayout.setTextOption(textOption);
    textLayout.setFont(opt.font);
    textLayout.setText(opt.text);

    qreal width, height;
    viewItemTextLayout(textLayout, textRect.width(), height, width);

    const int lineCount = textLayout.lineCount();

    const QRect layoutRect = QStyle::alignedRect(opt.direction, opt.displayAlignment, QSize(textRect.width(), int(height)), textRect);
    const QPointF position = layoutRect.topLeft();
    for (int i = 0; i < lineCount; ++i) {
        const QTextLine line = textLayout.lineAt(i);
        line.draw(painter, position);
    }

    // FIXME: this really has no business of being here. Make generic.
    auto instance = (BaseInstance*)index.data(InstanceList::InstancePointerRole).value<void*>();
    if (instance) {
        drawBadges(painter, opt, instance, mode, state);
    }

    painter->restore();
}

QSize ListViewDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    if (m_modrinth) {
        Q_UNUSED(option);
        Q_UNUSED(index);
        return QSize(174, 174 + kModrinthCardExtraHeight);
    }
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    opt.features |= QStyleOptionViewItem::WrapText;
    opt.text = index.data().toString();
    opt.textElideMode = Qt::ElideRight;
    opt.displayAlignment = Qt::AlignTop | Qt::AlignHCenter;

    QStyle* style = opt.widget ? opt.widget->style() : QApplication::style();
    const int textMargin = style->pixelMetric(QStyle::PM_FocusFrameHMargin, &option, opt.widget) + 1;
    int height = 48 + textMargin * 2 + 5;  // TODO: turn constants into variables
    QSize szz = viewItemTextSize(&opt);
    height += szz.height();
    // FIXME: maybe the icon items could scale and keep proportions?
    QSize sz(100, height);
    return sz;
}

class NoReturnTextEdit : public QTextEdit {
    Q_OBJECT
   public:
    explicit NoReturnTextEdit(QWidget* parent) : QTextEdit(parent)
    {
        setTextInteractionFlags(Qt::TextEditorInteraction);
        setHorizontalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOff);
    }
    bool event(QEvent* event) override
    {
        auto eventType = event->type();
        if (eventType == QEvent::KeyPress || eventType == QEvent::KeyRelease) {
            QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
            auto key = keyEvent->key();
            if ((key == Qt::Key_Return || key == Qt::Key_Enter) && eventType == QEvent::KeyPress) {
                emit editingDone();
                return true;
            }
            if (key == Qt::Key_Tab) {
                return true;
            }
        }
        return QTextEdit::event(event);
    }
   signals:
    void editingDone();
};

void ListViewDelegate::updateEditorGeometry(QWidget* editor,
                                            const QStyleOptionViewItem& option,
                                            [[maybe_unused]] const QModelIndex& index) const
{
    if (m_modrinth) {
        const int tile = qMax(0, option.rect.width() - 2 * kModrinthCardPad);
        QRect textRect(option.rect.left() + kModrinthCardPad + 2, option.rect.top() + kModrinthCardPad + tile + 12,
                       option.rect.width() - 2 * kModrinthCardPad - 4, 22);
        editor->setGeometry(textRect);
        return;
    }
    const int iconSize = 48;
    QRect textRect = option.rect;
    textRect.adjust(0, iconSize + 5, 0, 0);
    editor->setGeometry(textRect);
}

void ListViewDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const
{
    auto text = index.data(Qt::EditRole).toString();
    QTextEdit* realEditor = qobject_cast<NoReturnTextEdit*>(editor);
    realEditor->setAlignment(m_modrinth ? (Qt::AlignLeft | Qt::AlignVCenter) : (Qt::AlignHCenter | Qt::AlignTop));
    realEditor->append(text);
    realEditor->selectAll();
    realEditor->document()->clearUndoRedoStacks();
}

void ListViewDelegate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const
{
    QTextEdit* realEditor = qobject_cast<NoReturnTextEdit*>(editor);
    QString text = realEditor->toPlainText();
    const auto before = model->data(index).toString();
    if (model->setData(index, text)) {
        emit textChanged(before, model->data(index).toString());
    }
}

QWidget* ListViewDelegate::createEditor(QWidget* parent,
                                        [[maybe_unused]] const QStyleOptionViewItem& option,
                                        [[maybe_unused]] const QModelIndex& index) const
{
    auto editor = new NoReturnTextEdit(parent);
    connect(editor, &NoReturnTextEdit::editingDone, this, &ListViewDelegate::editingDone);
    return editor;
}

void ListViewDelegate::editingDone()
{
    NoReturnTextEdit* editor = qobject_cast<NoReturnTextEdit*>(sender());
    emit commitData(editor);
    emit closeEditor(editor);
}

#include "InstanceDelegate.moc"
