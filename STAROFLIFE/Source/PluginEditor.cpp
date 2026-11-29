#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    const juce::Point<float> starCentre { 230.0f, 240.0f };
    constexpr float ringRadius = 168.0f;

    constexpr int knobSize = 96;
    constexpr int knobRowY = 470;

    const char* const knobLabels[STAROFLIFEProcessor::numKnobs] = { "SAT", "DLY 1/4", "REV", "COMP" };

    juce::Colour knobColour (int i)
    {
        const juce::Colour c[] = { star::col::cyan, star::col::violet, star::col::green, star::col::pink };
        return c[i];
    }

    float knobCentreX (int i) { return 55.0f + 117.0f * (float) i; }
}

//==============================================================================
//  StarKnob
//==============================================================================
StarKnob::StarKnob (STAROFLIFEProcessor& p, std::function<void (bool)> dragStateChanged)
    : proc (p), onDragState (std::move (dragStateChanged))
{
    image = juce::ImageCache::getFromMemory (BinaryData::knob_png, BinaryData::knob_pngSize);
    shown = getAverage();
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

float StarKnob::getAverage() const
{
    const auto v = proc.getKnobValues();
    return (v[0] + v[1] + v[2] + v[3]) * 0.25f;
}

void StarKnob::tick()
{
    const float target = getAverage();
    if (std::abs (target - shown) < 0.0005f)
        return;

    shown += (target - shown) * 0.35f;
    if (std::abs (target - shown) < 0.02f)
        shown = target;

    repaint();
}

void StarKnob::nudgeAll (float delta)
{
    for (int i = 0; i < STAROFLIFEProcessor::numKnobs; ++i)
        if (auto* p = proc.parameters.getParameter (STAROFLIFEProcessor::paramIds[i]))
        {
            const float cur = p->convertFrom0to1 (p->getValue());
            p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (0.0f, 100.0f, cur + delta)));
        }
}

void StarKnob::mouseDown (const juce::MouseEvent& e)
{
    lastY = e.y;
    dragging = true;

    for (auto* id : STAROFLIFEProcessor::paramIds)
        if (auto* p = proc.parameters.getParameter (id))
            p->beginChangeGesture();

    if (onDragState)
        onDragState (true);
}

void StarKnob::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging || ! isEnabled())
        return;

    const float perPixel = e.mods.isShiftDown() ? 0.1f : 0.45f;   // Shift = точнее
    nudgeAll ((float) (lastY - e.y) * perPixel);
    lastY = e.y;
}

void StarKnob::mouseUp (const juce::MouseEvent&)
{
    if (! dragging)
        return;

    dragging = false;

    for (auto* id : STAROFLIFEProcessor::paramIds)
        if (auto* p = proc.parameters.getParameter (id))
            p->endChangeGesture();

    if (onDragState)
        onDragState (false);
}

void StarKnob::mouseDoubleClick (const juce::MouseEvent&)
{
    if (! isEnabled())
        return;

    // двойной клик = всё в ноль
    proc.setKnobValues ({ 0.0f, 0.0f, 0.0f, 0.0f });
}

void StarKnob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (isEnabled())
        nudgeAll (w.deltaY * 20.0f);
}

