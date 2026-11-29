#include "GoodizerEngine.h"

namespace sol
{

//==============================================================================
GoodizerEngine::Controls GoodizerEngine::mapAmounts (const Amounts& amounts) noexcept
{
    const float aSat = juce::jlimit (0.0f, 1.0f, amounts.saturation);
    const float aCmp = juce::jlimit (0.0f, 1.0f, amounts.compressor);
    const float aDly = juce::jlimit (0.0f, 1.0f, amounts.delay);
    const float aRev = juce::jlimit (0.0f, 1.0f, amounts.reverb);

    Controls c;

    // --- Сатуратор: tanh с небольшим смещением (добавляет чётные гармоники, «тепло»).
    //     satMix = 0 при aSat = 0, то есть на нуле сатуратор полностью выключен.
    const float driveDb = 3.0f + 11.0f * aSat;
    c.drive   = juce::Decibels::decibelsToGain (driveDb);
    c.bias    = 0.12f * aSat;
    c.satMix  = 0.85f * std::pow (aSat, 0.9f);
    c.satComp = 1.0f / c.drive;

    // --- Компрессор: порог уходит вниз, ratio растёт, makeup подтягивает громкость.
    //     ratio = 1 на нуле, то есть компрессор не работает.
    c.compThresholdDb = -4.0f - 18.0f * aCmp;
    c.compRatio       = 1.0f + 3.0f * std::pow (aCmp, 0.75f);
    c.compAttackMs    = 15.0f - 8.0f * aCmp;
    c.compReleaseMs   = 160.0f - 70.0f * aCmp;
    c.compMakeupDb    = 0.60f * (-c.compThresholdDb) * (1.0f - 1.0f / c.compRatio);

    // --- Дилей 1/4: громкость повторов и feedback растут вместе с ручкой.
    c.delayWet      = 0.34f * std::pow (aDly, 1.4f);
    c.delayFeedback = 0.22f + 0.28f * aDly;

    // --- Реверб: громкость и длина хвоста (RT60) растут вместе с ручкой.
    c.reverbWet   = 0.38f * std::pow (aRev, 1.3f);
    c.reverbDecay = 1.0f + 1.6f * aRev;

    // --- Мягкий потолок на выходе включается сразу, как только любая ручка сдвинулась.
    const float anyAmount = juce::jmax (juce::jmax (aSat, aCmp), juce::jmax (aDly, aRev));
    c.ceilingMix = juce::jlimit (0.0f, 1.0f, anyAmount * 20.0f);

    return c;
}

//==============================================================================
void GoodizerEngine::prepare (double sr, int /*maxBlockSize*/)
{
    sampleRate = sr;

    oversampler.initProcessing ((size_t) subBlockSize);
    compressor.prepare (sr);
    delay.prepare (sr);
    reverb.prepare (sr);

    for (auto& s : amountSmoothed)
        s.reset (sr, 0.05);
    dcCoef = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 6.0 / sr));

    reset();
}

void GoodizerEngine::reset()
{
    oversampler.reset();
    compressor.reset();
    delay.reset();
    reverb.reset();

    for (int c = 0; c < 2; ++c)
        dcLow[c] = 0.0f;

    firstAmount = true;
    setAmounts (amountTarget);          // ручки сразу встают на текущие значения
    controls = mapAmounts (amountTarget);
    applyControls (controls);
    firstAmount = true;                 // и первый вызов от хоста тоже ставит значения сразу, без разгона
}

void GoodizerEngine::setAmounts (const Amounts& a) noexcept
{
    amountTarget = { juce::jlimit (0.0f, 1.0f, a.saturation), juce::jlimit (0.0f, 1.0f, a.compressor),
                     juce::jlimit (0.0f, 1.0f, a.delay),      juce::jlimit (0.0f, 1.0f, a.reverb) };

    const float t[4] = { amountTarget.saturation, amountTarget.compressor, amountTarget.delay, amountTarget.reverb };

    for (int i = 0; i < 4; ++i)
    {
        if (firstAmount)
            amountSmoothed[i].setCurrentAndTargetValue (t[i]);
        else
            amountSmoothed[i].setTargetValue (t[i]);
    }

    firstAmount = false;
}

void GoodizerEngine::setTempo (double bpm) noexcept
{
    if (std::isfinite (bpm) && bpm > 1.0)
        tempoBpm = juce::jlimit (20.0, 400.0, bpm);
}

int GoodizerEngine::getLatencySamples() const noexcept
{
    return (int) std::lround (oversampler.getLatencyInSamples());
}

