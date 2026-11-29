#pragma once

#include <functional>

#include "PluginProcessor.h"
#include "StarCommon.h"
#include "StarLookAndFeel.h"

//==============================================================================
//  ПРИКОЛЫ.  Настройки (шансы, ссылка) лежат в StarCommon.h, в namespace StarEvents.
//
//   RiddleGate    загадка по центру экрана при открытии плагина
//   AlarmOverlay  ручку заклинило: решить уравнение или ввести капчу
//   CasinoWindow  казино-апгрейдер: выбираешь шанс, крутишь, при выигрыше ручки улетают
//   GiftWindow    окно с подарком и ссылкой
//   RadioOverlay  пропала связь: настроить частоту рации ручками SAT и DLY
//   видео         открывается в проигрывателе Windows по умолчанию
//==============================================================================

namespace star
{
    inline void paintBackdrop (juce::Graphics& g, juce::Rectangle<float> area,
                               juce::Colour top, juce::Colour bottom)
    {
        g.setGradientFill (juce::ColourGradient (top, 0.0f, area.getY(), bottom, 0.0f, area.getBottom(), false));
        g.fillRect (area);
    }

    inline void styleInput (juce::TextEditor& e, float fontSize)
    {
        e.setFont (juce::FontOptions (fontSize, juce::Font::bold));
        e.setJustification (juce::Justification::centred);
        e.setIndents (4, 0);
        e.setSelectAllWhenFocused (true);
        e.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0d1330));
        e.setColour (juce::TextEditor::textColourId, col::text);
        e.setColour (juce::TextEditor::outlineColourId, col::cyan.withAlpha (0.35f));
        e.setColour (juce::TextEditor::focusedOutlineColourId, col::cyan);
    }

    inline void styleButton (juce::TextButton& b, juce::Colour fill, juce::Colour edge)
    {
        b.setColour (juce::TextButton::buttonColourId, fill);
        b.setColour (juce::TextButton::textColourOffId, edge);
        b.setColour (juce::TextButton::textColourOnId, edge);
    }
}

//==============================================================================
//  ЗАГАДКА НА ВХОДЕ
//==============================================================================
class RiddleGate : public juce::Component
{
public:
    explicit RiddleGate (std::function<void()> onSolved)
        : solved (std::move (onSolved))
    {
        struct Riddle { juce::String q; juce::StringArray a; };
        static const std::vector<Riddle> list = {
            { "What has keys but can't\nopen locks?", { "keyboard", "piano" } },
            { "2 + 2 x 2 = ?", { "6" } },
            { "How many months have\n28 days?", { "12", "all", "all of them", "every month" } },
            { "What gets wetter\nthe more it dries?", { "towel", "a towel" } },
            { "15 x 4 - 10 = ?", { "50" } },
            { "I speak without a mouth\nand hear without ears.\nWhat am I?", { "echo", "an echo" } },
            { "What has a head and a tail\nbut no body?", { "coin", "a coin" } },
            { "9 x 9 + 1 = ?", { "82" } },
            { "What has hands\nbut can't clap?", { "clock", "a clock" } },
            { "What has to be broken\nbefore you can use it?", { "egg", "an egg" } },
            { "The more of me you take,\nthe more you leave behind.\nWhat am I?", { "footsteps", "steps", "footstep" } },
            { "7 x 8 - 6 = ?", { "50" } }
        };

        auto& rnd = juce::Random::getSystemRandom();
        const auto& pick = list[(size_t) rnd.nextInt ((int) list.size())];
        riddleText = pick.q;
        answers = pick.a;

        star::styleInput (input, 20.0f);
        input.setTextToShowWhenEmpty ("type the answer", star::col::dim);
        input.onReturnKey = [this] { check(); };
        input.onTextChange = [this] { if (wrong) { wrong = false; repaint(); } };
        addAndMakeVisible (input);

        checkButton.setButtonText ("UNLOCK");
        star::styleButton (checkButton, juce::Colour (0xff0f3a6b), star::col::cyan);
        checkButton.onClick = [this] { check(); };
        addAndMakeVisible (checkButton);

        setWantsKeyboardFocus (true);
        setLookAndFeel (&laf);
    }

    ~RiddleGate() override { setLookAndFeel (nullptr); }

    /** Тайный выход для владельца плагина: двойной клик по надписи сверху. */
    std::function<void()> onSecretSkip;

