#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

#include "GoodizerEngine.h"

class STAROFLIFEProcessor : public juce::AudioProcessor
{
public:
    STAROFLIFEProcessor();
    ~STAROFLIFEProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override
    {
        return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::stereo()
            && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }

    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "STAROFLIFE"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }   // хвосты дилея и реверба

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Параметры: 0..100 каждый
    static constexpr int numKnobs = 4;
    static constexpr const char* paramIds[numKnobs] = { "SATURATION", "DELAY", "REVERB", "COMP" };

    juce::AudioProcessorValueTreeState parameters;

    std::array<float, numKnobs> getKnobValues() const;
    void setKnobValues (const std::array<float, numKnobs>& percent);   // с жестами для хоста
    void randomizeKnobs();

    //==============================================================================
    // Музыка из Тетриса: ищется в папке Media / на рабочем столе (см. StarCommon.h)
    bool startGameMusic();
    void stopGameMusic();
    bool hasGameMusic() const { return musicPlaying.load(); }

    // Сирена, когда ручку заклинило
    void setSiren (bool on);

    // Рация: пока связи нет, звук глушится шумом. Ручки на это время «одалживаются»,
    // старые значения запоминаются и возвращаются, когда связь восстановлена.
    void beginRadio();
    void setRadioStatic (float amount01) { radioStatic.store (juce::jlimit (0.0f, 1.0f, amount01)); }
    void endRadio (bool restoreKnobs);
    bool isRadioActive() const { return radioActive.load(); }

    // Загадка на входе показывается один раз за сессию, а не при каждом открытии окна
    std::atomic<bool> gateSolved { false };

    // «Безопасный режим»: выключает все приколы (двойной клик по названию в окне плагина)
    bool isSafeMode() const;
    void setSafeMode (bool on);

private:
    std::atomic<float>* paramPtrs[numKnobs] {};

    sol::GoodizerEngine engine;

    // --- музыка
    juce::AudioFormatManager formatManager;
    juce::TimeSliceThread musicThread { "STAROFLIFE music" };
    juce::AudioTransportSource musicTransport;
    std::unique_ptr<juce::AudioFormatReaderSource> musicReader;
    juce::AudioBuffer<float> musicBuffer;
    std::atomic<bool> musicPlaying { false };

    // --- сирена и шум рации
    std::atomic<bool>  sirenOn { false };
    std::atomic<float> radioStatic { 0.0f };
    std::atomic<bool>  radioActive { false };
    std::array<float, numKnobs> radioSnapshot {};
    float sirenPhase = 0.0f, sirenLfo = 0.0f, staticSmoothed = 0.0f, staticLp = 0.0f;
    juce::Random noiseRandom;

    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (STAROFLIFEProcessor)
};
