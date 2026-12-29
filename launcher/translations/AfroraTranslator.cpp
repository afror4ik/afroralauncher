#include "AfroraTranslator.h"

AfroraTranslator::AfroraTranslator(QObject* parent) : QTranslator(parent)
{
    m_translations = {
        { "&Ely.by Authentication", QString::fromUtf8("&Аутентификация Ely.by") },
        { "Abort", QString::fromUtf8("Прервать") },
        { "Allows the launcher to download all CurseForge modpacks and mods directly",
          QString::fromUtf8("Позволяет лаунчеру напрямую скачивать все модпаки и моды CurseForge") },
        { "Could not fetch API key", QString::fromUtf8("Не удалось получить API-ключ") },
        { "Could not fetch CurseForge API key:\n%1", QString::fromUtf8("Не удалось получить API-ключ CurseForge:\n%1") },
        { "Fetch CurseForge API key from official app",
          QString::fromUtf8("Получить API-ключ CurseForge из официального приложения") },
        { "&OK", QString::fromUtf8("&ОК") },
        { "&Cancel", QString::fromUtf8("&Отмена") },
        { "&Update...", QString::fromUtf8("&Обновления...") },
        { "Check for new updates for %1.", QString::fromUtf8("Проверить наличие обновлений %1.") },
        { "&Pastebin Service", QString::fromUtf8("&Сервис Pastebin") },
        { "Paste Service &Type", QString::fromUtf8("&Тип сервиса") },
        { "Base &URL", QString::fromUtf8("Базовый &URL") },
        { "Use Default", QString::fromUtf8("По умолчанию") },
        { "Note: you probably want to change or clear the Base URL after changing the paste service type.",
          QString::fromUtf8("Примечание: после смены типа сервиса, вероятно, стоит изменить или очистить базовый URL.") },
        { "Meta&data Server", QString::fromUtf8("Сервер &метаданных") },
        { "You can set this to a third-party metadata server to use patched libraries or other hacks.",
          QString::fromUtf8("Можно указать сторонний сервер метаданных для использования пропатченных библиотек и других изменений.") },
        { "Assets Server", QString::fromUtf8("Сервер ресурсов") },
        { "You can set this to another server if you have problems with downloading assets.",
          QString::fromUtf8("Можно указать другой сервер, если есть проблемы со скачиванием ресурсов.") },
        { "Legacy FML Libraries Server", QString::fromUtf8("Сервер библиотек Legacy FML") },
        { "You can set this to another server if you have problems with downloading legacy FML libraries (Minecraft 1.5.2 and earlier).",
          QString::fromUtf8("Можно указать другой сервер, если есть проблемы со скачиванием библиотек Legacy FML (Minecraft 1.5.2 и старше).") },
        { "Enter a custom User Agent here. The special string $LAUNCHER_VER will be replaced with the version of the launcher.",
          QString::fromUtf8("Укажите здесь свой User-Agent. Специальная строка $LAUNCHER_VER будет заменена на версию лаунчера.") },
        { "&API Keys", QString::fromUtf8("&API-ключи") },
        { "&Microsoft Authentication", QString::fromUtf8("&Аутентификация Microsoft") },
        { "Note: you probably don't need to set this if logging in via Microsoft Authentication already works.",
          QString::fromUtf8("Примечание: скорее всего, это не нужно, если вход через аутентификацию Microsoft уже работает.") },
        { "Use None", QString::fromUtf8("Не использовать") },
        { "<html><head/><body><p>Note: you only need to set this to access private data. Read the <a href=\"https://docs.modrinth.com/api/#authentication\">documentation</a> for more information.</p></body></html>",
          QString::fromUtf8("<html><head/><body><p>Примечание: это нужно только для доступа к приватным данным. Подробнее в <a href=\"https://docs.modrinth.com/api/#authentication\">документации</a>.</p></body></html>") },
        { "Note: you probably don't need to set this if CurseForge already works.",
          QString::fromUtf8("Примечание: скорее всего, это не нужно, если CurseForge уже работает.") },
        { "Enable fallback to Modrinth for blocked mods", QString::fromUtf8("Включить замену заблокированных модов на Modrinth") },
        { "<html><head/><body><p>Note: you only need to set this to access private data.</p></body></html>",
          QString::fromUtf8("<html><head/><body><p>Примечание: это нужно только для доступа к приватным данным.</p></body></html>") },
        { "Note: you probably don't need to set this if logging in via Ely.by Authentication already works.",
          QString::fromUtf8("Примечание: скорее всего, это не нужно, если вход через аутентификацию Ely.by уже работает.") },
        { "Changes the launcher layout, instance cards and colors to an alternative experimental design.",
          QString::fromUtf8("Меняет компоновку лаунчера, карточки экземпляров и цвета на альтернативный экспериментальный дизайн.") },
        { "Appearance:", QString::fromUtf8("Оформление:") },
        { "Experimental style", QString::fromUtf8("Экспериментальный стиль") },
        { "Hide cat button", QString::fromUtf8("Скрыть кнопку с котом") },
        { "Logging in with Ely.by account.", QString::fromUtf8("Вход в аккаунт Ely.by.") },
        { "In order to play Minecraft, you must have at least one account added. Would you like to open the account manager to add an "
          "account now?",
          QString::fromUtf8("Чтобы играть в Minecraft, нужно добавить хотя бы один аккаунт. Открыть менеджер аккаунтов, чтобы добавить "
                            "его сейчас?") },
        { "This account does not own Minecraft.\nIf you do not own the game, you must use an Ely.by or Offline account",
          QString::fromUtf8("У этого аккаунта нет лицензии Minecraft.\nЕсли игры у вас нет, используйте аккаунт Ely.by или "
                            "офлайн-аккаунт") },
        { "Broken", QString::fromUtf8("Сломан") },
        { "Crashed", QString::fromUtf8("Вылет") },
        { "Running", QString::fromUtf8("Запущен") },
        { " and its %n registered shortcut(s)", QString::fromUtf8(" и его ярлыки (%n шт.)") },
        { "Played for %1", QString::fromUtf8("Наиграно: %1") },

        { "&Add Ely.by", QString::fromUtf8("&Добавить Ely.by") },
        { "Welcome!\nIf you're new here, you can select the \"Add Ely.by\" button to link your Ely.by account.",
          QString::fromUtf8("Добро пожаловать!\nЕсли вы здесь впервые, нажмите «Добавить Ely.by», чтобы привязать аккаунт Ely.by.") },
        { "Logging in with Ely.by account(device code).", QString::fromUtf8("Вход в аккаунт Ely.by (код устройства).") },
        { "Add Ely.by account", QString::fromUtf8("Добавить аккаунт Ely.by") },
        { "Sign in with Ely.by", QString::fromUtf8("Войти через Ely.by") },
        { "Updating Yggdrasil token", QString::fromUtf8("Обновление токена Yggdrasil") },
        { "Yggdrasil token update succeeded", QString::fromUtf8("Токен Yggdrasil обновлён") },
        { "OAuth2 user authentication failed - client identification has changed.",
          QString::fromUtf8("Ошибка входа OAuth2 — идентификатор клиента изменился.") },
        { "OAuth2 user authentication failed - refresh token is empty.", QString::fromUtf8("Ошибка входа OAuth2 — пустой refresh-токен.") },
        { "OAuth2 user authentication failed.", QString::fromUtf8("Ошибка входа OAuth2.") },

        { "Ely.by patch", QString::fromUtf8("Патч Ely.by") },
        { "Download and apply Ely.by game patch:", QString::fromUtf8("Скачивать и применять игровой патч Ely.by:") },
        { "Always", QString::fromUtf8("Всегда") },
        { "Never", QString::fromUtf8("Никогда") },
        { "When using Ely.by account only", QString::fromUtf8("Только при использовании аккаунта Ely.by") },
        { "When using Ely.by or Offline account only", QString::fromUtf8("Только при использовании аккаунта Ely.by или офлайн-аккаунта") },

        { "Cannot determine", QString::fromUtf8("Не удалось определить") },
        { "Custom Java Arguments:", QString::fromUtf8("Пользовательские аргументы Java:") },
        { "Garbage collector preset:", QString::fromUtf8("Пресет сборщика мусора:") },
        { "Java Arguments chosen by launcher:", QString::fromUtf8("Аргументы Java, выбранные лаунчером:") },
        { "None", QString::fromUtf8("Нет") },
        { "Set a valid Java path or launch the game first", QString::fromUtf8("Укажите корректный путь к Java или сначала запустите игру") },
        { "Some arguments may not be available depending on Java version",
          QString::fromUtf8("Некоторые аргументы могут быть недоступны в зависимости от версии Java") },
        { "Use Mojang optimized defaults", QString::fromUtf8("Использовать оптимизированные настройки Mojang") },

        { "You are about to remove the metadata for %n data packs.\nAre you sure?",
          QString::fromUtf8("Вы собираетесь удалить метаданные наборов данных (%n шт.).\nВы уверены?") },
        { "You are about to remove %n items.\nThis may be permanent and they will be gone from the folder.\n\nAre you sure?",
          QString::fromUtf8("Вы собираетесь удалить элементы (%n шт.).\nЭто может быть навсегда, и они исчезнут из "
                            "папки.\n\nВы уверены?") },
        { "You have %n selected resources.\nAre you sure you want to close this dialog?",
          QString::fromUtf8("Выбрано ресурсов: %n.\nВы уверены, что хотите закрыть это окно?") },
        { "You are about to remove the metadata for %n resource packs.\nAre you sure?",
          QString::fromUtf8("Вы собираетесь удалить метаданные наборов ресурсов (%n шт.).\nВы уверены?") },
        { "You are about to delete %n screenshots.\nThis may be permanent and they will be gone from the folder.\n\nAre you sure?",
          QString::fromUtf8("Вы собираетесь удалить скриншоты (%n шт.).\nЭто может быть навсегда, и они исчезнут из "
                            "папки.\n\nВы уверены?") },
        { "You are about to remove the %n selected servers.\nThis is permanent and the servers will be gone from your list forever "
          "(A LONG TIME).\n\nAre you sure?",
          QString::fromUtf8("Вы собираетесь удалить выбранные серверы (%n шт.).\nЭто навсегда, и серверы исчезнут из списка "
                            "(ОЧЕНЬ НАДОЛГО).\n\nВы уверены?") },
        { "You are about to remove the metadata for %n shader packs.\nAre you sure?",
          QString::fromUtf8("Вы собираетесь удалить метаданные шейдерпаков (%n шт.).\nВы уверены?") },
        { "You are about to remove the metadata for %n texture packs.\nAre you sure?",
          QString::fromUtf8("Вы собираетесь удалить метаданные наборов текстур (%n шт.).\nВы уверены?") },
        { "You are about to delete %n world(s).\nThese worlds may be gone forever (A LONG TIME).\n\nAre you sure?",
          QString::fromUtf8("Вы собираетесь удалить миры (%n шт.).\nЭти миры могут исчезнуть навсегда (ОЧЕНЬ "
                            "НАДОЛГО).\n\nВы уверены?") },
        { "Prism Launcher Developers", QString::fromUtf8("Разработчики Prism Launcher") },

        // Qt's own translations are not shipped with the portable build, so standard dialog buttons stay English.
        { "OK", QString::fromUtf8("ОК") },
        { "Cancel", QString::fromUtf8("Отмена") },
        { "Help", QString::fromUtf8("Справка") },
        { "Close", QString::fromUtf8("Закрыть") },
        { "Yes", QString::fromUtf8("Да") },
        { "No", QString::fromUtf8("Нет") },
        { "Apply", QString::fromUtf8("Применить") },
        { "Reset", QString::fromUtf8("Сбросить") },
        { "Restore Defaults", QString::fromUtf8("Сбросить настройки") },
        { "Save", QString::fromUtf8("Сохранить") },
        { "General", QString::fromUtf8("Общие") },
    };
}

QString AfroraTranslator::translate(const char* context, const char* sourceText, const char* disambiguation, int n) const
{
    Q_UNUSED(context)
    Q_UNUSED(disambiguation)
    if (!sourceText) {
        return {};
    }
    auto it = m_translations.constFind(QByteArray(sourceText));
    if (it == m_translations.constEnd()) {
        return {};
    }
    QString result = it.value();
    if (n >= 0) {
        result.replace("%n", QString::number(n));
    }
    return result;
}

bool AfroraTranslator::isEmpty() const
{
    return m_translations.isEmpty();
}
