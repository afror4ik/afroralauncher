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

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "DesktopServices.h"
#include "FileSystem.h"
#include "MMCTime.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"
#include "minecraft/World.h"
#include "settings/SettingsObject.h"
#include "ui/dialogs/PlaytimeDialog.h"

namespace {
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

QString newestWorldName(MinecraftInstance* instance, int* worldCount)
{
    const QDir savesDir(instance->worldDir());
    *worldCount = 0;
    if (!savesDir.exists()) {
        return {};
    }
    QFileInfo newest;
    qint64 newestTime = 0;
    for (const auto& entry : savesDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QFileInfo levelDat(entry.absoluteFilePath() + "/level.dat");
        if (!levelDat.exists()) {
            continue;
        }
        ++(*worldCount);
        const qint64 time = levelDat.lastModified().toMSecsSinceEpoch();
        if (time > newestTime) {
            newestTime = time;
            newest = entry;
        }
    }
    if (newest.fileName().isEmpty()) {
        return {};
    }
    World world(newest);
    if (!world.isValid()) {
        return newest.fileName();
    }
    world.loadMetadata();
    return world.name().isEmpty() ? world.folderName() : world.name();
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
}  // namespace

InstanceStatsDialog::InstanceStatsDialog(MinecraftInstance* instance, QWidget* parent) : QDialog(parent)
{
    setObjectName("InstanceStatsDialog");
    setWindowTitle(tr("Статистика — %1").arg(instance->name()));
    resize(520, 640);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(10);

    auto* title = new QLabel(tr("Статистика экземпляра"), this);
    title->setObjectName("statsTitle");
    layout->addWidget(title);

    QStringList subtitleParts{ instance->name() };
    const QString version = versionLine(instance);
    if (!version.isEmpty()) {
        subtitleParts << version;
    }
    auto* subtitle = new QLabel(subtitleParts.join(" · "), this);
    subtitle->setObjectName("statsSubtitle");
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    auto addSection = [this, layout](const QString& sectionTitle) {
        auto* card = new QFrame(this);
        card->setObjectName("statsCard");
        auto* grid = new QGridLayout(card);
        grid->setContentsMargins(16, 12, 16, 12);
        grid->setHorizontalSpacing(16);
        grid->setVerticalSpacing(7);
        auto* header = new QLabel(sectionTitle, card);
        header->setObjectName("statsSection");
        grid->addWidget(header, 0, 0, 1, 2);
        grid->setColumnStretch(1, 1);
        layout->addWidget(card);
        return grid;
    };
    auto addRow = [](QGridLayout* grid, const QString& labelText, const QString& valueText) {
        const int row = grid->rowCount();
        auto* label = new QLabel(labelText, grid->parentWidget());
        label->setObjectName("statsLabel");
        auto* value = new QLabel(valueText.isEmpty() ? QStringLiteral("—") : valueText, grid->parentWidget());
        value->setObjectName("statsValue");
        value->setWordWrap(true);
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        grid->addWidget(label, row, 0, Qt::AlignTop);
        grid->addWidget(value, row, 1);
    };

    auto* timeGrid = addSection(tr("Игровое время"));
    addRow(timeGrid, tr("Всего наиграно"), Time::prettifyDuration(instance->totalTimePlayed(), false));
    const qint64 lastTime = instance->lastTimePlayed();
    addRow(timeGrid, tr("В прошлый раз"), lastTime > 0 ? Time::prettifyDuration(lastTime, false) : QString());
    const qint64 lastLaunch = instance->lastLaunch();
    addRow(timeGrid, tr("Последний запуск"),
           lastLaunch > 0 ? QDateTime::fromMSecsSinceEpoch(lastLaunch).toString("dd.MM.yyyy HH:mm") : QString());
    int launches = instance->settings()->get("launchCount").toInt();
    if (launches == 0 && lastLaunch > 0) {
        launches = 1;
    }
    addRow(timeGrid, tr("Запусков"), launches > 0 ? QString::number(launches) : QString());

    auto* contentGrid = addSection(tr("Содержимое"));
    int worlds = 0;
    const QString lastWorld = newestWorldName(instance, &worlds);
    addRow(contentGrid, tr("Миры"), worlds > 0 ? QString::number(worlds) : QString());
    addRow(contentGrid, tr("Последний мир"), lastWorld);
    addRow(contentGrid, tr("Моды"), QString::number(countMatchingFiles(FS::PathCombine(instance->gameRoot(), "mods"),
                                                                     { "*.jar", "*.zip", "*.jar.disabled", "*.zip.disabled" })));
    addRow(contentGrid, tr("Ресурспаки"), QString::number(countPacks(instance->resourcePacksDir())));
    addRow(contentGrid, tr("Шейдеры"), QString::number(countPacks(instance->shaderPacksDir())));
    addRow(contentGrid, tr("Скриншоты"),
           QString::number(countMatchingFiles(FS::PathCombine(instance->gameRoot(), "screenshots"), { "*.png", "*.jpg", "*.jpeg" })));
    addRow(contentGrid, tr("Резервные копии"),
           QString::number(countMatchingFiles(FS::PathCombine(instance->instanceRoot(), "backups"), { "*.zip" })));

    auto* storageGrid = addSection(tr("Хранилище"));
    addRow(storageGrid, tr("Размер экземпляра"), formatSize(folderSize(instance->instanceRoot())));

    layout->addStretch(1);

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
    layout->addLayout(buttons);

    connect(folderButton, &QPushButton::clicked, this, [instance] { DesktopServices::openPath(instance->instanceRoot(), true); });
    connect(allStatsButton, &QPushButton::clicked, this, [this] {
        PlaytimeDialog dialog(this);
        dialog.exec();
    });
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
}
