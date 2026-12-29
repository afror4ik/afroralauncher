// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2025 TheKodeToad <TheKodeToad@proton.me>
 *  Copyright (C) 2022 Tayou <git@tayou.org>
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

#include "AppearanceWidget.h"
#include "ui_AppearanceWidget.h"

#include <QApplication>
#include <QGraphicsOpacityEffect>
#include <QPainter>
#include <QPixmap>
#include <QSignalBlocker>
#include "BuildConfig.h"
#include "ui/themes/CatPack.h"
#include "ui/themes/IconTheme.h"
#include "ui/themes/ITheme.h"
#include "ui/themes/ThemeManager.h"

#include <Application.h>
#include "settings/SettingsObject.h"

namespace {
const QString kExperimentalStyleId = QStringLiteral("__afrora_experimental__");
}

AppearanceWidget::AppearanceWidget(bool themesOnly, QWidget* parent)
    : QWidget(parent), m_ui(new Ui::AppearanceWidget), m_themesOnly(themesOnly)
{
    m_ui->setupUi(this);

    connect(m_ui->enableCatCheckBox, &QCheckBox::toggled, m_ui->catSettingsBox, &QWidget::setEnabled);

    m_ui->catPreview->setGraphicsEffect(new QGraphicsOpacityEffect(this));

    m_defaultFormat = QTextCharFormat(m_ui->consolePreview->currentCharFormat());

    auto makeSwatch = [](const QColor& color) {
        QPixmap pixmap(14, 14);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawRoundedRect(1, 1, 12, 12, 4, 4);
        painter.end();
        return QIcon(pixmap);
    };
    const QList<QPair<QString, QString>> accents = {
        { tr("Изумрудный"), "#1bd96a" }, { tr("Небесный"), "#38bdf8" }, { tr("Лавандовый"), "#a78bfa" },
        { tr("Розовый"), "#f472b6" },    { tr("Оранжевый"), "#fb923c" }, { tr("Красный"), "#f87171" },
        { tr("Золотой"), "#facc15" },    { tr("Бирюзовый"), "#2dd4bf" },
    };
    for (const auto& [name, color] : accents) {
        m_ui->accentColorComboBox->addItem(makeSwatch(QColor(color)), name, color);
    }
    const int accentIndex = m_ui->accentColorComboBox->findData(APPLICATION->settings()->get("AccentColor").toString());
    m_ui->accentColorComboBox->setCurrentIndex(accentIndex < 0 ? 0 : accentIndex);

    m_ui->cardSizeComboBox->addItem(tr("Маленькие"), 110);
    m_ui->cardSizeComboBox->addItem(tr("Средние"), 140);
    m_ui->cardSizeComboBox->addItem(tr("Большие"), 170);

    if (themesOnly) {
        m_ui->catPackLabel->hide();
        m_ui->catPackComboBox->hide();
        m_ui->accentColorLabel->hide();
        m_ui->accentColorComboBox->hide();
        m_ui->settingsBox->hide();
        m_ui->consolePreview->hide();
        m_ui->catPreview->hide();
        loadThemeSettings();
    } else {
        loadSettings();
        loadThemeSettings();

        updateConsolePreview();
        updateCatPreview();
    }

    connect(m_ui->fontSizeBox, &QSpinBox::valueChanged, this, &AppearanceWidget::updateConsolePreview);
    connect(m_ui->consoleFont, &QFontComboBox::currentFontChanged, this, &AppearanceWidget::updateConsolePreview);

    connect(m_ui->iconsComboBox, &QComboBox::currentIndexChanged, this, &AppearanceWidget::applyIconTheme);
    connect(m_ui->widgetStyleComboBox, &QComboBox::currentIndexChanged, this, &AppearanceWidget::applyWidgetTheme);
    connect(m_ui->catPackComboBox, &QComboBox::currentIndexChanged, this, &AppearanceWidget::applyCatTheme);
    connect(m_ui->catOpacitySlider, &QAbstractSlider::valueChanged, this, &AppearanceWidget::updateCatPreview);

    connect(m_ui->accentColorComboBox, &QComboBox::currentIndexChanged, this, [this](int index) {
        auto settings = APPLICATION->settings();
        if (!settings->get("ExperimentalModrinthStyle").toBool()) {
            return;
        }
        const QString color = m_ui->accentColorComboBox->itemData(index).toString();
        if (settings->get("AccentColor").toString() != color) {
            settings->set("AccentColor", color);
            APPLICATION->themeManager()->applyCurrentlySelectedTheme();
        }
    });
    connect(m_ui->cardSizeComboBox, &QComboBox::currentIndexChanged, this, [this](int index) {
        auto settings = APPLICATION->settings();
        const int value = m_ui->cardSizeComboBox->itemData(index).toInt();
        if (value && settings->get("InstanceCardSize").toInt() != value) {
            settings->set("InstanceCardSize", value);
            emit APPLICATION->instanceCardSizeChanged();
        }
    });
}

