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
        { "Note: you probably don't need to set this if logging in via Ely.by Authentication already works.",
          QString::fromUtf8("Примечание: скорее всего, это не нужно, если вход через аутентификацию Ely.by уже работает.") },
        { "Changes the launcher layout, instance cards and colors to an alternative experimental design. Overrides the "
          "selected theme while enabled.",
          QString::fromUtf8("Меняет компоновку лаунчера, карточки экземпляров и цвета на альтернативный экспериментальный дизайн. "
                            "Пока включено, заменяет выбранную тему.") },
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