    void visibilityChanged() override
    {
        if (isVisible())
            input.grabKeyboardFocus();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.y < 110 && onSecretSkip)
            onSecretSkip();
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        star::paintBackdrop (g, b, juce::Colour (0xff0b1030), juce::Colour (0xff04050f));

        // слабое кольцо за текстом
        g.setColour (star::col::cyan.withAlpha (0.06f));
        g.drawEllipse (b.getCentreX() - 190.0f, 130.0f, 380.0f, 380.0f, 2.0f);
        g.setColour (star::col::violet.withAlpha (0.07f));
        g.drawEllipse (b.getCentreX() - 150.0f, 170.0f, 300.0f, 300.0f, 2.0f);

        g.setColour (star::col::cyan);
        g.setFont (juce::FontOptions (30.0f, juce::Font::bold).withKerningFactor (0.12f));
        g.drawText ("SAFE LOCKED", 0, 60, getWidth(), 44, juce::Justification::centred);

        g.setColour (star::col::dim);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold).withKerningFactor (0.2f));
        g.drawText ("ANSWER THE RIDDLE TO UNLOCK", 0, 106, getWidth(), 20, juce::Justification::centred);

        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (20.0f));
        g.drawFittedText (riddleText, 30, 150, getWidth() - 60, 130, juce::Justification::centred, 5);

        if (wrong)
        {
            g.setColour (star::col::pink);
            g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            g.drawText ("WRONG ANSWER", 0, 420, getWidth(), 22, juce::Justification::centred);
        }
    }

    void resized() override
    {
        input.setBounds (80, 310, getWidth() - 160, 42);
        checkButton.setBounds (110, 372, getWidth() - 220, 40);
    }

private:
    void check()
    {
        const auto guess = input.getText().trim().toLowerCase();

        for (auto& a : answers)
            if (guess == a.toLowerCase())
            {
                if (solved)
                    solved();
                return;
            }

        wrong = true;
        input.clear();
        repaint();
    }

    StarLookAndFeel laf;
    std::function<void()> solved;
    juce::TextEditor input;
    juce::TextButton checkButton;
    juce::String riddleText;
    juce::StringArray answers;
    bool wrong = false;
};