AppearanceWidget::~AppearanceWidget()
{
    delete m_ui;
}

void AppearanceWidget::applySettings()
{
    SettingsObject* settings = APPLICATION->settings();
    QString consoleFontFamily = m_ui->consoleFont->currentFont().family();
    settings->set("ConsoleFont", consoleFontFamily);
    settings->set("ConsoleFontSize", m_ui->fontSizeBox->value());
    const bool catEnabled = m_ui->enableCatCheckBox->isChecked();
    settings->set("EnableCat", catEnabled);
    if (!catEnabled) {
        settings->set("TheCat", false);
    }
    settings->set("CatOpacity", m_ui->catOpacitySlider->value());
    auto catFit = m_ui->catFitComboBox->currentIndex();
    settings->set("CatFit", catFit == 0 ? "fit" : catFit == 1 ? "fill" : "strech");
    settings->set("CatButtonVisible", !m_ui->hideCatButtonCheckBox->isChecked());
    settings->set("AccentColor", m_ui->accentColorComboBox->currentData().toString());
    settings->set("InstanceCardSize", m_ui->cardSizeComboBox->currentData().toInt());
}

void AppearanceWidget::loadSettings()
{
    SettingsObject* settings = APPLICATION->settings();
    QString fontFamily = settings->get("ConsoleFont").toString();
    QFont consoleFont(fontFamily);
    m_ui->consoleFont->setCurrentFont(consoleFont);

    bool conversionOk = true;
    int fontSize = settings->get("ConsoleFontSize").toInt(&conversionOk);
    if (!conversionOk) {
        fontSize = 11;
    }
    m_ui->fontSizeBox->setValue(fontSize);

    m_ui->enableCatCheckBox->setChecked(settings->get("EnableCat").toBool());
    m_ui->catOpacitySlider->setValue(settings->get("CatOpacity").toInt());

    auto catFit = settings->get("CatFit").toString();
    m_ui->catFitComboBox->setCurrentIndex(catFit == "fit" ? 0 : catFit == "fill" ? 1 : 2);
    m_ui->hideCatButtonCheckBox->setChecked(!settings->get("CatButtonVisible").toBool());
    const int accentIndex = m_ui->accentColorComboBox->findData(settings->get("AccentColor").toString());
    m_ui->accentColorComboBox->setCurrentIndex(accentIndex < 0 ? 0 : accentIndex);
    const int cardIndex = m_ui->cardSizeComboBox->findData(settings->get("InstanceCardSize").toInt());
    m_ui->cardSizeComboBox->setCurrentIndex(cardIndex < 0 ? 1 : cardIndex);
}

void AppearanceWidget::retranslateUi()
{
    m_ui->retranslateUi(this);
}

void AppearanceWidget::applyIconTheme(int index)
{
    auto settings = APPLICATION->settings();
    auto originalIconTheme = settings->get("IconTheme").toString();
    auto newIconTheme = m_ui->iconsComboBox->itemData(index).toString();
    if (originalIconTheme != newIconTheme) {
        settings->set("IconTheme", newIconTheme);
        APPLICATION->themeManager()->applyCurrentlySelectedTheme();
    }
}

void AppearanceWidget::applyWidgetTheme(int index)
{
    auto settings = APPLICATION->settings();
    const QString selected = m_ui->widgetStyleComboBox->itemData(index).toString();
    const bool experimental = selected == kExperimentalStyleId;
    bool changed = false;
    if (settings->get("ExperimentalModrinthStyle").toBool() != experimental) {
        settings->set("ExperimentalModrinthStyle", experimental);
        changed = true;
    }
    if (!experimental) {
        const QString originalAppTheme = settings->get("ApplicationTheme").toString();
        if (originalAppTheme != selected) {
            settings->set("ApplicationTheme", selected);
            changed = true;
        }
    }
    updateExperimentalControls();
    if (changed) {
        APPLICATION->themeManager()->applyCurrentlySelectedTheme();
    }
    if (syncIconThemeWithPalette()) {
        APPLICATION->themeManager()->setIconTheme(APPLICATION->settings()->get("IconTheme").toString());
    }

    updateConsolePreview();
}

