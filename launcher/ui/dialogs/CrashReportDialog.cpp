// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Afrora Launcher - Minecraft Launcher
 *  Copyright (C) 2026 afror4ik
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */

#include "CrashReportDialog.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QVBoxLayout>

#include "DesktopServices.h"
#include "FileSystem.h"
#include "minecraft/MinecraftInstance.h"

namespace {
struct CrashSummary {
    QString message;
    QString detail;
    QString logFile;
    QString crashDir;
    QString gameRoot;
};

QString readPrefix(const QString& path, qint64 limit = 512 * 1024)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromUtf8(file.read(limit));
}

QString readTail(const QString& path, qint64 limit = 512 * 1024)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    if (file.size() > limit) {
        file.seek(file.size() - limit);
    }
    return QString::fromUtf8(file.read(limit));
}

QStringList cleanList(const QStringList& raw)
{
    QStringList result;
    for (auto value : raw) {
        value = value.trimmed();
        if (value.isEmpty() || value.compare("None", Qt::CaseInsensitive) == 0) {
            continue;
        }
        if (!result.contains(value, Qt::CaseInsensitive)) {
            result.append(value);
        }
    }
    return result;
}

CrashSummary analyzeCrash(MinecraftInstance* instance)
{
    CrashSummary summary;
    summary.gameRoot = instance->gameRoot();
    summary.crashDir = FS::PathCombine(summary.gameRoot, "crash-reports");

    const qint64 launchedAt = instance->lastLaunch();
    const qint64 freshAfter = launchedAt > 0 ? launchedAt - 2000 : 0;

    const QDir crashDir(summary.crashDir);
    const auto reports = crashDir.entryInfoList({ "*.txt" }, QDir::Files, QDir::Time);
    QString crashFile;
    for (const auto& report : reports) {
        if (freshAfter == 0 || report.lastModified().toMSecsSinceEpoch() >= freshAfter) {
            crashFile = report.absoluteFilePath();
            break;
        }
    }
    const QString latestLog = FS::PathCombine(summary.gameRoot, "logs/latest.log");
    const QFileInfo latestLogInfo(latestLog);
    const bool freshLog = latestLogInfo.exists() &&
                          (freshAfter == 0 || latestLogInfo.lastModified().toMSecsSinceEpoch() >= freshAfter);

    QStringList suspected;
    QStringList jars;
    QString description;
    QString errorLine;

    if (!crashFile.isEmpty()) {
        const QString text = readPrefix(crashFile);
        const QRegularExpression jarRegex(R"(([A-Za-z0-9_.+\-]+\.jar))");
        const auto lines = text.split('\n');
        for (int i = 0; i < lines.size(); i++) {
            const QString line = lines.at(i).trimmed();
            if (line.startsWith("Suspected Mods:", Qt::CaseInsensitive) || line.startsWith("Suspected Mod:", Qt::CaseInsensitive)) {
                const QString value = line.section(':', 1).trimmed();
                if (!value.isEmpty()) {
                    suspected.append(value);
                } else {
                    for (int j = i + 1; j < qMin(i + 4, lines.size()); j++) {
                        const QString next = lines.at(j).trimmed();
                        if (next.isEmpty() || next.contains(':')) {
                            break;
                        }
                        suspected.append(next);
                    }
                }
            } else if (line.startsWith("Description:", Qt::CaseInsensitive)) {
                description = line.section(':', 1).trimmed();
            }
            if (jars.size() < 8) {
                auto matches = jarRegex.globalMatch(line);
                while (matches.hasNext() && jars.size() < 8) {
                    const QString jar = matches.next().captured(1);
                    const QString lower = jar.toLower();
                    if (lower.contains("minecraft") || lower.contains("loader") || lower.contains("forge") || lower.contains("lwjgl") ||
                        lower.contains("log4j") || lower.contains("jna") || lower.contains("guava")) {
                        continue;
                    }
                    jars.append(jar);
                }
            }
        }
        QStringList mods = cleanList(suspected);
        if (mods.isEmpty()) {
            mods = cleanList(jars);
        }
        suspected = mods.mid(0, 3);
        summary.logFile = crashFile;
        summary.detail = QObject::tr("Отчёт о краше: %1").arg(QFileInfo(crashFile).fileName());
    }

    if (!freshLog) {
        summary.logFile = crashFile;
    } else if (crashFile.isEmpty()) {
        summary.logFile = latestLog;
        const QString text = readTail(latestLog);
        const auto lines = text.split('\n');
        for (int i = lines.size() - 1; i >= 0; i--) {
            const QString line = lines.at(i).trimmed();
            if (line.isEmpty()) {
                continue;
            }
            if (line.contains("ERROR", Qt::CaseInsensitive) || line.contains("FATAL", Qt::CaseInsensitive) ||
                line.contains("Exception") || line.startsWith("Caused by:", Qt::CaseInsensitive)) {
                errorLine = line.simplified();
                if (errorLine.size() > 220) {
                    errorLine = errorLine.left(217) + "...";
                }
                break;
            }
        }
        summary.detail = QObject::tr("Лог: latest.log");
    }

    if (!suspected.isEmpty()) {
        summary.message = QObject::tr("Похоже, проблема в моде: <b>%1</b>").arg(suspected.join(", ").toHtmlEscaped());
    } else if (!description.isEmpty()) {
        summary.message = QObject::tr("Игра упала: <b>%1</b>").arg(description.toHtmlEscaped());
    } else if (!errorLine.isEmpty()) {
        summary.message = QObject::tr("В логе найдена ошибка:<br><b>%1</b>").arg(errorLine.toHtmlEscaped());
    } else if (summary.logFile.isEmpty()) {
        summary.message = QObject::tr("Логов не найдено — возможно, игра не успела их создать.");
    } else {
        summary.message = QObject::tr("Явного виновника в логах не нашлось. Откройте лог или папку crash-reports, чтобы посмотреть подробности.");
    }

    if (summary.detail.isEmpty()) {
        summary.detail = QObject::tr("Экземпляр: %1").arg(instance->name());
    }
    return summary;
}
}  // namespace