//==============================================================================
//  РУЧКУ ЗАКЛИНИЛО: уравнение или капча
//==============================================================================
class AlarmOverlay : public juce::Component,
                     private juce::Timer
{
public:
    explicit AlarmOverlay (std::function<void()> onFixed)
        : fixed (std::move (onFixed))
    {
        star::styleInput (input, 22.0f);
        input.onReturnKey = [this] { check(); };
        addAndMakeVisible (input);

        fixButton.setButtonText ("FIX");
        star::styleButton (fixButton, juce::Colour (0xff5a0f0f), juce::Colour (0xffff6a50));
        fixButton.onClick = [this] { check(); };
        addAndMakeVisible (fixButton);

        generate();
        setLookAndFeel (&laf);
        startTimerHz (8);
    }

    ~AlarmOverlay() override
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

    void visibilityChanged() override
    {
        if (isVisible())
            input.grabKeyboardFocus();
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        star::paintBackdrop (g, b, juce::Colour (0xff3a0505), juce::Colour (0xff120202));

        if (flash)
        {
            g.setColour (juce::Colour (0x44ff1010));
            g.fillAll();
        }

        // предупреждающие полосы
        for (float y : { 22.0f, b.getHeight() - 34.0f })
        {
            juce::Path stripe;
            for (float x = -20.0f; x < b.getWidth(); x += 40.0f)
            {
                stripe.addQuadrilateral (x, y + 12.0f, x + 20.0f, y + 12.0f, x + 30.0f, y, x + 10.0f, y);
            }
            g.setColour (juce::Colour (0xffffc400).withAlpha (0.55f));
            g.fillPath (stripe);
        }

        g.setColour (juce::Colour (0xffff4030));
        g.setFont (juce::FontOptions (30.0f, juce::Font::bold).withKerningFactor (0.08f));
        g.drawText ("!! KNOB JAMMED !!", 0, 70, getWidth(), 44, juce::Justification::centred);

        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText (mode == Mode::math ? "SYSTEM MALFUNCTION - SOLVE TO FIX" : "SYSTEM MALFUNCTION - TYPE THE CODE TO FIX",
                    0, 122, getWidth(), 24, juce::Justification::centred);

        if (mode == Mode::math)
        {
            g.setFont (juce::FontOptions (44.0f, juce::Font::bold));
            g.drawText (question, 0, 170, getWidth(), 70, juce::Justification::centred);
        }
        else
        {
            paintCaptcha (g, juce::Rectangle<float> ((float) getWidth() * 0.5f - 140.0f, 160.0f, 280.0f, 90.0f));
        }

        if (wrong)
        {
            g.setColour (juce::Colour (0xffffa030));
            g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            g.drawText ("WRONG - NEW TASK", 0, 392, getWidth(), 22, juce::Justification::centred);
        }
    }

    void resized() override
    {
        input.setBounds (110, 290, getWidth() - 220, 42);
        fixButton.setBounds (140, 344, getWidth() - 280, 40);
    }

private:
    enum class Mode { math, captcha };

    void generate()
    {
        auto& rnd = juce::Random::getSystemRandom();
        mode = rnd.nextBool() ? Mode::math : Mode::captcha;

        if (mode == Mode::math)
        {
            int a = rnd.nextInt (90) + 10;
            int b = rnd.nextInt (90) + 10;
            const int op = rnd.nextInt (3);

            if (op == 0)      { answer = juce::String (a + b); question = juce::String (a) + " + " + juce::String (b) + " = ?"; }
            else if (op == 1) { if (b > a) std::swap (a, b); answer = juce::String (a - b); question = juce::String (a) + " - " + juce::String (b) + " = ?"; }
            else              { a = rnd.nextInt (9) + 3; b = rnd.nextInt (9) + 3; answer = juce::String (a * b); question = juce::String (a) + " x " + juce::String (b) + " = ?"; }
        }
        else
        {
            static const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";   // без путающихся 0/O, 1/I
            code.clear();
            for (int i = 0; i < codeLen; ++i)
            {
                code += juce::String::charToString ((juce::juce_wchar) alphabet[rnd.nextInt ((int) sizeof (alphabet) - 1)]);
                charRotation[(size_t) i] = (rnd.nextFloat() - 0.5f) * 0.9f;
                charOffset[(size_t) i]   = (rnd.nextFloat() - 0.5f) * 18.0f;
                charColour[(size_t) i]   = juce::Colour::fromHSV (rnd.nextFloat(), 0.35f, 1.0f, 1.0f);
            }
            answer = code;

            noiseLines.clear();
            for (int i = 0; i < 7; ++i)
                noiseLines.push_back ({ rnd.nextFloat(), rnd.nextFloat(), rnd.nextFloat(), rnd.nextFloat() });
            noiseDots.clear();
            for (int i = 0; i < 90; ++i)
                noiseDots.push_back ({ rnd.nextFloat(), rnd.nextFloat() });
        }

        wrong = false;
    }

    void paintCaptcha (juce::Graphics& g, juce::Rectangle<float> box)
    {
        g.setColour (juce::Colour (0xff10163a));
        g.fillRoundedRectangle (box, 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawRoundedRectangle (box, 10.0f, 1.2f);

        g.saveState();
        g.reduceClipRegion (box.toNearestInt());

        for (size_t i = 0; i < noiseDots.size(); ++i)
        {
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.fillRect (box.getX() + noiseDots[i].x * box.getWidth(), box.getY() + noiseDots[i].y * box.getHeight(), 2.0f, 2.0f);
        }

        const float step = box.getWidth() / (float) (codeLen + 0.4f);
        for (int i = 0; i < codeLen; ++i)
        {
            const float cx = box.getX() + step * ((float) i + 0.9f);
            const float cy = box.getCentreY() + charOffset[(size_t) i];
            g.saveState();
            g.addTransform (juce::AffineTransform::rotation (charRotation[(size_t) i], cx, cy));
            g.setColour (charColour[(size_t) i]);
            g.setFont (juce::FontOptions (46.0f, juce::Font::bold));
            g.drawText (code.substring (i, i + 1), juce::Rectangle<float> (cx - 24.0f, cy - 30.0f, 48.0f, 60.0f), juce::Justification::centred);
            g.restoreState();
        }

        for (size_t i = 0; i < noiseLines.size(); ++i)
        {
            const auto& l = noiseLines[i];
            g.setColour (i % 2 ? star::col::pink.withAlpha (0.7f) : star::col::cyan.withAlpha (0.7f));
            g.drawLine (box.getX() + l.x1 * box.getWidth(), box.getY() + l.y1 * box.getHeight(),
                        box.getX() + l.x2 * box.getWidth(), box.getY() + l.y2 * box.getHeight(), 1.6f);
        }

        g.restoreState();
    }

    void check()
    {
        if (input.getText().trim().equalsIgnoreCase (answer))
        {
            if (fixed)
                fixed();
            return;
        }

        wrong = true;
        input.clear();
        generate();
        repaint();
    }

    void timerCallback() override
    {
        flash = ! flash;
        repaint();
    }

    struct Line { float x1, y1, x2, y2; };
    struct Dot  { float x, y; };

    static constexpr int codeLen = 5;

    StarLookAndFeel laf;
    std::function<void()> fixed;
    juce::TextEditor input;
    juce::TextButton fixButton;
    juce::String question, answer, code;
    Mode mode = Mode::math;
    std::array<float, codeLen> charRotation {}, charOffset {};
    std::array<juce::Colour, codeLen> charColour {};
    std::vector<Line> noiseLines;
    std::vector<Dot> noiseDots;
    bool flash = false, wrong = false;
};

//==============================================================================
//  КАЗИНО-АПГРЕЙДЕР
//==============================================================================
class CasinoPanel : public juce::Component,
                    private juce::Timer
{
public:
    explicit CasinoPanel (STAROFLIFEProcessor& p)
        : proc (p)
    {
        chanceSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        chanceSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        chanceSlider.setRange (5.0, 90.0, 1.0);
        chanceSlider.setValue (StarEvents::CASINO_WIN * 100.0, juce::dontSendNotification);
        chanceSlider.setColour (juce::Slider::trackColourId, star::col::gold);
        chanceSlider.setColour (juce::Slider::thumbColourId, juce::Colours::white);
        chanceSlider.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff3a1a3a));
        chanceSlider.onValueChange = [this] { repaint(); };
        addAndMakeVisible (chanceSlider);

        spinButton.setButtonText ("UPGRADE");
        star::styleButton (spinButton, juce::Colour (0xff3a0f2f), star::col::gold);
        spinButton.onClick = [this] { spin(); };
        addAndMakeVisible (spinButton);

        setLookAndFeel (&laf);
        startTimerHz (60);
    }

    ~CasinoPanel() override
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        star::paintBackdrop (g, b, juce::Colour (0xff1f0a36), juce::Colour (0xff0a0314));

        const float cx = b.getCentreX(), cy = 175.0f, radius = 122.0f;
        const float chance = (float) chanceSlider.getValue() / 100.0f;
        const float twoPi = juce::MathConstants<float>::twoPi;

        // обод
        g.setColour (star::col::gold.withAlpha (0.15f));
        g.fillEllipse (cx - radius - 12.0f, cy - radius - 12.0f, (radius + 12.0f) * 2.0f, (radius + 12.0f) * 2.0f);

        juce::Path lose;
        lose.addPieSegment (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, twoPi * chance, twoPi, 0.0f);
        g.setColour (juce::Colour (0xff4a1030));
        g.fillPath (lose);

        juce::Path win;
        win.addPieSegment (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 0.0f, twoPi * chance, 0.0f);
        g.setGradientFill (juce::ColourGradient (star::col::gold, cx, cy - radius, juce::Colour (0xffff9a2f), cx, cy + radius, false));
        g.fillPath (win);

        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 2.0f);

        // стрелка
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (needle, cx, cy));
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawLine (cx + 1.5f, cy + 1.5f, cx + 1.5f, cy - radius + 6.0f, 4.0f);
        g.setColour (juce::Colours::white);
        g.drawLine (cx, cy, cx, cy - radius + 4.0f, 3.0f);
        g.restoreState();
        g.setColour (juce::Colours::white);
        g.fillEllipse (cx - 9.0f, cy - 9.0f, 18.0f, 18.0f);

        // шанс и множитель
        g.setColour (star::col::gold);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText ("CHANCE " + juce::String (juce::roundToInt (chance * 100.0f)) + "%     x"
                        + juce::String (95.0f / (chance * 100.0f), 1),
                    0, 312, getWidth(), 22, juce::Justification::centred);

        g.setColour (juce::Colours::white.withAlpha (0.65f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("GOLD ZONE = WIN. WIN = ALL KNOBS GO RANDOM", 0, 372, getWidth(), 18, juce::Justification::centred);

        g.setColour (resultColour);
        g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
        g.drawText (result, 0, 440, getWidth(), 28, juce::Justification::centred);
    }

    void resized() override
    {
        chanceSlider.setBounds (50, 338, getWidth() - 100, 26);
        spinButton.setBounds (110, 394, getWidth() - 220, 38);
    }

private:
    void spin()
    {
        if (spinning)
            return;

        auto& rnd = juce::Random::getSystemRandom();
        const float twoPi = juce::MathConstants<float>::twoPi;
        const float chance = (float) chanceSlider.getValue() / 100.0f;

        const float landing = rnd.nextFloat() * twoPi;
        needle = std::fmod (needle, twoPi);
        target = needle + twoPi * 4.0f + (landing - needle > 0 ? landing - needle : landing - needle + twoPi);
        willWin = landing < twoPi * chance;

        spinning = true;
        result = {};
        spinButton.setEnabled (false);
        chanceSlider.setEnabled (false);
    }

    void timerCallback() override
    {
        if (! spinning)
            return;

        const float remaining = target - needle;
        needle += juce::jmax (0.004f, remaining * 0.035f);

        if (target - needle < 0.003f)
        {
            needle = target;
            spinning = false;
            spinButton.setEnabled (true);
            chanceSlider.setEnabled (true);

            if (willWin)
            {
                result = "UPGRADED! KNOBS RANDOMIZED";
                resultColour = star::col::gold;
                proc.randomizeKnobs();
            }
            else
            {
                result = "LOL. NO UPGRADE.";
                resultColour = star::col::pink;
            }
        }

        repaint();
    }

    StarLookAndFeel laf;
    STAROFLIFEProcessor& proc;
    juce::Slider chanceSlider;
    juce::TextButton spinButton;
    float needle = 0.0f, target = 0.0f;
    bool spinning = false, willWin = false;
    juce::String result;
    juce::Colour resultColour = star::col::gold;
};

