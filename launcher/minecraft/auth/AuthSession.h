#pragma once

#include <QString>
#include <QStringList>
#include <memory>

#include "LaunchMode.h"

class MinecraftAccount;

struct AuthSession {
    bool MakeOffline(QString offline_playername);
    void MakeDemo(QString name, QString uuid);

    QString serializeUserProperties();

    // combined session ID
    QString session;
    // volatile auth token
    QString access_token;
    // profile name
    QString player_name;
    // profile ID
    QString uuid;
    // 'msa' or 'offline', depending on account type
    QString user_type;
    // the actual launch mode for this session
    LaunchMode launchMode;
    // settings & account type allow for Ely.by patch?
    bool wantsElyPatch = false;
    // per-session JVM arguments (e.g. local session service for offline launches)
    QStringList extraJvmArgs;
};

using AuthSessionPtr = std::shared_ptr<AuthSession>;
