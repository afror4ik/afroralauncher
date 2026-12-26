// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Afrora Launcher - Minecraft Launcher
 *  Copyright (C) 2026 afror4ik
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */

#include "OfflineSessionServer.h"

#include <QDebug>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSharedPointer>
#include <QTcpSocket>
#include <QUrl>

#include "minecraft/auth/MinecraftAccount.h"

namespace {
constexpr int kMaxRequestSize = 1024 * 1024;

// authlib 10.x (Minecraft 26.2+) resolves every endpoint from a single discovery document.
// Only the session endpoints are redirected to this local server; Ely.by/Mojang endpoints
// are left untouched so skins and public keys keep working.
const char kElyDiscoveryTemplate[] = R"JSON({
  "environment": "elyby",
  "product": "minecraft",
  "discovery": {
    "authentication": {"endpoints": {"getPublicKeys": {"uri": "https://account.ely.by/api/mojang/services/publickeys"}}},
    "session": {"endpoints": {
      "getProfileById": {"uri": "__PROFILE__"},
      "verify": {"uri": "__VERIFY__"},
      "join": {"uri": "__JOIN__"}
    }},
    "player": {"endpoints": {
      "getAttributes": {"uri": "https://ely.by/api/api.minecraftservices.com/player/attributes"},
      "getFriends": {"uri": "https://ely.by/api/api.minecraftservices.com/friends"},
      "getCertificates": {"uri": "https://account.ely.by/api/mojang/services/player/certificates"},
      "updateAttributes": {"uri": "https://ely.by/api/api.minecraftservices.com/player/attributes"},
      "updateFriends": {"uri": "https://ely.by/api/api.minecraftservices.com/friends"}
    }},
    "profiles": {"endpoints": {
      "getManyByName": {"uri": "https://account.ely.by/api/mojang/services/minecraft/profile/lookup/bulk/byname"},
      "getByName": {"uri": "https://account.ely.by/api/mojang/services/minecraft/profile/lookup/name/{name}"},
      "getTexture": {"validUris": [
        "https://textures.minecraft.net/texture/{textureId}",
        "http://textures.minecraft.net/texture/{textureId}",
        "https://ely.by/storage/skins/{textureId}",
        "http://ely.by/storage/skins/{textureId}"
      ]}
    }},
    "telemetry": {"endpoints": []}
  }
})JSON";

const char kMojangDiscoveryTemplate[] = R"JSON({
  "environment": "prod",
  "product": "minecraft",
  "discovery": {
    "authentication": {"endpoints": {
      "getPublicKeys": {"uri": "https://api.minecraftservices.com/publickeys"},
      "loginXbox": {"uri": "https://api.minecraftservices.com/authentication/login_with_xbox"}
    }},
    "session": {"endpoints": {
      "getProfileById": {"uri": "__PROFILE__"},
      "verify": {"uri": "__VERIFY__"},
      "join": {"uri": "__JOIN__"}
    }},
    "player": {"endpoints": {
      "updatePresence": {"uri": "https://api.minecraftservices.com/presence"},
      "sendReport": {"uri": "https://api.minecraftservices.com/player/report"},
      "getAttributes": {"uri": "https://api.minecraftservices.com/player/attributes"},
      "getFriends": {"uri": "https://api.minecraftservices.com/friends"},
      "getCertificates": {"uri": "https://api.minecraftservices.com/player/certificates"},
      "updateAttributes": {"uri": "https://api.minecraftservices.com/player/attributes"},
      "updateFriends": {"uri": "https://api.minecraftservices.com/friends"},
      "getBlocklist": {"uri": "https://api.minecraftservices.com/privacy/blocklist"}
    }},
    "profiles": {"endpoints": {
      "getManyByName": {"uri": "https://api.mojang.com/profiles/minecraft"},
      "getByName": {"uri": "https://api.mojang.com/users/profiles/minecraft/{name}"},
      "getTexture": {"validUris": [
        "https://textures.minecraft.net/texture/{textureId}",
        "http://textures.minecraft.net/texture/{textureId}"
      ]}
    }},
    "telemetry": {"endpoints": {"sendEvents": {"uri": "https://api.minecraftservices.com/events"}}}
  }
})JSON";

QString queryValue(const QString& query, const QString& key)
{
    for (const auto& part : query.split('&', Qt::SkipEmptyParts)) {
        const int eq = part.indexOf('=');
        const QString name = part.left(eq);
        if (name == key) {
            return QUrl::fromPercentEncoding(part.mid(eq + 1).toUtf8());
        }
    }
    return {};
}

QByteArray discoveryJson(bool ely, const QString& base)
{
    QByteArray json = ely ? QByteArray(kElyDiscoveryTemplate) : QByteArray(kMojangDiscoveryTemplate);
    json.replace("__JOIN__", base.toUtf8() + "/session/join");
    json.replace("__VERIFY__", base.toUtf8() + "/session/hasJoined");
    json.replace("__PROFILE__", base.toUtf8() + "/session/profile/{profileId}");
    return json;
}
}  // namespace

OfflineSessionServer& OfflineSessionServer::instance()
{
    static OfflineSessionServer server;
    return server;
}

OfflineSessionServer::OfflineSessionServer(QObject* parent) : QObject(parent) {}

bool OfflineSessionServer::ensureStarted()
{
    if (m_port != 0) {
        return true;
    }
    if (!m_server.listen(QHostAddress::LocalHost, 0)) {
        qWarning() << "Offline session server failed to listen:" << m_server.errorString();
        return false;
    }
    m_port = m_server.serverPort();
    connect(&m_server, &QTcpServer::newConnection, this, &OfflineSessionServer::onNewConnection);
    return true;
}