class CasinoWindow : public juce::DialogWindow
{
public:
    explicit CasinoWindow (STAROFLIFEProcessor& p)
        : DialogWindow ("CASINO", juce::Colour (0xff12061f), true)
    {
        setContentOwned (new CasinoPanel (p), false);
        setResizable (false, false);
        setUsingNativeTitleBar (true);
        centreWithSize (420, 500);
        setVisible (true);
        toFront (true);
    }

    void closeButtonPressed() override
    {
        if (onClosed)
            juce::MessageManager::callAsync (onClosed);
        setVisible (false);
    }

    std::function<void()> onClosed;
};

//==============================================================================
//  ПОДАРОК
//==============================================================================
class GiftPanel : public juce::Component
{
public:
    GiftPanel()
    {
        openButton.setButtonText ("OPEN");
        star::styleButton (openButton, juce::Colour (0xff3a0f2f), star::col::gold);
        openButton.onClick = [this]
        {
            opened = true;
            linkBox.setText (StarEvents::GIFT_LINK, juce::dontSendNotification);
            linkBox.setVisible (true);
            copyButton.setVisible (true);
            browserButton.setVisible (true);
            openButton.setVisible (false);
            repaint();
        };
        addAndMakeVisible (openButton);

        linkBox.setReadOnly (true);
        star::styleInput (linkBox, 11.0f);
        linkBox.setJustification (juce::Justification::centredLeft);   // длинная ссылка читается с начала
        linkBox.setVisible (false);
        addAndMakeVisible (linkBox);

        copyButton.setButtonText ("COPY LINK");
        star::styleButton (copyButton, juce::Colour (0xff0f3a6b), star::col::cyan);
        copyButton.onClick = []
        {
            juce::SystemClipboard::copyTextToClipboard (StarEvents::GIFT_LINK);
        };
        copyButton.setVisible (false);
        addAndMakeVisible (copyButton);

        browserButton.setButtonText ("OPEN IN BROWSER");
        star::styleButton (browserButton, juce::Colour (0xff0b3a2f), star::col::green);
        browserButton.onClick = [] { juce::URL (StarEvents::GIFT_LINK).launchInDefaultBrowser(); };
        browserButton.setVisible (false);
        addAndMakeVisible (browserButton);

        setLookAndFeel (&laf);
    }

