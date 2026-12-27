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
#include <QHash>
#include <QImage>
#include <QTemporaryDir>

#include "minecraft/auth/MinecraftAccount.h"
#include "minecraft/skins/SkinModel.h"
#include "ui/dialogs/skins/draw/SkinOpenGLWindow.h"

class QLabel;
class QNetworkAccessManager;

// Preview of the account's current Ely.by skin as a rotatable 3D player model.
class ElySkinDialog : public QDialog, public SkinProvider {
    Q_OBJECT

   public:
    explicit ElySkinDialog(QWidget* parent, MinecraftAccountPtr acct);
    ~ElySkinDialog() override;

    SkinModel* getSelectedSkin() override;
    QHash<QString, QImage> capes() override;

   private:
    void reload();
    void showError(const QString& message);
    void showSkin(const QByteArray& png, bool slim);
    bool fetch(const QUrl& url, QByteArray& out, int& status);

    MinecraftAccountPtr m_acct;
    QNetworkAccessManager* m_nam;
    QTemporaryDir m_tempDir;
    SkinModel m_skin;
    QImage m_cape;
    SkinOpenGLWindow* m_preview = nullptr;
    QLabel* m_info = nullptr;
    QLabel* m_status = nullptr;
};