QStringList OfflineSessionServer::javaArguments(bool elyPatch)
{
    QStringList args;
    if (!ensureStarted()) {
        return args;
    }

    const QString base = QStringLiteral("http://127.0.0.1:%1").arg(m_port);

    // authlib 3-5 need all four hosts, 6-8 use session/services, 9 also needs profiles,
    // 10.x only reads discovery.host. Passing the union keeps every version working.
    if (elyPatch) {
        args << "-Dminecraft.api.auth.host=https://account.ely.by/api/authserver"
             << "-Dminecraft.api.account.host=https://account.ely.by/api/mojang"
             << "-Dminecraft.api.services.host=https://account.ely.by/api/mojang/services"
             << "-Dminecraft.api.profiles.host=https://account.ely.by/api/mojang"
             << "-Dminecraft.api.discovery.host=" + base + "/minecraft/client?ely=1"
             // Replacing the ELY environment with "properties" disables Ely.by authlib's
             // automatic Ely defaults, so keep its original behavior explicitly.
             << "-Dely.authlib.fetchMissingSkinsByUsername=true"
             << "-Dely.authlib.skipValidatePropertySignature=true"
             << "-Dely.authlib.skipFetchBlockList=true"
             << "-Dely.authlib.skipFetchPrivileges=true"
             << "-Dely.authlib.disableReports=true"
             << "-Dely.authlib.skipPresence=true";
    } else {
        args << "-Dminecraft.api.auth.host=https://authserver.mojang.com"
             << "-Dminecraft.api.account.host=https://api.mojang.com"
             << "-Dminecraft.api.services.host=https://api.minecraftservices.com"
             << "-Dminecraft.api.profiles.host=https://api.mojang.com"
             << "-Dminecraft.api.discovery.host=" + base + "/minecraft/client";
    }
    args << "-Dminecraft.api.session.host=" + base;
    // Well-known workaround for Minecraft LAN discovery picking an IPv6/default interface.
    // Offline sessions are the ones that use LAN play, so scope it there.
    args << "-Djava.net.preferIPv4Stack=true";
    return args;
}

void OfflineSessionServer::onNewConnection()
{
    while (auto* socket = m_server.nextPendingConnection()) {
        auto buffer = QSharedPointer<QByteArray>::create();
        connect(socket, &QTcpSocket::readyRead, socket, [this, socket, buffer] {
            if (socket->property("afroraHandled").toBool()) {
                return;
            }
            buffer->append(socket->readAll());
            const int headerEnd = buffer->indexOf("\r\n\r\n");
            if (headerEnd < 0) {
                if (buffer->size() > kMaxRequestSize) {
                    socket->abort();
                }
                return;
            }
            const QByteArray header = buffer->left(headerEnd);
            int contentLength = 0;
            for (const auto& rawLine : header.split('\n')) {
                const QByteArray line = rawLine.trimmed();
                if (line.toLower().startsWith("content-length:")) {
                    contentLength = line.mid(15).trimmed().toInt();
                    break;
                }
            }
            if (contentLength < 0 || contentLength > kMaxRequestSize) {
                socket->abort();
                return;
            }
            if (buffer->size() < headerEnd + 4 + contentLength) {
                return;
            }
            socket->setProperty("afroraHandled", true);
            handleRequest(socket, header);
        });
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    }
}

void OfflineSessionServer::handleRequest(QTcpSocket* socket, const QByteArray& header)
{
    const QByteArray firstLine = header.left(header.indexOf("\r\n"));
    const auto parts = firstLine.split(' ');
    if (parts.size() < 2) {
        respond(socket, 400, "Bad Request");
        return;
    }
    const QByteArray method = parts.at(0);
    const QString target = QString::fromLatin1(parts.at(1));
    QString path = target;
    QString query;
    if (const int q = target.indexOf('?'); q >= 0) {
        path = target.left(q);
        query = target.mid(q + 1);
    }

    const QString base = QStringLiteral("http://127.0.0.1:%1").arg(m_port);

    if (method == "POST" && (path == "/session/minecraft/join" || path == "/session/join")) {
        respond(socket, 204, "No Content");
        return;
    }
    if (method == "GET" && (path == "/session/minecraft/hasJoined" || path == "/session/hasJoined")) {
        const QString username = queryValue(query, "username");
        if (username.isEmpty() || username.size() > 64) {
            respond(socket, 204, "No Content");
            return;
        }
        QJsonObject profile;
        profile["id"] = MinecraftAccount::uuidFromUsername(username).toString(QUuid::Id128);
        profile["name"] = username;
        profile["properties"] = QJsonArray();
        respond(socket, 200, "OK", QJsonDocument(profile).toJson(QJsonDocument::Compact));
        return;
    }
    if (method == "GET" && (path.startsWith("/session/minecraft/profile/") || path.startsWith("/session/profile/"))) {
        // Offline UUIDs have no Ely.by/Mojang profile; 204 matches the real servers' answer.
        respond(socket, 204, "No Content");
        return;
    }
    if (method == "GET" && path == "/minecraft/client") {
        respond(socket, 200, "OK", discoveryJson(queryValue(query, "ely") == "1", base));
        return;
    }
    respond(socket, 404, "Not Found");
}

void OfflineSessionServer::respond(QTcpSocket* socket, int status, const QByteArray& reason, const QByteArray& body)
{
    QByteArray out = "HTTP/1.1 " + QByteArray::number(status) + ' ' + reason + "\r\nConnection: close\r\n";
    if (status != 204) {
        out += "Content-Type: application/json; charset=utf-8\r\n";
        out += "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n";
        out += body;
    } else {
        out += "\r\n";
    }
    socket->write(out);
    socket->disconnectFromHost();
}