    ~GiftPanel() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        star::paintBackdrop (g, b, juce::Colour (0xff2a1148), juce::Colour (0xff0d0518));

        if (! opened)
        {
            const float cx = b.getCentreX(), cy = 140.0f, s = 62.0f;

            // коробка
            g.setColour (star::col::pink);
            g.fillRoundedRectangle (cx - s, cy - s * 0.45f, s * 2.0f, s * 1.45f, 8.0f);
            g.setColour (star::col::pink.brighter (0.25f));
            g.fillRoundedRectangle (cx - s - 6.0f, cy - s * 0.75f, s * 2.0f + 12.0f, s * 0.38f, 7.0f);
            // лента
            g.setColour (star::col::gold);
            g.fillRect (cx - 12.0f, cy - s * 0.75f, 24.0f, s * 1.75f);
            // бант
            g.fillEllipse (cx - s * 0.62f - 8.0f, cy - s * 1.15f, s * 0.8f, s * 0.5f);
            g.fillEllipse (cx + s * 0.62f - s * 0.8f + 8.0f, cy - s * 1.15f, s * 0.8f, s * 0.5f);

            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (16.0f, juce::Font::bold).withKerningFactor (0.1f));
            g.drawText ("A MYSTERY GIFT APPEARED", 0, 250, getWidth(), 26, juce::Justification::centred);
        }
        else
        {
            g.setColour (juce::Colours::white);
            g.setFont (juce::FontOptions (16.0f, juce::Font::bold).withKerningFactor (0.1f));
            g.drawText ("HERE IS YOUR GIFT:", 0, 100, getWidth(), 24, juce::Justification::centred);
        }
    }

    void resized() override
    {
        openButton.setBounds (110, 300, getWidth() - 220, 38);
        linkBox.setBounds (20, 150, getWidth() - 40, 34);
        copyButton.setBounds (110, 205, getWidth() - 220, 34);
        browserButton.setBounds (80, 250, getWidth() - 160, 34);
    }

