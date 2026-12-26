// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Afrora Launcher - Minecraft Launcher
 *  Copyright (C) 2026 afror4ik
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */

#pragma once

#include <QDialog>

class BaseInstance;
class MinecraftInstance;
class QLabel;
class QListWidget;
class QPushButton;

class BackupDialog : public QDialog {
    Q_OBJECT

   public:
    explicit BackupDialog(MinecraftInstance* instance, QWidget* parent = nullptr);
    static bool makeBackup(BaseInstance* instance, const QString& prefix, QWidget* parent, QString* outputPath = nullptr);

   private:
    void refreshList();
    QString writeBackup(const QString& prefix);
    void createBackup();
    void restoreBackup();
    void deleteBackup();
    void openFolder();

    MinecraftInstance* m_instance;
    QListWidget* m_list = nullptr;
    QLabel* m_emptyLabel = nullptr;
    QPushButton* m_restoreButton = nullptr;
    QPushButton* m_deleteButton = nullptr;
};
