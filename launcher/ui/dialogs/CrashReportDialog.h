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
#include <functional>

class MinecraftInstance;

class CrashReportDialog : public QDialog {
    Q_OBJECT

   public:
    explicit CrashReportDialog(MinecraftInstance* instance, QWidget* parent = nullptr, std::function<void()> onRepair = {});
};
