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

#include <QObject>
#include <QStringList>
#include <QTcpServer>

class QTcpSocket;

// Localhost-only mock session service for offline launches.
// Offline clients send join/hasJoined requests with token "0" to the configured
// session server, which rejects them even when the LAN host would let the player in.
// The game is pointed at this server through authlib's minecraft.api.* properties.
class OfflineSessionServer : public QObject {
    Q_OBJECT

   public:
    static OfflineSessionServer& instance();

    QStringList javaArguments(bool elyPatch);

   private slots:
    void onNewConnection();

   private:
    explicit OfflineSessionServer(QObject* parent = nullptr);

    bool ensureStarted();
    void handleRequest(QTcpSocket* socket, const QByteArray& header);
    static void respond(QTcpSocket* socket, int status, const QByteArray& reason, const QByteArray& body = {});

    QTcpServer m_server;
    quint16 m_port = 0;
};
