#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "Events.h"
#include "PluginProcessor.h"
#include "StarLookAndFeel.h"
#include "Tetris.h"

//==============================================================================
/** Звезда в центре: вращается вместе со средним значением четырёх ручек.
    Если за неё потянуть мышкой вверх/вниз, накручиваются (откручиваются) все четыре сразу. */
class StarKnob : public juce::Component
{
public:
    StarKnob (STAROFLIFEProcessor& p, std::function<void (bool)> dragStateChanged);

    /** Раз в кадр: плавно догоняем среднее значение. */
    void tick();
    float getAverage() const;   // 0..100

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr float imageSize = 290.0f;

private:
    void nudgeAll (float deltaPercent);

    STAROFLIFEProcessor& proc;
    std::function<void (bool)> onDragState;
    juce::Image image;
    float shown = 0.0f;   // сглаженное среднее
    int lastY = 0;
    bool dragging = false;
};

//==============================================================================
class STAROFLIFEEditor : public juce::AudioProcessorEditor,
                         private juce::Timer
{
public:
    explicit STAROFLIFEEditor (STAROFLIFEProcessor& p);
    ~STAROFLIFEEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    static constexpr int windowW = 460;
    static constexpr int windowH = 600;

private:
    void timerCallback() override;
    void dragStateChanged (bool nowDragging);

    bool eventsAllowed() const;
    bool isBusy() const;
    void setControlsEnabled (bool enabled);

    void showGate();
    void triggerJam();
    void triggerVideo();
    void triggerGift();
    void triggerRadio();
    void openTetris();
    void openCasino();

    STAROFLIFEProcessor& processor;
    StarLookAndFeel laf;

    StarKnob starKnob;
    juce::Slider knobs[STAROFLIFEProcessor::numKnobs];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachments[STAROFLIFEProcessor::numKnobs];

    juce::TextButton gameButton, casinoButton;

    std::unique_ptr<RiddleGate>    gate;
    std::unique_ptr<AlarmOverlay>  alarm;
    std::unique_ptr<RadioOverlay>  radio;
    std::unique_ptr<TetrisWindow>  tetrisWindow;
    std::unique_ptr<CasinoWindow>  casino;
    std::unique_ptr<GiftWindow>    gift;

    int dragCount = 0;
    int eventCooldown = 0;
    int safeToastTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (STAROFLIFEEditor)
};
