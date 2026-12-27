// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Afrora Launcher - Minecraft Launcher
 *  Copyright (C) 2026 afror4ik
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */

#include "InstanceStatsDialog.h"

#include <QComboBox>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QVector>
#include <algorithm>

#include "Application.h"
#include "DesktopServices.h"
#include "FileSystem.h"
#include "InstanceList.h"
#include "MMCTime.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "minecraft/World.h"
#include "settings/SettingsObject.h"
#include "ui/dialogs/PlaytimeDialog.h"

namespace {
struct Session {
    qint64 start = 0;
    qint64 duration = 0;
};

struct FileStats {
    int count = 0;
    qint64 bytes = 0;
    qint64 latest = 0;
};

struct WorldInfo {
    QString name;
    QString folderName;
    qint64 bytes = 0;
    QDateTime lastPlayed;
    int64_t gameTime = 0;
};

int countMatchingFiles(const QString& dirPath, const QStringList& nameFilters)
{
    QDir dir(dirPath);
    if (!dir.exists()) {
        return 0;
    }
    return dir.entryList(nameFilters, QDir::Files | QDir::NoDotAndDotDot).size();
}

int countPacks(const QString& dirPath)
{
    QDir dir(dirPath);
    if (!dir.exists()) {
        return 0;
    }
    int count = 0;
    for (const auto& entry : dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (entry.isDir() || entry.suffix().compare("zip", Qt::CaseInsensitive) == 0) {
            ++count;
        }
    }
    return count;
}

qint64 folderSize(const QString& root)
{
    qint64 total = 0;
    QDirIterator it(root, QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        total += it.fileInfo().size();
    }
    return total;
}

FileStats collectFiles(const QString& dirPath, const QStringList& nameFilters)
{
    FileStats stats;
    QDir dir(dirPath);
    if (!dir.exists()) {
        return stats;
    }
    for (const auto& entry : dir.entryInfoList(nameFilters, QDir::Files | QDir::NoDotAndDotDot)) {
        ++stats.count;
        stats.bytes += entry.size();
        stats.latest = qMax(stats.latest, entry.lastModified().toMSecsSinceEpoch());
    }
    return stats;
}

QString formatSize(qint64 bytes)
{
    static const QStringList units = { "Б", "КБ", "МБ", "ГБ", "ТБ" };
    double value = static_cast<double>(bytes);
    int unit = 0;
    while (value >= 1024.0 && unit < units.size() - 1) {
        value /= 1024.0;
        ++unit;
    }
    return QString::number(value, 'f', unit == 0 ? 0 : 1) + " " + units.at(unit);
}

QString formatDate(qint64 ms)
{
    return ms > 0 ? QDateTime::fromMSecsSinceEpoch(ms).toString("dd.MM.yyyy HH:mm") : QString();
}

QList<WorldInfo> collectWorlds(MinecraftInstance* instance)
{
    QList<WorldInfo> worlds;
    const QDir savesDir(instance->worldDir());
    if (!savesDir.exists()) {
        return worlds;
    }
    for (const auto& entry : savesDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QFileInfo levelDat(entry.absoluteFilePath() + "/level.dat");
        if (!levelDat.exists()) {
            continue;
        }
        World world(entry);
        world.loadMetadata();
        WorldInfo info;
        info.folderName = entry.fileName();
        info.name = world.name().isEmpty() ? info.folderName : world.name();
        info.bytes = folderSize(entry.absoluteFilePath());
        info.lastPlayed = world.isValid() ? world.lastPlayed() : levelDat.lastModified();
        info.gameTime = world.isValid() ? world.gameTime() : 0;
        worlds.append(info);
    }
    std::sort(worlds.begin(), worlds.end(), [](const WorldInfo& a, const WorldInfo& b) { return a.lastPlayed > b.lastPlayed; });
    return worlds;
}

QList<Session> loadSessions(MinecraftInstance* instance)
{
    QList<Session> sessions;
    const auto array = QJsonDocument::fromJson(instance->settings()->get("sessionHistory").toString().toUtf8()).array();
    for (const auto& value : array) {
        const auto obj = value.toObject();
        Session s{ static_cast<qint64>(obj.value("start").toDouble()), static_cast<qint64>(obj.value("duration").toDouble()) };
        if (s.duration > 0) {
            sessions.append(s);
        }
    }
    if (instance->isRunning() && instance->lastLaunch() > 0 && instance->lastTimePlayed() > 0) {
        sessions.append({ instance->lastLaunch(), instance->lastTimePlayed() });
    }
    return sessions;
}

QString versionLine(MinecraftInstance* instance)
{
    auto* profile = instance->getPackProfile();
    if (!profile) {
        return {};
    }
    QStringList parts;
    const QString mcVersion = profile->getComponentVersion("net.minecraft");
    if (!mcVersion.isEmpty()) {
        parts << QStringLiteral("Minecraft %1").arg(mcVersion);
    }
    static const QList<QPair<QString, QString>> loaders = {
        { "net.fabricmc.fabric-loader", "Fabric" },
        { "net.minecraftforge", "Forge" },
        { "net.neoforged", "NeoForge" },
        { "org.quiltmc.quilt-loader", "Quilt" },
    };
    for (const auto& [uid, name] : loaders) {
        const QString version = profile->getComponentVersion(uid);
        if (!version.isEmpty()) {
            parts << QStringLiteral("%1 %2").arg(name, version);
            break;
        }
    }
    return parts.join(" · ");
}

class SessionChart : public QWidget {
   public:
    SessionChart(QWidget* parent, const QString& emptyText) : QWidget(parent), m_emptyText(emptyText)
    {
        setMinimumHeight(126);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    void setData(const QVector<QPair<QDate, qint64>>& days)
    {
        m_days = days;
        update();
    }

   protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QPalette pal = palette();
        qint64 maxValue = 0;
        for (const auto& [date, seconds] : m_days) {
            Q_UNUSED(date)
            maxValue = qMax(maxValue, seconds);
        }
        if (m_days.isEmpty() || maxValue <= 0) {
            p.setPen(pal.color(QPalette::Disabled, QPalette::WindowText));
            p.drawText(rect(), Qt::AlignCenter | Qt::TextWordWrap, m_emptyText);
            return;
        }

        const int left = 4;
        const int right = 4;
        const int top = 8;
        const int bottom = 22;
        const int count = m_days.size();
        const int gap = count > 14 ? 2 : 8;
        const double plotHeight = height() - top - bottom;
        const double barWidth = qMax(2.0, (width() - left - right - gap * (count - 1)) / static_cast<double>(count));
        QColor track = pal.color(QPalette::Mid);
        track.setAlpha(70);
        const QColor fill = pal.color(QPalette::Highlight);
        QFont labelFont = font();
        labelFont.setPointSizeF(qMax(7.0, font().pointSizeF() - 2));
        p.setFont(labelFont);

        for (int i = 0; i < count; ++i) {
            const double x = left + i * (barWidth + gap);
            const QRectF trackRect(x, top, barWidth, plotHeight);
            p.setPen(Qt::NoPen);
            p.setBrush(track);
            p.drawRoundedRect(trackRect, 3, 3);
            const qint64 seconds = m_days.at(i).second;
            if (seconds > 0) {
                const double barHeight = qMax(2.0, plotHeight * static_cast<double>(seconds) / static_cast<double>(maxValue));
                p.setBrush(fill);
                p.drawRoundedRect(QRectF(x, top + plotHeight - barHeight, barWidth, barHeight), 3, 3);
            }
            if (count <= 7 || i % 5 == 0 || i == count - 1) {
                p.setPen(pal.color(QPalette::WindowText));
                p.drawText(QRectF(x - 12, top + plotHeight + 3, barWidth + 24, bottom - 3), Qt::AlignHCenter | Qt::AlignTop,
                           m_days.at(i).first.toString("dd.MM"));
            }
        }
    }