private:
    StarLookAndFeel laf;
    juce::TextButton openButton, copyButton, browserButton;
    juce::TextEditor linkBox;
    bool opened = false;
};

class GiftWindow : public juce::DialogWindow
{
public:
    GiftWindow()
        : DialogWindow ("GIFT", juce::Colour (0xff1a0b2e), true)
    {
        setContentOwned (new GiftPanel(), false);
        setResizable (false, false);
        setUsingNativeTitleBar (true);
        centreWithSize (420, 380);
        setVisible (true);
        toFront (true);
    }

    void closeButtonPressed() override
    {
        if (onClosed)
            juce::MessageManager::callAsync (onClosed);
        setVisible (false);
    }

    std::function<void()> onClosed;
};

//==============================================================================
//  РАЦИЯ: пропала связь, настрой частоту ручками.
//    SAT = грубо (88 - 108 МГц), DLY = точно (+0 ... +0.4 МГц)
//  Пока идёт настройка, звук тонет в шуме. Настоящие значения ручек запоминаются
//  в процессоре и возвращаются после настройки.
//==============================================================================
class RadioOverlay : public juce::Component,
                     private juce::Timer
{
public:
    RadioOverlay (STAROFLIFEProcessor& p, std::function<void()> onFixed)
        : proc (p), fixed (std::move (onFixed))
    {
        target = 90.0 + juce::Random::getSystemRandom().nextDouble() * 16.0;
        startTimerHz (20);
    }

    ~RadioOverlay() override { stopTimer(); }

    static double frequencyFromKnobs (float coarsePercent, float finePercent)
    {
        return 88.0 + 0.20 * coarsePercent + 0.004 * finePercent;
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        star::paintBackdrop (g, b, juce::Colour (0xff072233), juce::Colour (0xff020b12));

        auto& rnd = juce::Random::getSystemRandom();

        // шум на экране
        const int specks = (int) (700.0f * noiseLevel);
        for (int i = 0; i < specks; ++i)
        {
            g.setColour (juce::Colours::white.withAlpha (0.10f + rnd.nextFloat() * 0.45f));
            g.fillRect (rnd.nextFloat() * b.getWidth(), rnd.nextFloat() * b.getHeight(), 4.0f, 2.0f);
        }

        const bool linked = restored;
        g.setColour (linked ? star::col::green : (flicker ? star::col::green : star::col::green.withAlpha (0.35f)));
        g.setFont (juce::FontOptions (30.0f, juce::Font::bold).withKerningFactor (0.1f));
        g.drawText (linked ? "LINK RESTORED" : "NO SIGNAL", 0, 36, getWidth(), 40, juce::Justification::centred);

        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.setFont (juce::FontOptions (12.0f).withKerningFactor (0.05f));
        g.drawText ("TURN THE KNOBS BELOW:  SAT = COARSE   DLY = FINE", 0, 80, getWidth(), 18, juce::Justification::centred);

        // частота
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (46.0f, juce::Font::bold));
        g.drawText (juce::String (frequency, 2) + " MHz", 0, 120, getWidth(), 60, juce::Justification::centred);

        // шкала 88..108 со стрелкой текущей частоты
        {
            const float x0 = 40.0f, x1 = (float) getWidth() - 40.0f, y = 235.0f;
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            for (int m = 88; m <= 108; ++m)
            {
                const float x = juce::jmap ((float) m, 88.0f, 108.0f, x0, x1);
                g.drawLine (x, y, x, y + (m % 5 == 0 ? 18.0f : 9.0f), 1.0f);
                if (m % 5 == 0)
                {
                    g.setFont (juce::FontOptions (11.0f));
                    g.drawText (juce::String (m), (int) x - 15, (int) y + 22, 30, 14, juce::Justification::centred);
                }
            }
            const float fx = juce::jmap ((float) juce::jlimit (88.0, 108.0, frequency), 88.0f, 108.0f, x0, x1);
            g.setColour (star::col::pink);
            g.drawLine (fx, y - 18.0f, fx, y + 22.0f, 3.0f);
        }

        // уровень сигнала
        const int bars = (int) (proximity * 12.0f + 0.5f);
        const float bw = 22.0f, gap = 6.0f;
        const float startX = b.getCentreX() - (12.0f * (bw + gap) - gap) * 0.5f;
        for (int i = 0; i < 12; ++i)
        {
            const float h = 8.0f + (float) i * 2.5f;
            g.setColour (i < bars ? star::col::green : juce::Colours::white.withAlpha (0.12f));
            g.fillRoundedRectangle (startX + (float) i * (bw + gap), 330.0f - h, bw, h, 3.0f);
        }

        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("SIGNAL STRENGTH", 0, 340, getWidth(), 18, juce::Justification::centred);
        g.drawText ("YOUR KNOB SETTINGS ARE RESTORED WHEN THE LINK IS BACK", 0, 408, getWidth(), 18, juce::Justification::centred);
    }

