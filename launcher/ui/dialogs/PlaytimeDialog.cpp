// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Afrora Launcher - Minecraft Launcher
 *  Copyright (C) 2026 afror4ik
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */

#include "PlaytimeDialog.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>

#include "Application.h"
#include "InstanceList.h"
#include "MMCTime.h"
#include "QObjectPtr.h"
#include "minecraft/MinecraftInstance.h"
#include "ui/dialogs/InstanceStatsDialog.h"

PlaytimeDialog::PlaytimeDialog(QWidget* parent) : QDialog(parent)
{
    setObjectName("PlaytimeDialog");
    setWindowTitle(tr("Статистика игры"));
    resize(560, 420);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(10);

    auto* title = new QLabel(tr("Статистика игры"), this);
    title->setObjectName("playtimeTitle");
    layout->addWidget(title);

    auto* subtitle = new QLabel(tr("Время, проведённое в экземплярах, и дата последнего запуска."), this);
    subtitle->setObjectName("playtimeSubtitle");
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    auto* total = new QLabel(this);
    total->setObjectName("playtimeTotal");
    const int64_t totalSeconds = APPLICATION->instances()->getTotalPlayTime();
    total->setText(tr("Всего наиграно: %1").arg(Time::prettifyDuration(totalSeconds, false)));
    layout->addWidget(total);

    auto* tree = new QTreeWidget(this);
    tree->setObjectName("playtimeList");
    tree->setColumnCount(3);
    tree->setHeaderLabels({ tr("Экземпляр"), tr("Наиграно"), tr("Последний запуск") });
    tree->setRootIsDecorated(false);
    tree->setUniformRowHeights(true);
    tree->setSelectionMode(QAbstractItemView::SingleSelection);
    tree->setFocusPolicy(Qt::NoFocus);
    tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    layout->addWidget(tree, 1);

    struct Row {
        QString name;
        int64_t seconds;
        qint64 lastLaunch;
        MinecraftInstance* instance;
    };
    QList<Row> rows;
    auto* instances = APPLICATION->instances();
    for (int i = 0; i < instances->count(); i++) {
        auto* instance = instances->at(i);
        rows.append({ instance->name(), instance->totalTimePlayed(), instance->lastLaunch(), instance });
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.seconds > b.seconds; });

    for (const auto& row : rows) {
        const QString last = row.lastLaunch > 0 ? QDateTime::fromMSecsSinceEpoch(row.lastLaunch).toString("dd.MM.yyyy HH:mm") : "—";
        auto* item = new QTreeWidgetItem(tree, { row.name, Time::prettifyDuration(row.seconds, false), last });
        item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
        item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
        item->setData(0, Qt::UserRole, QVariant::fromValue(reinterpret_cast<quintptr>(row.instance)));
    }

    auto* buttons = new QHBoxLayout;
    auto* detailsButton = new QPushButton(tr("Подробнее"), this);
    detailsButton->setEnabled(false);
    buttons->addWidget(detailsButton);
    buttons->addStretch(1);
    auto* closeButton = new QPushButton(tr("Закрыть"), this);
    closeButton->setDefault(true);
    buttons->addWidget(closeButton);
    layout->addLayout(buttons);

    auto openDetails = [this, tree] {
        auto* item = tree->currentItem();
        if (!item) {
            return;
        }
        auto* instance = reinterpret_cast<MinecraftInstance*>(item->data(0, Qt::UserRole).value<quintptr>());
        if (!instance) {
            return;
        }
        InstanceStatsDialog dialog(instance, this);
        dialog.exec();
    };
    connect(tree, &QTreeWidget::currentItemChanged, this, [detailsButton](QTreeWidgetItem* current, QTreeWidgetItem*) {
        detailsButton->setEnabled(current != nullptr);
    });
    connect(tree, &QTreeWidget::itemDoubleClicked, this, [openDetails](QTreeWidgetItem*, int) { openDetails(); });
    connect(detailsButton, &QPushButton::clicked, this, openDetails);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
}
