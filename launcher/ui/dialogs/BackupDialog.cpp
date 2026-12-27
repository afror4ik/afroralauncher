// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Afrora Launcher - Minecraft Launcher
 *  Copyright (C) 2026 afror4ik
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */

#include "BackupDialog.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSet>
#include <QVBoxLayout>

#include "Application.h"
#include "DesktopServices.h"
#include "FileSystem.h"
#include "MMCZip.h"
#include "QObjectPtr.h"
#include "archive/ExportToZipTask.h"
#include "archive/ExtractZipTask.h"
#include "minecraft/MinecraftInstance.h"
#include "tasks/Task.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ProgressDialog.h"

namespace {
QString formatSize(qint64 bytes)
{
    if (bytes >= 1024 * 1024) {
        return QString::number(bytes / (1024.0 * 1024.0), 'f', 1) + " MB";
    }
    return QString::number(qMax<qint64>(1, bytes / 1024)) + " KB";
}
}  // namespace

BackupDialog::BackupDialog(MinecraftInstance* instance, QWidget* parent) : QDialog(parent), m_instance(instance)
{
    setObjectName("BackupDialog");
    setWindowTitle(tr("Резервные копии — %1").arg(m_instance->name()));
    resize(620, 440);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(10);

    auto* title = new QLabel(tr("Резервные копии"), this);
    title->setObjectName("backupTitle");
    title->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    layout->addWidget(title);

    auto* hint = new QLabel(tr("Сохраняются миры, моды, конфиги, ресурспаки и шейдеры. Перед восстановлением автоматически создаётся копия текущего состояния."), this);
    hint->setObjectName("backupHint");
    hint->setWordWrap(true);
    hint->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    layout->addWidget(hint);

    m_list = new QListWidget(this);
    m_list->setObjectName("backupList");
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    layout->addWidget(m_list, 1);

    m_emptyLabel = new QLabel(tr("Копий пока нет — создайте первую."), this);
    m_emptyLabel->setObjectName("backupEmpty");
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    layout->addWidget(m_emptyLabel);

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    auto* createButton = new QPushButton(tr("Создать копию"), this);
    createButton->setDefault(true);
    auto* openButton = new QPushButton(tr("Открыть папку"), this);
    m_restoreButton = new QPushButton(tr("Восстановить"), this);
    m_deleteButton = new QPushButton(tr("Удалить"), this);
    auto* closeButton = new QPushButton(tr("Закрыть"), this);
    buttons->addWidget(createButton);
    buttons->addWidget(openButton);
    buttons->addStretch(1);
    buttons->addWidget(m_restoreButton);
    buttons->addWidget(m_deleteButton);
    buttons->addWidget(closeButton);
    layout->addLayout(buttons);

    connect(createButton, &QPushButton::clicked, this, &BackupDialog::createBackup);
    connect(openButton, &QPushButton::clicked, this, &BackupDialog::openFolder);
    connect(m_restoreButton, &QPushButton::clicked, this, &BackupDialog::restoreBackup);
    connect(m_deleteButton, &QPushButton::clicked, this, &BackupDialog::deleteBackup);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_list, &QListWidget::currentItemChanged, this, [this] {
        const bool hasSelection = m_list->currentItem() != nullptr;
        m_restoreButton->setEnabled(hasSelection);
        m_deleteButton->setEnabled(hasSelection);
    });
    connect(m_list, &QListWidget::itemDoubleClicked, this, &BackupDialog::restoreBackup);

    refreshList();
}

void BackupDialog::refreshList()
{
    m_list->clear();
    const QDir dir(FS::PathCombine(m_instance->instanceRoot(), "backups"));
    const auto entries = dir.entryInfoList({ "*.zip" }, QDir::Files, QDir::Time);
    for (const auto& info : entries) {
        auto* item = new QListWidgetItem(
            QString("%1\n%2 · %3").arg(info.fileName(), info.lastModified().toString("dd.MM.yyyy HH:mm"), formatSize(info.size())),
            m_list);
        item->setData(Qt::UserRole, info.absoluteFilePath());
        item->setToolTip(info.absoluteFilePath());
    }
    const bool empty = m_list->count() == 0;
    m_emptyLabel->setVisible(empty);
    m_list->setVisible(!empty);
    m_restoreButton->setEnabled(false);
    m_deleteButton->setEnabled(false);
    if (!empty) {
        m_list->setCurrentRow(0);
    }
}