CrashReportDialog::CrashReportDialog(MinecraftInstance* instance, QWidget* parent, std::function<void()> onRepair) : QDialog(parent)
{
    setObjectName("CrashReportDialog");
    setWindowTitle(tr("Игра завершилась с ошибкой — %1").arg(instance->name()));
    resize(660, 300);

    const CrashSummary summary = analyzeCrash(instance);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(10);

    auto* title = new QLabel(tr("Игра завершилась с ошибкой"), this);
    title->setObjectName("crashTitle");
    layout->addWidget(title);

    auto* subtitle = new QLabel(tr("Экземпляр «%1»").arg(instance->name()), this);
    subtitle->setObjectName("crashSubtitle");
    layout->addWidget(subtitle);

    auto* card = new QFrame(this);
    card->setObjectName("crashCard");
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(16, 14, 16, 14);
    cardLayout->setSpacing(8);

    auto* message = new QLabel(summary.message, card);
    message->setObjectName("crashMessage");
    message->setWordWrap(true);
    message->setTextFormat(Qt::RichText);
    cardLayout->addWidget(message);

    auto* detail = new QLabel(summary.detail, card);
    detail->setObjectName("crashDetail");
    detail->setWordWrap(true);
    cardLayout->addWidget(detail);
    layout->addWidget(card);
    layout->addStretch(1);

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    auto* logButton = new QPushButton(tr("Открыть лог"), this);
    logButton->setDefault(true);
    auto* reportsButton = new QPushButton(tr("Открыть crash-reports"), this);
    auto* folderButton = new QPushButton(tr("Папка экземпляра"), this);
    auto* closeButton = new QPushButton(tr("Закрыть"), this);
    QPushButton* repairButton = nullptr;
    if (onRepair) {
        repairButton = new QPushButton(tr("Починить и запустить"), this);
    }
    buttons->addWidget(logButton);
    buttons->addWidget(reportsButton);
    buttons->addWidget(folderButton);
    buttons->addStretch(1);
    if (repairButton) {
        buttons->addWidget(repairButton);
    }
    buttons->addWidget(closeButton);
    layout->addLayout(buttons);

    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    if (repairButton) {
        connect(repairButton, &QPushButton::clicked, this, [this, onRepair = std::move(onRepair)] {
            accept();
            onRepair();
        });
    }
    connect(logButton, &QPushButton::clicked, this, [summary] {
        if (!summary.logFile.isEmpty()) {
            DesktopServices::openPath(summary.logFile);
        } else {
            DesktopServices::openPath(summary.gameRoot, true);
        }
    });
    connect(reportsButton, &QPushButton::clicked, this, [summary] { DesktopServices::openPath(summary.crashDir, true); });
    connect(folderButton, &QPushButton::clicked, this, [summary] { DesktopServices::openPath(summary.gameRoot, true); });
}
