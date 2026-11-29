#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
//  Общие цвета, настройки приколов и поиск файлов (видео, музыка).
//==============================================================================

namespace star
{
    /** Строка из UTF-8 литерала (JUCE-овский String(const char*) понимает только ASCII). */
    inline juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }

    namespace col
    {
        inline const juce::Colour bgTop    { 0xff192c70 };
        inline const juce::Colour bgBottom { 0xff080b20 };
        inline const juce::Colour cyan     { 0xff19caff };
        inline const juce::Colour violet   { 0xff8a5cff };
        inline const juce::Colour green    { 0xff2fd6a8 };
        inline const juce::Colour pink     { 0xffff4fa0 };
        inline const juce::Colour gold     { 0xffffd24f };
        inline const juce::Colour text     { 0xffeaf2ff };
        inline const juce::Colour dim      { 0xff8c9bd6 };
    }
}

//==============================================================================
//  НАСТРОЙКИ ПРИКОЛОВ. Всё, что хочется подкрутить, лежит здесь.
//==============================================================================
namespace StarEvents
{
    /** false = все приколы выключены (загадка, заклинивание, видео, подарок, рация). */
    constexpr bool ENABLED = true;

    // Шанс в секунду, пока крутишь ручку (0.0 - 1.0)
    constexpr float JAM_CHANCE   = 0.08f;   // ручку заклинило: уравнение или капча
    constexpr float VIDEO_CHANCE = 0.05f;   // видео с ураганом хокаге и амнезией
    constexpr float GIFT_CHANCE  = 0.06f;   // окно с подарком и ссылкой
    constexpr float RADIO_CHANCE = 0.08f;   // пропала связь: настрой частоту рации
    constexpr float CASINO_WIN   = 0.25f;   // шанс в казино по умолчанию

    // Пауза после приколов, в тиках таймера (30 тиков = 1 секунда)
    constexpr int COOLDOWN_JAM   = 900;
    constexpr int COOLDOWN_OTHER = 600;

    /** Ссылка из окна «подарок». СЮДА ВСТАВЛЯЕТСЯ ССЫЛКА (Яндекс Диск и т.п.). */
    inline const char* const GIFT_LINK =
        "https://www.upload.ee/download/19999290/5321f690bd782390cd0f/_____________.mp3";
}

//==============================================================================
//  Где искать файлы. Порядок поиска:
//    1. папка из переменной окружения STAROFLIFE_MEDIA (для тестов)
//    2. рядом с плагином: STAROFLIFE.vst3/Contents/Resources/Media
//       (туда при сборке копируется папка Media из корня проекта)
//    3. Рабочий стол/staroflife/Source
//    4. Рабочий стол/staroflife
//==============================================================================
namespace StarMedia
{
    inline juce::Array<juce::File> searchDirs()
    {
        juce::Array<juce::File> dirs;

        const auto env = juce::SystemStats::getEnvironmentVariable ("STAROFLIFE_MEDIA", {});
        if (env.isNotEmpty())
            dirs.add (juce::File (env));

        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
        dirs.add (exe.getParentDirectory().getParentDirectory().getChildFile ("Resources").getChildFile ("Media"));

        const auto desk = juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("staroflife");
        dirs.add (desk.getChildFile ("Source"));
        dirs.add (desk);

        return dirs;
    }

    /** Первый найденный файл по маске вида "*.mp4;*.mov". */
    inline juce::File findFirst (const juce::String& wildcards)
    {
        for (auto& dir : searchDirs())
        {
            if (! dir.isDirectory())
                continue;

            juce::Array<juce::File> found;
            dir.findChildFiles (found, juce::File::findFiles, false, wildcards);

            if (! found.isEmpty())
            {
                found.sort();
                return found.getFirst();
            }
        }
        return {};
    }

    inline juce::File findVideo() { return findFirst ("*.mp4;*.mov;*.mkv;*.webm;*.avi;*.wmv"); }
    inline juce::File findMusic() { return findFirst ("*.mp3;*.wav;*.flac;*.ogg"); }
}