bool BackupDialog::makeBackup(BaseInstance* instance, const QString& prefix, QWidget* parent, QString* outputPath)
{
    const QString rootPath = instance->instanceRoot();
    const QString backupsPath = FS::PathCombine(rootPath, "backups");
    if (!FS::ensureFolderPathExists(backupsPath)) {
        CustomMessageBox::selectable(parent, tr("Ошибка"), tr("Не удалось создать папку резервных копий."), QMessageBox::Critical)->exec();
        return false;
    }

    QString output = FS::PathCombine(backupsPath, prefix + QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss") + ".zip");
    for (int i = 1; QFileInfo::exists(output); i++) {
        output = FS::PathCombine(backupsPath, prefix + QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss") + QString("-%1.zip").arg(i));
    }

    const QDir root(rootPath);
    QString gamePrefix = root.relativeFilePath(instance->gameRoot()).replace('\\', '/');
    if (gamePrefix == ".")
        gamePrefix.clear();
    const QSet<QString> allowedDirs = { "saves", "mods", "config", "resourcepacks", "shaderpacks" };
    auto exclude = [&root, &allowedDirs, gamePrefix](const QFileInfo& info) {
        const QString relative = root.relativeFilePath(info.absoluteFilePath());
        if (relative.startsWith("backups/")) {
            return true;
        }
        if (!relative.contains('/')) {
            return false;
        }
        if (!gamePrefix.isEmpty()) {
            if (!relative.startsWith(gamePrefix + '/')) {
                return true;
            }
            const QString gameRelative = relative.mid(gamePrefix.size() + 1);
            return gameRelative.contains('/') && !allowedDirs.contains(gameRelative.section('/', 0, 0));
        }
        return !allowedDirs.contains(relative.section('/', 0, 0));
    };

    QFileInfoList files;
    if (!MMCZip::collectFileListRecursively(rootPath, nullptr, &files, exclude)) {
        CustomMessageBox::selectable(parent, tr("Ошибка"), tr("Не удалось собрать файлы экземпляра."), QMessageBox::Critical)->exec();
        return false;
    }

    auto task = makeShared<MMCZip::ExportToZipTask>(output, rootPath, files, "", true);
    QString error;
    QObject::connect(task.get(), &Task::failed, parent, [&error](QString reason) { error = std::move(reason); });

    ProgressDialog progress(parent);
    progress.execWithTask(task.get());
    if (!QFileInfo::exists(output)) {
        CustomMessageBox::selectable(parent, tr("Ошибка"), error.isEmpty() ? tr("Не удалось создать резервную копию.") : error,
                                     QMessageBox::Critical)
            ->exec();
        return false;
    }
    if (outputPath) {
        *outputPath = output;
    }
    return true;
}

QString BackupDialog::writeBackup(const QString& prefix)
{
    QString output;
    return makeBackup(m_instance, prefix, this, &output) ? output : QString();
}

void BackupDialog::createBackup()
{
    if (m_instance->isRunning()) {
        CustomMessageBox::selectable(this, tr("Игра запущена"), tr("Остановите игру перед созданием резервной копии."), QMessageBox::Warning)
            ->exec();
        return;
    }
    if (writeBackup("backup-").isEmpty()) {
        return;
    }
    refreshList();
}

void BackupDialog::restoreBackup()
{
    if (m_instance->isRunning()) {
        CustomMessageBox::selectable(this, tr("Игра запущена"), tr("Остановите игру перед восстановлением резервной копии."), QMessageBox::Warning)
            ->exec();
        return;
    }
    auto* item = m_list->currentItem();
    if (!item) {
        return;
    }
    const QString path = item->data(Qt::UserRole).toString();
    const auto answer = CustomMessageBox::selectable(
                            this, tr("Восстановить копию?"),
                            tr("Файлы из копии «%1» будут восстановлены поверх текущих.\nПеред восстановлением автоматически создаётся копия текущего состояния.")
                                .arg(QFileInfo(path).fileName()),
                            QMessageBox::Question, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                            ->exec();
    if (answer != QMessageBox::Yes) {
        return;
    }
    if (writeBackup("backup-pre-restore-").isEmpty()) {
        return;
    }

    auto task = makeShared<MMCZip::ExtractZipTask>(path, QDir(m_instance->instanceRoot()));
    QString error;
    connect(task.get(), &Task::failed, this, [&error](QString reason) { error = std::move(reason); });
    ProgressDialog progress(this);
    const int result = progress.execWithTask(task.get());
    refreshList();
    if (result != QDialog::Accepted) {
        CustomMessageBox::selectable(this, tr("Ошибка"), error.isEmpty() ? tr("Не удалось восстановить резервную копию.") : error,
                                     QMessageBox::Critical)
            ->exec();
        return;
    }
    CustomMessageBox::selectable(this, tr("Готово"), tr("Резервная копия восстановлена."), QMessageBox::Information)->exec();
}

void BackupDialog::deleteBackup()
{
    auto* item = m_list->currentItem();
    if (!item) {
        return;
    }
    const QString path = item->data(Qt::UserRole).toString();
    const auto answer = CustomMessageBox::selectable(this, tr("Удалить копию?"),
                                                     tr("Удалить резервную копию «%1»?").arg(QFileInfo(path).fileName()),
                                                     QMessageBox::Question, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                            ->exec();
    if (answer == QMessageBox::Yes) {
        QFile::remove(path);
        refreshList();
    }
}

void BackupDialog::openFolder()
{
    const QString path = FS::PathCombine(m_instance->instanceRoot(), "backups");
    FS::ensureFolderPathExists(path);
    DesktopServices::openPath(path);
}