void GoodizerEngine::applyControls (const Controls& c) noexcept
{
    tanhBias = std::tanh (c.bias);
    compressor.setParameters (c.compThresholdDb, c.compRatio, c.compAttackMs, c.compReleaseMs, c.compMakeupDb);
    delay.setFeedback (c.delayFeedback);
    reverb.setDecaySeconds (c.reverbDecay);
}

//==============================================================================
static inline float softCeiling (float x) noexcept
{
    constexpr float knee = 0.8f, ceiling = 0.985f, range = ceiling - knee;

    const float ax = std::abs (x);
    if (ax <= knee)
        return x;

    return std::copysign (knee + range * std::tanh ((ax - knee) / range), x);
}

void GoodizerEngine::process (juce::AudioBuffer<float>& buffer) noexcept
{
    if (buffer.getNumChannels() < 2)
        return;

    const int numSamples = buffer.getNumSamples();
    float* ch[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };

    // мусор (NaN/Inf) из хоста не должен попасть в петли обратной связи
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < numSamples; ++i)
            if (! std::isfinite (ch[c][i]))
                ch[c][i] = 0.0f;

    delay.setTimeSeconds (60.0 / tempoBpm);   // 1/4 ноты

    int pos = 0;
    while (pos < numSamples)
    {
        const int n = juce::jmin (subBlockSize, numSamples - pos);

        // --- параметры на этот кусочек
        for (auto& s : amountSmoothed)
            s.skip (n);

        controls = mapAmounts ({ amountSmoothed[0].getCurrentValue(), amountSmoothed[1].getCurrentValue(),
                                 amountSmoothed[2].getCurrentValue(), amountSmoothed[3].getCurrentValue() });
        applyControls (controls);

        // --- 1. сатуратор на удвоенной частоте (меньше алиасинга)
        if (controls.satMix > 0.0f)
        {
            float* ptrs[2] = { ch[0] + pos, ch[1] + pos };
            juce::dsp::AudioBlock<float> sub (ptrs, 2, (size_t) n);

            auto up = oversampler.processSamplesUp (juce::dsp::AudioBlock<const float> (sub));
            const size_t m = up.getNumSamples();

            for (size_t c = 0; c < 2; ++c)
            {
                float* p = up.getChannelPointer (c);
                for (size_t i = 0; i < m; ++i)
                {
                    const float v = p[i];
                    const float s = (std::tanh (v * controls.drive + controls.bias) - tanhBias) * controls.satComp;
                    p[i] = v + controls.satMix * (s - v);
                }
            }

            oversampler.processSamplesDown (sub);
        }
        else
        {
            // ручка на нуле: звук идёт мимо сатуратора, но через тот же передискретизатор,
            // чтобы задержка (latency) не прыгала
            float* ptrs[2] = { ch[0] + pos, ch[1] + pos };
            juce::dsp::AudioBlock<float> sub (ptrs, 2, (size_t) n);
            oversampler.processSamplesUp (juce::dsp::AudioBlock<const float> (sub));
            oversampler.processSamplesDown (sub);
        }

        // убираем постоянную составляющую от bias сатуратора: вычитаем очень медленный
        // lowpass (6 Гц). Оценка считается всегда, а вес растёт вместе с сатуратором,
        // поэтому на нуле звук не трогается совсем и щелчка при включении нет.
        {
            const float w = juce::jmin (1.0f, controls.satMix * 20.0f);
            for (int c = 0; c < 2; ++c)
            {
                float* p = ch[c] + pos;
                for (int i = 0; i < n; ++i)
                {
                    const float x = p[i];
                    dcLow[c] += dcCoef * (x - dcLow[c]);
                    p[i] = x - w * dcLow[c];
                }
            }
        }

        // --- 2..4. компрессор, дилей, реверб, потолок
        for (int i = 0; i < n; ++i)
        {
            float l = ch[0][pos + i];
            float r = ch[1][pos + i];

            compressor.process (l, r);

            float dl, dr;
            delay.process (l, r, dl, dr);

            // повторы дилея тоже чуть уходят в реверб, чтобы хвосты были «в одном пространстве»
            float rl, rr;
            reverb.process (l + 0.7f * controls.delayWet * dl,
                            r + 0.7f * controls.delayWet * dr, rl, rr);

            float ol = l + controls.delayWet * dl + controls.reverbWet * rl;
            float orr = r + controls.delayWet * dr + controls.reverbWet * rr;

            ol  += controls.ceilingMix * (softCeiling (ol)  - ol);
            orr += controls.ceilingMix * (softCeiling (orr) - orr);

            ch[0][pos + i] = ol;
            ch[1][pos + i] = orr;
        }

        pos += n;
    }
}

} // namespace sol