void AppearanceWidget::updateExperimentalControls()
{
    const bool visible = !m_themesOnly && m_ui->widgetStyleComboBox->currentData().toString() == kExperimentalStyleId;
    m_ui->accentColorLabel->setVisible(visible);
    m_ui->accentColorComboBox->setVisible(visible);
    m_ui->cardSizeLabel->setVisible(visible);
    m_ui->cardSizeComboBox->setVisible(visible);
}

bool AppearanceWidget::syncIconThemeWithPalette()
{
    auto* settings = APPLICATION->settings();
    const QString icon = settings->get("IconTheme").toString();
    const bool lightBackground = QApplication::palette().color(QPalette::Window).lightnessF() > 0.5;
    QString target;
    if (lightBackground) {
        if (icon == "Afrora" || icon == "pe_light") {
            target = "pe_dark";
        }
    } else if (icon == "pe_dark") {
        target = m_ui->iconsComboBox->findData(QStringLiteral("Afrora")) >= 0 ? QStringLiteral("Afrora") : QStringLiteral("pe_light");
    }
    if (target.isEmpty() || target == icon) {
        return false;
    }
    settings->set("IconTheme", target);
    const int index = m_ui->iconsComboBox->findData(target);
    if (index >= 0) {
        const QSignalBlocker blocker(m_ui->iconsComboBox);
        m_ui->iconsComboBox->setCurrentIndex(index);
    }
    return true;
}

void AppearanceWidget::applyCatTheme(int index)
{
    auto settings = APPLICATION->settings();
    auto originalCat = settings->get("BackgroundCat").toString();
    auto newCat = m_ui->catPackComboBox->itemData(index).toString();
    if (originalCat != newCat) {
        settings->set("BackgroundCat", newCat);
    }

    APPLICATION->currentCatChanged(index);
    updateCatPreview();
}

void AppearanceWidget::loadThemeSettings()
{
    APPLICATION->themeManager()->refresh();

    m_ui->iconsComboBox->blockSignals(true);
    m_ui->widgetStyleComboBox->blockSignals(true);
    m_ui->catPackComboBox->blockSignals(true);

    m_ui->iconsComboBox->clear();
    m_ui->widgetStyleComboBox->clear();
    m_ui->catPackComboBox->clear();

    SettingsObject* settings = APPLICATION->settings();

    // Only a small, curated set of appearance choices is exposed; legacy/custom duplicates stay hidden.
    const QString currentIconTheme = settings->get("IconTheme").toString();
    const auto iconThemes = APPLICATION->themeManager()->getValidIconThemes();
    bool iconMatched = false;
    for (const QString& id : { "Afrora", "pe_colored", "pe_dark" }) {
        IconTheme* found = nullptr;
        for (IconTheme* theme : iconThemes) {
            if (theme->id() == id) {
                found = theme;
                break;
            }
        }
        if (!found) {
            continue;
        }
        const int row = m_ui->iconsComboBox->count();
        m_ui->iconsComboBox->addItem(QIcon(found->path() + "/scalable/settings"), found->name(), found->id());
        if (currentIconTheme == found->id()) {
            m_ui->iconsComboBox->setCurrentIndex(row);
            iconMatched = true;
        }
    }
    bool iconsChanged = false;
    if (!iconMatched) {
        int fallback = m_ui->iconsComboBox->findData(QStringLiteral("Afrora"));
        if (fallback < 0) {
            fallback = m_ui->iconsComboBox->findData(QStringLiteral("pe_colored"));
        }
        if (fallback >= 0) {
            m_ui->iconsComboBox->setCurrentIndex(fallback);
            settings->set("IconTheme", m_ui->iconsComboBox->itemData(fallback).toString());
            iconsChanged = true;
        }
    }

    const QString currentTheme = settings->get("ApplicationTheme").toString();
    const auto themes = APPLICATION->themeManager()->getValidApplicationThemes();
    bool themeMatched = false;
    for (const QString& id : { "system", "dark", "bright" }) {
        ITheme* found = nullptr;
        for (ITheme* theme : themes) {
            if (theme->id() == id) {
                found = theme;
                break;
            }
        }
        if (!found) {
            continue;
        }
        const int row = m_ui->widgetStyleComboBox->count();
        m_ui->widgetStyleComboBox->addItem(found->name(), found->id());
        if (!found->tooltip().isEmpty()) {
            m_ui->widgetStyleComboBox->setItemData(row, found->tooltip(), Qt::ToolTipRole);
        }
        if (currentTheme == found->id()) {
            m_ui->widgetStyleComboBox->setCurrentIndex(row);
            themeMatched = true;
        }
    }
    const int experimentalIndex = m_ui->widgetStyleComboBox->count();
    m_ui->widgetStyleComboBox->addItem(tr("Experimental style"), kExperimentalStyleId);
    m_ui->widgetStyleComboBox->setItemData(
        experimentalIndex, tr("Changes the launcher layout, instance cards and colors to an alternative experimental design."),
        Qt::ToolTipRole);

    const bool experimental = settings->get("ExperimentalModrinthStyle").toBool();
    bool themeChanged = false;
    if (experimental) {
        m_ui->widgetStyleComboBox->setCurrentIndex(experimentalIndex);
    } else if (!themeMatched) {
        const QString fallbackId = QApplication::palette().color(QPalette::Window).lightnessF() > 0.5 ? QStringLiteral("bright")
                                                                                                     : QStringLiteral("dark");
        int fallback = m_ui->widgetStyleComboBox->findData(fallbackId);
        if (fallback < 0) {
            fallback = 0;
        }
        if (fallback >= 0) {
            m_ui->widgetStyleComboBox->setCurrentIndex(fallback);
            settings->set("ApplicationTheme", m_ui->widgetStyleComboBox->itemData(fallback).toString());
            themeChanged = true;
        }
    }

    if (!m_themesOnly) {
        const QString currentCat = settings->get("BackgroundCat").toString();
        const auto cats = APPLICATION->themeManager()->getValidCatPacks();
        for (int i = 0; i < cats.count(); ++i) {
            const CatPack* cat = cats[i];

            QIcon catIcon = QIcon(QString("%1").arg(cat->path()));
            m_ui->catPackComboBox->addItem(catIcon, cat->name(), cat->id());

            if (currentCat == cat->id())
                m_ui->catPackComboBox->setCurrentIndex(i);
        }
    }

    m_ui->iconsComboBox->blockSignals(false);
    m_ui->widgetStyleComboBox->blockSignals(false);
    m_ui->catPackComboBox->blockSignals(false);
    updateExperimentalControls();
    if (iconsChanged || themeChanged) {
        APPLICATION->themeManager()->applyCurrentlySelectedTheme();
    }
    if (syncIconThemeWithPalette()) {
        APPLICATION->themeManager()->setIconTheme(APPLICATION->settings()->get("IconTheme").toString());
    }
}

