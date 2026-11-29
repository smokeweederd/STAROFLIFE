cmake_minimum_required(VERSION 3.22)

# Статический рантайм MSVC: плагину не нужен установленный Visual C++ Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(StarOfLife VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE скачивается сам при первой настройке проекта (нужен git и интернет)
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.17-security
    GIT_SHALLOW    ON
)
FetchContent_MakeAvailable(JUCE)

# Картинка ручки зашивается в сам плагин
juce_add_binary_data(StarOfLifeAssets SOURCES Assets/knob.png)

juce_add_plugin(StarOfLife
    COMPANY_NAME               "Star Of Life Audio"
    PRODUCT_NAME               "STAROFLIFE"
    PLUGIN_MANUFACTURER_CODE   Sola
    PLUGIN_CODE                Sol1
    FORMATS                    VST3
    VST3_CATEGORIES            Fx
    IS_SYNTH                   FALSE
    NEEDS_MIDI_INPUT           FALSE
    NEEDS_MIDI_OUTPUT          FALSE
    COPY_PLUGIN_AFTER_BUILD    FALSE
)

target_sources(StarOfLife PRIVATE
    Source/GoodizerEngine.cpp
    Source/GoodizerEngine.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/StarCommon.h
    Source/StarLookAndFeel.h
    Source/Events.h
    Source/Tetris.h
)

target_compile_definitions(StarOfLife PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1      # mp3 для музыки из Тетриса читается встроенным декодером
)

# русские буквы в исходниках (MSVC иначе читает их в кодировке системы)
target_compile_options(StarOfLife PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

target_link_libraries(StarOfLife
    PRIVATE
        StarOfLifeAssets
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

# Папка Media из корня проекта копируется внутрь плагина (STAROFLIFE.vst3/Contents/Resources/Media).
# Туда кладутся видео (mp4) и музыка для Тетриса: они поедут вместе с плагином.
add_custom_command(TARGET StarOfLife_VST3 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/Media"
            "$<TARGET_FILE_DIR:StarOfLife_VST3>/../Resources/Media"
    COMMENT "Copying Media folder into the plugin bundle")
