#pragma once

#include <QHash>
#include <QTranslator>

// Supplies Russian translations for Afrora-only strings that are not part of Prism's translation packs.
class AfroraTranslator : public QTranslator {
   public:
    explicit AfroraTranslator(QObject* parent = nullptr);
    QString translate(const char* context, const char* sourceText, const char* disambiguation, int n) const override;
    bool isEmpty() const override;

   private:
    QHash<QByteArray, QString> m_translations;
};