void AppearanceWidget::updateConsolePreview()
{
    const LogColors& colors = APPLICATION->themeManager()->getLogColors();

    int fontSize = m_ui->fontSizeBox->value();
    QString fontFamily = m_ui->consoleFont->currentFont().family();
    m_ui->consolePreview->clear();
    m_defaultFormat.setFont(QFont(fontFamily, fontSize));

    auto print = [this, colors](const QString& message, MessageLevel level) {
        QTextCharFormat format(m_defaultFormat);

        QColor bg = colors.background.value(level);
        QColor fg = colors.foreground.value(level);

        if (bg.isValid())
            format.setBackground(bg);

        if (fg.isValid())
            format.setForeground(fg);

        // append a paragraph/line
        auto workCursor = m_ui->consolePreview->textCursor();
        workCursor.movePosition(QTextCursor::End);
        workCursor.insertText(message, format);
        workCursor.insertBlock();
    };

    print(QString("%1 version: %2\n").arg(BuildConfig.LAUNCHER_DISPLAYNAME, BuildConfig.printableVersionString()), MessageLevel::Launcher);

    QDate today = QDate::currentDate();

    if (today.month() == 10 && today.day() == 31)
        print(tr("[ERROR] OOoooOOOoooo! A spooky error!"), MessageLevel::Error);
    else
        print(tr("[ERROR] A spooky error!"), MessageLevel::Error);

    print(tr("[INFO] A harmless message..."), MessageLevel::Info);
    print(tr("[WARN] A not so spooky warning."), MessageLevel::Warning);
    print(tr("[DEBUG] A secret debugging message..."), MessageLevel::Debug);
    print(tr("[FATAL] A terrifying fatal error!"), MessageLevel::Fatal);
}

void AppearanceWidget::updateCatPreview()
{
    QIcon catPackIcon(APPLICATION->themeManager()->getCatPack());
    m_ui->catPreview->setIcon(catPackIcon);

    auto effect = dynamic_cast<QGraphicsOpacityEffect*>(m_ui->catPreview->graphicsEffect());
    if (effect)
        effect->setOpacity(m_ui->catOpacitySlider->value() / 100.0);
}
