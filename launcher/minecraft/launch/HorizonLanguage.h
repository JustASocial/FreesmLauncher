#pragma once
#include "Application.h"
#include "translations/TranslationsModel.h"
#include <QLocale>
inline QString hzText(const char* en, const char* ru)
{
    auto* translations = APPLICATION->translations();
    auto key = translations ? translations->selectedLanguage() : QString();
    bool russian = key.isEmpty() ? QLocale::system().language() == QLocale::Russian : key.startsWith("ru");
    return QString::fromUtf8(russian ? ru : en);
}