void StarKnob::paint (juce::Graphics& g)
{
    const float avg = juce::jlimit (0.0f, 100.0f, shown);
    const float v = avg / 100.0f;
    const float cx = starCentre.x - (float) getX();
    const float cy = starCentre.y - (float) getY();

    const float startAngle = 1.25f * juce::MathConstants<float>::pi;
    const float endAngle   = 2.75f * juce::MathConstants<float>::pi;
    const float angle = startAngle + v * (endAngle - startAngle);

    // --- дорожка
    juce::Path track;
    track.addCentredArc (cx, cy, ringRadius, ringRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.strokePath (track, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // --- заполненная часть со свечением
    if (v > 0.002f)
    {
        juce::Path value;
        value.addCentredArc (cx, cy, ringRadius, ringRadius, 0.0f, startAngle, angle, true);

        juce::ColourGradient grad (star::col::cyan, cx - ringRadius, cy, star::col::pink, cx + ringRadius, cy, false);
        grad.addColour (0.5, star::col::violet);

        for (auto [w, a] : { std::pair { 17.0f, 0.16f }, std::pair { 10.0f, 0.30f }, std::pair { 5.0f, 1.0f } })
        {
            g.setGradientFill (grad);
            g.setOpacity (a);
            g.strokePath (value, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // --- точка на конце дуги
    {
        const float px = cx + ringRadius * std::sin (angle);
        const float py = cy - ringRadius * std::cos (angle);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.fillEllipse (px - 9.0f, py - 9.0f, 18.0f, 18.0f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (px - 4.5f, py - 4.5f, 9.0f, 9.0f);
    }

    // --- звезда: один полный оборот от 0 до 100
    if (image.isValid())
    {
        const float scale = imageSize / (float) image.getWidth();
        const auto transform = juce::AffineTransform::translation (-0.5f * (float) image.getWidth(),
                                                                   -0.5f * (float) image.getHeight())
                                   .scaled (scale)
                                   .rotated (v * juce::MathConstants<float>::twoPi)
                                   .translated (cx, cy);

        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (isEnabled() ? 1.0f : 0.55f);
        g.drawImageTransformed (image, transform, false);
    }

    // --- число и подпись под кольцом
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (40.0f, juce::Font::bold));
    g.drawText (juce::String (juce::roundToInt (avg)), (int) cx - 60, (int) cy + 150, 120, 44, juce::Justification::centred);

    g.setColour (star::col::dim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold).withKerningFactor (0.3f));
    g.drawText ("ALL KNOBS", (int) cx - 60, (int) cy + 192, 120, 16, juce::Justification::centred);
}

//==============================================================================
//  STAROFLIFEEditor
//==============================================================================
STAROFLIFEEditor::STAROFLIFEEditor (STAROFLIFEProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      starKnob (p, [this] (bool d) { dragStateChanged (d); })
{
    setLookAndFeel (&laf);

    addAndMakeVisible (starKnob);

    for (int i = 0; i < STAROFLIFEProcessor::numKnobs; ++i)
    {
        auto& k = knobs[i];
        k.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.setRotaryParameters (1.25f * juce::MathConstants<float>::pi, 2.75f * juce::MathConstants<float>::pi, true);
        k.setMouseDragSensitivity (180);
        k.setDoubleClickReturnValue (true, 0.0);
        k.setColour (juce::Slider::rotarySliderFillColourId, knobColour (i));
        k.onDragStart = [this] { dragStateChanged (true); };
        k.onDragEnd   = [this] { dragStateChanged (false); };
        addAndMakeVisible (k);

        attachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.parameters, STAROFLIFEProcessor::paramIds[i], k);
    }

    gameButton.setButtonText ("GAME");
    star::styleButton (gameButton, juce::Colour (0xff0f3a6b), star::col::cyan);
    gameButton.onClick = [this] { openTetris(); };
    addAndMakeVisible (gameButton);

    casinoButton.setButtonText ("CASINO");
    star::styleButton (casinoButton, juce::Colour (0xff3a0f2f), star::col::gold);
    casinoButton.onClick = [this] { openCasino(); };
    addAndMakeVisible (casinoButton);

    setSize (windowW, windowH);

    if (eventsAllowed() && ! processor.gateSolved.load())
        showGate();

    startTimerHz (30);
}

STAROFLIFEEditor::~STAROFLIFEEditor()
{
    stopTimer();

    // если закрыли окно посреди рации, настоящие значения ручек возвращаются
    processor.endRadio (true);
    processor.setSiren (false);
    processor.stopGameMusic();

    radio.reset();
    alarm.reset();
    gate.reset();
    tetrisWindow.reset();
    casino.reset();
    gift.reset();

    setLookAndFeel (nullptr);
}

//==============================================================================
bool STAROFLIFEEditor::eventsAllowed() const
{
    return StarEvents::ENABLED && ! processor.isSafeMode();
}

bool STAROFLIFEEditor::isBusy() const
{
    return gate != nullptr || alarm != nullptr || radio != nullptr
        || casino != nullptr || gift != nullptr;
}

void STAROFLIFEEditor::setControlsEnabled (bool enabled)
{
    starKnob.setEnabled (enabled);
    for (auto& k : knobs)
        k.setEnabled (enabled);
}

void STAROFLIFEEditor::dragStateChanged (bool nowDragging)
{
    dragCount = juce::jmax (0, dragCount + (nowDragging ? 1 : -1));
}

//==============================================================================
void STAROFLIFEEditor::showGate()
{
    gate = std::make_unique<RiddleGate> ([this]
    {
        processor.gateSolved = true;
        gate.reset();
    });
    gate->onSecretSkip = [this]
    {
        processor.gateSolved = true;
        gate.reset();
    };
    addAndMakeVisible (gate.get());
    resized();
}

void STAROFLIFEEditor::openTetris()
{
    if (tetrisWindow != nullptr)
        return;

    processor.startGameMusic();

    tetrisWindow = std::make_unique<TetrisWindow> (processor);
    tetrisWindow->onClosed = [this]
    {
        processor.stopGameMusic();
        tetrisWindow.reset();
    };
}

void STAROFLIFEEditor::openCasino()
{
    if (casino != nullptr)
        return;

    casino = std::make_unique<CasinoWindow> (processor);
    casino->onClosed = [this] { casino.reset(); };
}

void STAROFLIFEEditor::triggerJam()
{
    processor.setSiren (true);
    setControlsEnabled (false);
    dragCount = 0;

    alarm = std::make_unique<AlarmOverlay> ([this]
    {
        alarm.reset();
        processor.setSiren (false);
        setControlsEnabled (true);
    });
    addAndMakeVisible (alarm.get());
    resized();
}

void STAROFLIFEEditor::triggerVideo()
{
    StarVideo::play();
}

void STAROFLIFEEditor::triggerGift()
{
    gift = std::make_unique<GiftWindow>();
    gift->onClosed = [this] { gift.reset(); };
}

void STAROFLIFEEditor::triggerRadio()
{
    processor.beginRadio();
    dragCount = 0;

    radio = std::make_unique<RadioOverlay> (processor, [this]
    {
        processor.endRadio (true);
        radio.reset();
    });
    addAndMakeVisible (radio.get());
    resized();
}

//==============================================================================
void STAROFLIFEEditor::timerCallback()
{
    starKnob.tick();

    if (safeToastTicks > 0)
        --safeToastTicks;

    if (eventCooldown > 0)
        --eventCooldown;

    if (eventsAllowed() && ! isBusy() && dragCount > 0 && eventCooldown == 0)
    {
        auto& rnd = juce::Random::getSystemRandom();
        const float perTick = 1.0f / 30.0f;
        const float r = rnd.nextFloat();

        float edge = StarEvents::JAM_CHANCE * perTick;
        if (r < edge)
        {
            triggerJam();
            eventCooldown = StarEvents::COOLDOWN_JAM;
        }
        else if (r < (edge += StarEvents::VIDEO_CHANCE * perTick))
        {
            if (StarVideo::available())
            {
                triggerVideo();
                eventCooldown = StarEvents::COOLDOWN_OTHER;
            }
        }
        else if (r < (edge += StarEvents::GIFT_CHANCE * perTick))
        {
            triggerGift();
            eventCooldown = StarEvents::COOLDOWN_OTHER;
        }
        else if (r < (edge += StarEvents::RADIO_CHANCE * perTick))
        {
            triggerRadio();
            eventCooldown = StarEvents::COOLDOWN_JAM;
        }
    }
}

//==============================================================================
void STAROFLIFEEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    // двойной клик по названию = безопасный режим (приколы выключаются/включаются)
    if (juce::Rectangle<int> (110, 8, windowW - 220, 40).contains (e.getPosition()))
    {
        processor.setSafeMode (! processor.isSafeMode());
        safeToastTicks = 75;
        repaint();
    }
}

void STAROFLIFEEditor::paint (juce::Graphics& g)
{
    g.fillAll (star::col::bgBottom);

    const auto panel = juce::Rectangle<float> (8.0f, 8.0f, (float) windowW - 16.0f, (float) windowH - 16.0f);
    g.setGradientFill (juce::ColourGradient (star::col::bgTop, 0.0f, 0.0f, star::col::bgBottom, (float) windowW, (float) windowH, false));
    g.fillRoundedRectangle (panel, 20.0f);

    // свечение за звездой, чем сильнее ручки, тем ярче
    {
        const float v = starKnob.getAverage() / 100.0f;
        juce::ColourGradient glow (juce::Colour (0xff6d3df2).withAlpha (0.10f + 0.30f * v), starCentre.x, starCentre.y,
                                   juce::Colour (0xff6d3df2).withAlpha (0.0f), starCentre.x + 250.0f, starCentre.y, true);
        glow.addColour (0.55, juce::Colour (0xff2b6af0).withAlpha (0.05f + 0.12f * v));
        g.setGradientFill (glow);
        g.fillRoundedRectangle (panel, 20.0f);
    }

    g.setColour (star::col::cyan.withAlpha (0.5f));
    g.drawRoundedRectangle (panel, 20.0f, 1.5f);

    // название
    g.setColour (star::col::text);
    g.setFont (juce::FontOptions (25.0f, juce::Font::bold).withKerningFactor (0.18f));
    g.drawText ("STAROFLIFE", 20, 14, windowW - 40, 34, juce::Justification::centred);

    // подписи под ручками
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold).withKerningFactor (0.12f));
    for (int i = 0; i < STAROFLIFEProcessor::numKnobs; ++i)
    {
        g.setColour (knobColour (i));
        g.drawText (knobLabels[i], (int) knobCentreX (i) - 55, knobRowY + knobSize + 2, 110, 18, juce::Justification::centred);
    }

    if (processor.isSafeMode() || safeToastTicks > 0)
    {
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold).withKerningFactor (0.2f));
        g.setColour (processor.isSafeMode() ? star::col::green : star::col::gold);
        g.drawText (processor.isSafeMode() ? "SAFE MODE: PRANKS OFF" : "PRANKS ON",
                    20, 50, windowW - 40, 16, juce::Justification::centred);
    }
}

void STAROFLIFEEditor::resized()
{
    gameButton.setBounds (24, 20, 80, 28);
    casinoButton.setBounds (windowW - 24 - 90, 20, 90, 28);

    starKnob.setBounds (45, 55, 370, 400);   // кольцо, звезда и число под ней (название сверху не перекрываем)

    for (int i = 0; i < STAROFLIFEProcessor::numKnobs; ++i)
        knobs[i].setBounds ((int) knobCentreX (i) - knobSize / 2, knobRowY, knobSize, knobSize);

    if (gate)  gate->setBounds (getLocalBounds());
    if (alarm) alarm->setBounds (getLocalBounds());

    // рация закрывает только верх, чтобы ручки внизу можно было крутить
    if (radio) radio->setBounds (0, 0, windowW, knobRowY - 8);
}