   private:
    QString m_emptyText;
    QVector<QPair<QDate, qint64>> m_days;
};

QVector<QPair<QDate, qint64>> buildDailyActivity(const QList<Session>& sessions, int days)
{
    QHash<QDate, qint64> byDay;
    for (const auto& session : sessions) {
        byDay[QDateTime::fromMSecsSinceEpoch(session.start).date()] += session.duration;
    }
    QVector<QPair<QDate, qint64>> result;
    const QDate today = QDate::currentDate();
    for (int i = days - 1; i >= 0; --i) {
        const QDate date = today.addDays(-i);
        result.append({ date, byDay.value(date, 0) });
    }
    return result;
}
}  // namespace

InstanceStatsDialog::InstanceStatsDialog(MinecraftInstance* instance, QWidget* parent) : QDialog(parent)
{
    setObjectName("InstanceStatsDialog");
    setWindowTitle(tr("Статистика — %1").arg(instance->name()));
    resize(560, 680);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(20, 18, 20, 18);
    mainLayout->setSpacing(10);

    auto* title = new QLabel(tr("Статистика экземпляра"), this);
    title->setObjectName("statsTitle");
    mainLayout->addWidget(title);

    QStringList subtitleParts{ instance->name() };
    const QString version = versionLine(instance);
    if (!version.isEmpty()) {
        subtitleParts << version;
    }
    auto* subtitle = new QLabel(subtitleParts.join(" · "), this);
    subtitle->setObjectName("statsSubtitle");
    subtitle->setWordWrap(true);
    mainLayout->addWidget(subtitle);

    auto* scroll = new QScrollArea(this);
    scroll->setObjectName("statsScroll");
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* content = new QWidget(scroll);
    content->setObjectName("statsScrollContent");
    auto* cardsLayout = new QVBoxLayout(content);
    cardsLayout->setContentsMargins(0, 0, 4, 0);
    cardsLayout->setSpacing(10);
    scroll->setWidget(content);
    mainLayout->addWidget(scroll, 1);

    auto addSection = [this, content, cardsLayout](const QString& sectionTitle, QWidget* trailing = nullptr) {
        auto* card = new QFrame(content);
        card->setObjectName("statsCard");
        auto* grid = new QGridLayout(card);
        grid->setContentsMargins(16, 12, 16, 12);
        grid->setHorizontalSpacing(16);
        grid->setVerticalSpacing(7);
        auto* header = new QLabel(sectionTitle, card);
        header->setObjectName("statsSection");
        if (trailing) {
            grid->addWidget(header, 0, 0);
            grid->addWidget(trailing, 0, 1, Qt::AlignRight);
        } else {
            grid->addWidget(header, 0, 0, 1, 2);
        }
        grid->setColumnStretch(0, 1);
        cardsLayout->addWidget(card);
        return grid;
    };
    auto addRow = [](QGridLayout* grid, const QString& labelText, const QString& valueText) {
        const int row = grid->rowCount();
        auto* label = new QLabel(labelText, grid->parentWidget());
        label->setObjectName("statsLabel");
        label->setWordWrap(true);
        auto* value = new QLabel(valueText.isEmpty() ? QStringLiteral("—") : valueText, grid->parentWidget());
        value->setObjectName("statsValue");
        value->setWordWrap(true);
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        grid->addWidget(label, row, 0, Qt::AlignTop);
        grid->addWidget(value, row, 1);
    };

    // Ranking data (used by the playtime share row and the ranking section).
    struct RankRow {
        MinecraftInstance* instance;
        QString name;
        int64_t seconds;
    };
    QList<RankRow> ranking;
    auto* allInstances = APPLICATION->instances();
    for (int i = 0; i < allInstances->count(); ++i) {
        auto* other = allInstances->at(i);
        ranking.append({ other, other->name(), other->totalTimePlayed() });
    }
    std::sort(ranking.begin(), ranking.end(), [](const RankRow& a, const RankRow& b) {
        if (a.seconds != b.seconds) {
            return a.seconds > b.seconds;
        }
        return a.name.localeAwareCompare(b.name) < 0;
    });
    int currentRank = -1;
    for (int i = 0; i < ranking.size(); ++i) {
        if (ranking.at(i).instance == instance) {
            currentRank = i;
            break;
        }
    }
    const int64_t totalAll = allInstances->getTotalPlayTime();
    const int64_t instancePlaytime = instance->totalTimePlayed();

    // Time section.
    auto* timeGrid = addSection(tr("Игровое время"));
    addRow(timeGrid, tr("Всего наиграно"), Time::prettifyDuration(instancePlaytime, false));
    const qint64 lastTime = instance->lastTimePlayed();
    addRow(timeGrid, tr("В прошлый раз"), lastTime > 0 ? Time::prettifyDuration(lastTime, false) : QString());
    const qint64 lastLaunch = instance->lastLaunch();
    addRow(timeGrid, tr("Последний запуск"), formatDate(lastLaunch));
    int launches = instance->settings()->get("launchCount").toInt();
    if (launches == 0 && lastLaunch > 0) {
        launches = 1;
    }
    addRow(timeGrid, tr("Запусков"), launches > 0 ? QString::number(launches) : QString());

    const QList<Session> sessions = loadSessions(instance);
    int sessionCount = sessions.size();
    qint64 sessionTotal = 0;
    qint64 longestSession = 0;
    for (const auto& session : sessions) {
        sessionTotal += session.duration;
        longestSession = qMax(longestSession, session.duration);
    }
    if (sessions.isEmpty() && launches > 0) {
        sessionCount = launches;
        sessionTotal = instancePlaytime;
        longestSession = qMax(lastTime, launches > 0 ? instancePlaytime / launches : qint64(0));
    }
    addRow(timeGrid, tr("Сессий"), sessionCount > 0 ? QString::number(sessionCount) : QString());
    addRow(timeGrid, tr("Средняя сессия"),
           sessionCount > 0 ? Time::prettifyDuration(sessionTotal / sessionCount, false) : QString());
    addRow(timeGrid, tr("Самая долгая сессия"), longestSession > 0 ? Time::prettifyDuration(longestSession, false) : QString());
    if (totalAll > 0 && currentRank >= 0) {
        const double percent = 100.0 * static_cast<double>(instancePlaytime) / static_cast<double>(totalAll);
        const QString percentText = QString::number(percent, 'f', percent >= 9.95 ? 0 : 1) + "%";
        addRow(timeGrid, tr("Доля от общего времени"),
               tr("%1 · %2-е место из %3").arg(percentText).arg(currentRank + 1).arg(ranking.size()));
    } else {
        addRow(timeGrid, tr("Доля от общего времени"), QString());
    }

    // Activity section.
    auto* daysCombo = new QComboBox(content);
    daysCombo->setObjectName("statsDaysCombo");
    daysCombo->addItem(tr("7 дней"), 7);
    daysCombo->addItem(tr("30 дней"), 30);
    auto* activityGrid = addSection(tr("Активность"), daysCombo);
    auto* chart = new SessionChart(content, tr("История появится после следующего запуска"));
    activityGrid->addWidget(chart, activityGrid->rowCount(), 0, 1, 2);
    auto updateChart = [chart, daysCombo, sessions] {
        const int days = daysCombo->currentData().toInt();
        chart->setData(buildDailyActivity(sessions, days));
    };
    connect(daysCombo, &QComboBox::currentIndexChanged, this, [updateChart](int) { updateChart(); });
    updateChart();

    // Content section.
    auto* contentGrid = addSection(tr("Содержимое"));
    const QList<WorldInfo> worlds = collectWorlds(instance);
    addRow(contentGrid, tr("Миры"), worlds.isEmpty() ? QStringLiteral("0") : QString::number(worlds.size()));
    addRow(contentGrid, tr("Последний мир"), worlds.isEmpty() ? QString() : worlds.first().name);
    const WorldInfo* mostPlayedWorld = nullptr;
    for (const auto& world : worlds) {
        if (!mostPlayedWorld || world.gameTime > mostPlayedWorld->gameTime) {
            mostPlayedWorld = &world;
        }
    }
    if (mostPlayedWorld && mostPlayedWorld->gameTime > 0) {
        const qint64 worldSeconds = mostPlayedWorld->gameTime / 20;
        addRow(contentGrid, tr("Самый играемый мир"),
               QStringLiteral("%1 · %2").arg(mostPlayedWorld->name, Time::prettifyDuration(worldSeconds, false)));
    } else {
        addRow(contentGrid, tr("Самый играемый мир"), worlds.isEmpty() ? QString() : worlds.first().name);
    }
    addRow(contentGrid, tr("Моды"), QString::number(countMatchingFiles(FS::PathCombine(instance->gameRoot(), "mods"),
                                                                     { "*.jar", "*.zip", "*.jar.disabled", "*.zip.disabled" })));
    addRow(contentGrid, tr("Ресурспаки"), QString::number(countPacks(instance->resourcePacksDir())));
    addRow(contentGrid, tr("Шейдеры"), QString::number(countPacks(instance->shaderPacksDir())));

    const QString gameRoot = instance->gameRoot();
    const FileStats screenshots = collectFiles(FS::PathCombine(gameRoot, "screenshots"), { "*.png", "*.jpg", "*.jpeg" });
    addRow(contentGrid, tr("Скриншоты"),
           screenshots.count > 0 ? QStringLiteral("%1 · %2").arg(screenshots.count).arg(formatSize(screenshots.bytes)) : QStringLiteral("0"));
    addRow(contentGrid, tr("Последний скриншот"), formatDate(screenshots.latest));

    const FileStats backups = collectFiles(FS::PathCombine(instance->instanceRoot(), "backups"), { "*.zip" });
    addRow(contentGrid, tr("Резервные копии"),
           backups.count > 0 ? QStringLiteral("%1 · %2").arg(backups.count).arg(formatSize(backups.bytes)) : QStringLiteral("0"));
    addRow(contentGrid, tr("Последний бэкап"), formatDate(backups.latest));

    const FileStats crashes = collectFiles(FS::PathCombine(gameRoot, "crash-reports"), { "*.txt" });
    addRow(contentGrid, tr("Краши"), QString::number(crashes.count));
    addRow(contentGrid, tr("Последний краш"), formatDate(crashes.latest));

    // Worlds section.
    if (!worlds.isEmpty()) {
        auto* worldsGrid = addSection(tr("Миры"));
        auto* tree = new QTreeWidget(content);
        tree->setObjectName("statsWorlds");
        tree->setColumnCount(3);
        tree->setHeaderLabels({ tr("Мир"), tr("Размер"), tr("Последний вход") });
        tree->setRootIsDecorated(false);
        tree->setUniformRowHeights(true);
        tree->setSelectionMode(QAbstractItemView::NoSelection);
        tree->setFocusPolicy(Qt::NoFocus);
        tree->setMaximumHeight(170);
        tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        tree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
        for (const auto& world : worlds) {
            auto* item = new QTreeWidgetItem(tree, { world.name, formatSize(world.bytes),
                                                     world.lastPlayed.isValid() ? world.lastPlayed.toString("dd.MM.yyyy HH:mm") : QStringLiteral("—") });
            item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
            item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
            item->setToolTip(0, world.folderName);
        }
        worldsGrid->addWidget(tree, worldsGrid->rowCount(), 0, 1, 2);
    }

    // Storage section.
    auto* storageGrid = addSection(tr("Хранилище"));
    addRow(storageGrid, tr("Размер экземпляра"), formatSize(folderSize(instance->instanceRoot())));

    // Ranking section.
    auto* rankingGrid = addSection(tr("Рейтинг экземпляров"));
    const int topCount = qMin(5, static_cast<int>(ranking.size()));
    for (int i = 0; i < topCount; ++i) {
        const auto& row = ranking.at(i);
        const QString prefix = row.instance == instance ? QStringLiteral("→ ") : QString();
        addRow(rankingGrid, prefix + QStringLiteral("%1. %2").arg(i + 1).arg(row.name), Time::prettifyDuration(row.seconds, false));
    }
    if (currentRank >= topCount) {
        const auto& row = ranking.at(currentRank);
        addRow(rankingGrid, QStringLiteral("→ %1. %2").arg(currentRank + 1).arg(row.name), Time::prettifyDuration(row.seconds, false));
    }
    cardsLayout->addStretch(1);

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    auto* folderButton = new QPushButton(tr("Открыть папку"), this);
    auto* allStatsButton = new QPushButton(tr("Все экземпляры"), this);
    auto* closeButton = new QPushButton(tr("Закрыть"), this);
    closeButton->setDefault(true);
    buttons->addWidget(folderButton);
    buttons->addWidget(allStatsButton);
    buttons->addStretch(1);
    buttons->addWidget(closeButton);
    mainLayout->addLayout(buttons);

    connect(folderButton, &QPushButton::clicked, this, [instance] { DesktopServices::openPath(instance->instanceRoot(), true); });
    connect(allStatsButton, &QPushButton::clicked, this, [this] {
        PlaytimeDialog dialog(this);
        dialog.exec();
    });
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
}