private:
    void timerCallback() override
    {
        flicker = ! flicker;

        if (restored)
        {
            if (--closeDelay <= 0)
            {
                stopTimer();
                if (fixed)
                    fixed();
            }
            repaint();
            return;
        }

        const auto knobs = proc.getKnobValues();
        frequency = frequencyFromKnobs (knobs[0], knobs[1]);   // SAT, DLY

        const double dist = std::abs (frequency - target);
        proximity = 1.0f - juce::jlimit (0.0f, 1.0f, (float) dist / 4.0f);
        noiseLevel = 0.95f - proximity * 0.9f;
        proc.setRadioStatic (noiseLevel);

        if (dist < 0.12)
        {
            if (++holdTicks >= 14)    // ~0.7 секунды удержания
            {
                restored = true;
                closeDelay = 24;
                proc.setRadioStatic (0.0f);
                noiseLevel = 0.0f;
            }
        }
        else
        {
            holdTicks = 0;
        }

        repaint();
    }

    STAROFLIFEProcessor& proc;
    std::function<void()> fixed;
    double target = 98.0, frequency = 88.0;
    float proximity = 0.0f, noiseLevel = 0.95f;
    int holdTicks = 0, closeDelay = 0;
    bool restored = false, flicker = false;
};

//==============================================================================
//  ВИДЕО: ищется в папке Media (или на рабочем столе, см. StarCommon.h)
//  и открывается в проигрывателе Windows по умолчанию.
//==============================================================================
namespace StarVideo
{
    inline bool available() { return StarMedia::findVideo().existsAsFile(); }

    inline bool play()
    {
        const auto f = StarMedia::findVideo();
        return f.existsAsFile() && f.startAsProcess();
    }
}
