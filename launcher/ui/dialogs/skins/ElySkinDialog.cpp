// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Afrora Launcher - Minecraft Launcher
 *  Copyright (C) 2026 afror4ik
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */

#include "ElySkinDialog.h"

#include <QEventLoop>
#include <QFile>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include "DesktopServices.h"

ElySkinDialog::ElySkinDialog(QWidget* parent, MinecraftAccountPtr acct)
    : QDialog(parent), m_acct(acct), m_nam(new QNetworkAccessManager(this))
{
    setObjectName("ElySkinDialog");
    setWindowTitle(tr("Скин Ely.by — %1").arg(acct->profileName()));
    resize(460, 540);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(10);

    auto* title = new QLabel(tr("Скин Ely.by"), this);
    title->setObjectName("elySkinTitle");
    layout->addWidget(title);

    m_info = new QLabel(this);
    m_info->setObjectName("elySkinInfo");
    m_info->setWordWrap(true);
    layout->addWidget(m_info);

    m_preview = new SkinOpenGLWindow(this, palette().color(QPalette::Normal, QPalette::Base));
    auto* container = QWidget::createWindowContainer(m_preview, this);
    container->setObjectName("elySkinPreview");
    container->setMinimumSize(260, 320);
    layout->addWidget(container, 1);

    m_status = new QLabel(this);
    m_status->setObjectName("elySkinStatus");
    m_status->setWordWrap(true);
    layout->addWidget(m_status);

    auto* buttons = new QHBoxLayout();
    auto* refresh = new QPushButton(tr("Обновить"), this);
    auto* openSite = new QPushButton(tr("Сменить на Ely.by"), this);
    auto* close = new QPushButton(tr("Закрыть"), this);
    openSite->setDefault(true);
    buttons->addWidget(refresh);
    buttons->addStretch();
    buttons->addWidget(openSite);
    buttons->addWidget(close);
    layout->addLayout(buttons);

    connect(refresh, &QPushButton::clicked, this, &ElySkinDialog::reload);
    connect(openSite, &QPushButton::clicked, this, [] { DesktopServices::openUrl(QUrl("https://ely.by/skins")); });
    connect(close, &QPushButton::clicked, this, &QDialog::accept);

    reload();
}

ElySkinDialog::~ElySkinDialog()
{
    delete m_preview;
}

SkinModel* ElySkinDialog::getSelectedSkin()
{
    return m_skin.isValid() ? &m_skin : nullptr;
}

QHash<QString, QImage> ElySkinDialog::capes()
{
    QHash<QString, QImage> result;
    if (!m_cape.isNull()) {
        result.insert("ely", m_cape);
    }
    return result;
}

bool ElySkinDialog::fetch(const QUrl& url, QByteArray& out, int& status)
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, "AfroraLauncher");
    request.setTransferTimeout(15000);
    QNetworkReply* reply = m_nam->get(request);
    QEventLoop loop;
    connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();
    status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    out = reply->readAll();
    bool ok = reply->error() == QNetworkReply::NoError;
    reply->deleteLater();
    return ok;
}

void ElySkinDialog::reload()
{
    const QString nick = m_acct->profileName();
    m_status->setText(tr("Загружаю скин…"));
    m_info->setText(nick);

    QByteArray json;
    int status = 0;
    const QUrl metaUrl(QString("https://skinsystem.ely.by/textures/%1").arg(QString::fromLatin1(QUrl::toPercentEncoding(nick))));
    if (!fetch(metaUrl, json, status)) {
        showError(tr("Не удалось получить данные скина с Ely.by (HTTP %1).").arg(status));
        return;
    }
    if (status == 204 || json.trimmed().isEmpty()) {
        showError(tr("У аккаунта %1 не установлен скин Ely.by.").arg(nick));
        return;
    }
    QJsonParseError parseError;
    const auto root = QJsonDocument::fromJson(json, &parseError).object();
    if (parseError.error != QJsonParseError::NoError) {
        showError(tr("Ely.by вернул некорректный ответ."));
        return;
    }

    const auto skinObj = root.value("SKIN").toObject();
    const QString skinUrl = skinObj.value("url").toString();
    const bool slim = skinObj.value("metadata").toObject().value("model").toString() == "slim";
    if (skinUrl.isEmpty()) {
        showError(tr("У аккаунта %1 не установлен скин Ely.by.").arg(nick));
        return;
    }

    QByteArray png;
    int skinStatus = 0;
    if (!fetch(QUrl(skinUrl), png, skinStatus) || skinStatus != 200) {
        showError(tr("Не удалось скачать текстуру скина (HTTP %1).").arg(skinStatus));
        return;
    }

    m_cape = QImage();
    const QString capeUrl = root.value("CAPE").toObject().value("url").toString();
    if (!capeUrl.isEmpty()) {
        QByteArray capePng;
        int capeStatus = 0;
        if (fetch(QUrl(capeUrl), capePng, capeStatus) && capeStatus == 200) {
            m_cape = QImage::fromData(capePng);
        }
    }

    showSkin(png, slim);
}

void ElySkinDialog::showSkin(const QByteArray& png, bool slim)
{
    const QString path = m_tempDir.filePath("ely_skin.png");
    QFile file(path);
    if (!m_tempDir.isValid() || !file.open(QIODevice::WriteOnly) || file.write(png) != png.size()) {
        showError(tr("Не удалось сохранить текстуру скина во временный файл."));
        return;
    }
    file.close();

    SkinModel skin(path);
    skin.setModel(slim ? SkinModel::SLIM : SkinModel::CLASSIC);
    if (!skin.isValid()) {
        showError(tr("Ely.by вернул файл, не похожий на скин Minecraft."));
        return;
    }
    m_skin = skin;
    m_skin.setCapeId(m_cape.isNull() ? QString() : QStringLiteral("ely"));

    m_info->setText(tr("%1 · %2").arg(m_acct->profileName(), slim ? tr("тонкие руки") : tr("классическая модель")));
    m_status->setText(tr("Текущий скин загружен с skinsystem.ely.by"));
    m_preview->updateScene(&m_skin);
    if (!m_cape.isNull()) {
        m_preview->updateCape(m_cape);
    }
}

void ElySkinDialog::showError(const QString& message)
{
    m_status->setText(message);
}
