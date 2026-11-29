#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <cmath>
#include <vector>

// Вся обработка звука живёт здесь. PluginProcessor только передаёт сюда буфер,
// значение ручки и темп из FL Studio.
//
// Цепочка:  сатуратор -> компрессор -> (дилей 1/4 + реверб параллельно) -> мягкий потолок

namespace sol
{

//==============================================================================
/** Однополюсный фильтр. lowpass() и highpass() считают от одного состояния. */
struct OnePole
{
    void setCutoff (double hz, double sampleRate) noexcept
    {
        const auto w = 2.0 * juce::MathConstants<double>::pi * hz / sampleRate;
        a = (float) (1.0 - std::exp (-w));
    }

    void reset() noexcept { z = 0.0f; }

    float lowpass (float x) noexcept  { z += a * (x - z); return z; }
    float highpass (float x) noexcept { return x - lowpass (x); }

    float a = 0.1f;
    float z = 0.0f;
};

//==============================================================================
/** Кольцевой буфер с дробным чтением (кубическая интерполяция Эрмита).
    Читать нужно ДО push(): read(d) вернёт звук, записанный d сэмплов назад (d >= 2). */
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        size = juce::nextPowerOfTwo (maxDelaySamples + 8);
        buffer.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writePos = 0;
    }

    void reset() noexcept
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
    }

    void push (float x) noexcept
    {
        buffer[(size_t) writePos] = x;
        writePos = (writePos + 1) & mask;
    }

    float readInt (int delay) const noexcept { return at (delay); }

    float read (float delay) const noexcept
    {
        const int   i = (int) delay;
        const float t = delay - (float) i;

        const float a = at (i - 1), b = at (i), c = at (i + 1), d = at (i + 2);
        const float c1 = 0.5f * (c - a);
        const float c2 = a - 2.5f * b + 2.0f * c - 0.5f * d;
        const float c3 = 0.5f * (d - a) + 1.5f * (b - c);
        return ((c3 * t + c2) * t + c1) * t + b;
    }

private:
    float at (int d) const noexcept { return buffer[(size_t) ((writePos - d) & mask)]; }

    std::vector<float> buffer;
    int size = 0, mask = 0, writePos = 0;
};

//==============================================================================
/** Шрёдеровский all-pass: размазывает атаки на входе реверба. */
class AllpassFilter
{
public:
    void prepare (int lengthSamples, float gain)
    {
        len = juce::jmax (2, lengthSamples);
        g = gain;
        line.prepare (len + 4);
    }

    void reset() noexcept { line.reset(); }

    float process (float x) noexcept
    {
        const float wd = line.readInt (len);
        const float w  = x + g * wd;
        line.push (w);
        return -g * w + wd;
    }

private:
    DelayLine line;
    int len = 2;
    float g = 0.6f;
};

//==============================================================================
/** Компрессор: детектор по пику обеих каналов (стерео-связка), мягкое колено 8 дБ,
    сглаживание уменьшения усиления в децибелах (attack/release). */
class Compressor
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        reset();
        setParameters (0.0f, 1.0f, 10.0f, 100.0f, 0.0f);
    }

    void reset() noexcept { gainReductionDb = 0.0f; }

    void setParameters (float thresholdDb, float ratio, float attackMs, float releaseMs, float makeupDb) noexcept
    {
        threshold = thresholdDb;
        slope     = 1.0f / juce::jmax (1.0f, ratio) - 1.0f;   // <= 0
        attackCoef  = std::exp (-1.0f / (0.001f * attackMs  * (float) sampleRate));
        releaseCoef = std::exp (-1.0f / (0.001f * releaseMs * (float) sampleRate));
        makeup = makeupDb;
    }

    void process (float& l, float& r) noexcept
    {
        const float level   = std::max (std::abs (l), std::abs (r));
        const float levelDb = 20.0f * std::log10 (std::max (level, 1.0e-6f));
        const float over    = levelDb - threshold;

        float target = 0.0f;
        if (2.0f * over > -kneeDb)
        {
            if (2.0f * over < kneeDb)
            {
                const float t = over + 0.5f * kneeDb;
                target = slope * t * t / (2.0f * kneeDb);
            }
            else
            {
                target = slope * over;
            }
        }

        const float coef = target < gainReductionDb ? attackCoef : releaseCoef;
        gainReductionDb = coef * gainReductionDb + (1.0f - coef) * target;

        const float g = std::exp ((gainReductionDb + makeup) * 0.11512925f);   // дБ -> усиление
        l *= g;
        r *= g;
    }

private:
    static constexpr float kneeDb = 8.0f;

    double sampleRate = 44100.0;
    float threshold = 0.0f, slope = 0.0f, makeup = 0.0f;
    float attackCoef = 0.0f, releaseCoef = 0.0f;
    float gainReductionDb = 0.0f;
};

//==============================================================================
/** Стерео-дилей. Время задаётся в секундах (движок ставит туда четверть ноты по темпу хоста).
    В петле обратной связи срезаются низ и верх, поэтому повторы ложатся в микс мягче. */
class TempoDelay
{
public:
    static constexpr double maxDelaySeconds = 2.0;

    void prepare (double sr)
    {
        sampleRate = sr;
        const int maxSamples = (int) std::ceil (maxDelaySeconds * sr) + 16;
        for (auto& d : line)
            d.prepare (maxSamples);

        for (int c = 0; c < 2; ++c)
        {
            hp[c].setCutoff (140.0, sr);
            lp[c].setCutoff (4200.0, sr);
        }

        timeSmooth = (float) (1.0 - std::exp (-1.0 / (0.06 * sr)));
        reset();
    }

    void reset() noexcept
    {
        for (auto& d : line) d.reset();
        for (auto& f : hp) f.reset();
        for (auto& f : lp) f.reset();
        snapNext = true;
    }

    void setTimeSeconds (double seconds) noexcept
    {
        target = (float) (juce::jlimit (0.03, maxDelaySeconds, seconds) * sampleRate);
        if (snapNext)
        {
            current  = target;
            snapNext = false;
        }
    }

    void setFeedback (float f) noexcept { feedback = f; }

    void process (float inL, float inR, float& outL, float& outR) noexcept
    {
        current += timeSmooth * (target - current);

        const float yl = line[0].read (current);
        const float yr = line[1].read (current);

        line[0].push (inL + feedback * lp[0].lowpass (hp[0].highpass (yl)));
        line[1].push (inR + feedback * lp[1].lowpass (hp[1].highpass (yr)));

        outL = yl;
        outR = yr;
    }

private:
    DelayLine line[2];
    OnePole hp[2], lp[2];
    double sampleRate = 44100.0;
    float target = 22050.0f, current = 22050.0f, timeSmooth = 0.001f, feedback = 0.3f;
    bool snapNext = true;
};

//==============================================================================
/** Реверб на сети с обратной связью (FDN): 8 линий задержки, ортогональная матрица
    Адамара, затухание и тёмный хвост через фильтр в каждой линии, лёгкая модуляция
    против металлического звона. Вход: фильтры -> предзадержка -> all-pass. */
class FdnReverb
{
public:
    static constexpr int N = 8;

    void prepare (double sr)
    {
        sampleRate = sr;

        static constexpr double baseMs[N] = { 29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.3, 71.9 };
        modDepth = (float) (1.6 * sr / 44100.0);

        for (int i = 0; i < N; ++i)
        {
            len[i] = nextPrime ((int) std::lround (baseMs[i] * 0.001 * sr));
            line[i].prepare (len[i] + (int) std::ceil (modDepth) + 8);
            lfoPhase[i] = (float) i / (float) N;
            lfoInc[i]   = (float) ((0.09 + 0.031 * i) / sr);
        }

        preSamples = juce::jmax (2, (int) std::lround (0.014 * sr));
        for (auto& p : pre)
            p.prepare (preSamples + 4);

        const double k = sr / 44100.0;
        const int apLen[2] = { (int) std::lround (142 * k), (int) std::lround (107 * k) };
        for (int c = 0; c < 2; ++c)
        {
            for (int s = 0; s < 2; ++s)
                diffuser[c][s].prepare (apLen[s] + c * 3, 0.6f);

            inHp[c].setCutoff (190.0, sr);
            inLp[c].setCutoff (9000.0, sr);
        }

        dampA = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 5500.0 / sr));

        reset();
        setDecaySeconds (1.5f);
    }

    void reset() noexcept
    {
        for (auto& l : line) l.reset();
        for (auto& p : pre) p.reset();
        for (auto& cc : diffuser) for (auto& a : cc) a.reset();
        for (auto& f : inHp) f.reset();
        for (auto& f : inLp) f.reset();
        for (auto& s : damp) s = 0.0f;
    }

    /** RT60: за сколько секунд хвост падает на 60 дБ. */
    void setDecaySeconds (float rt60) noexcept
    {
        rt60 = juce::jmax (0.1f, rt60);
        for (int i = 0; i < N; ++i)
            gain[i] = std::pow (10.0f, -3.0f * (float) len[i] / ((float) sampleRate * rt60));
    }

    void process (float inL, float inR, float& outL, float& outR) noexcept
    {
        // вход
        float x[2] = { inL, inR };
        for (int c = 0; c < 2; ++c)
        {
            float v = inLp[c].lowpass (inHp[c].highpass (x[c]));
            const float delayed = pre[c].readInt (preSamples);
            pre[c].push (v);
            v = diffuser[c][1].process (diffuser[c][0].process (delayed));
            x[c] = v;
        }

        // линии
        float d[N], y[N];
        for (int i = 0; i < N; ++i)
        {
            const float mod = modDepth * std::sin (6.2831853f * lfoPhase[i]);
            lfoPhase[i] += lfoInc[i];
            if (lfoPhase[i] >= 1.0f) lfoPhase[i] -= 1.0f;

            d[i] = line[i].read ((float) len[i] + mod);
            damp[i] += dampA * (d[i] - damp[i]);
            y[i] = gain[i] * damp[i];
        }

        hadamard8 (y);

        constexpr float norm = 0.35355339f;   // 1/sqrt(8) - матрица остаётся ортогональной
        for (int i = 0; i < N; ++i)
            line[i].push (inputGain * x[i & 1] + norm * y[i]);

        outL = outputGain * (d[0] + d[2] - d[4] - d[6]);
        outR = outputGain * (d[1] - d[3] + d[5] - d[7]);
    }

    float inputGain  = 0.35f;
    float outputGain = 1.7f;

private:
    static void hadamard8 (float* v) noexcept
    {
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h << 1)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = v[j], b = v[j + h];
                    v[j]     = a + b;
                    v[j + h] = a - b;
                }
    }

    static int nextPrime (int n)
    {
        auto isPrime = [] (int v)
        {
            if (v < 2) return false;
            for (int k = 2; k * k <= v; ++k)
                if (v % k == 0) return false;
            return true;
        };
        while (! isPrime (n)) ++n;
        return n;
    }

    double sampleRate = 44100.0;
    DelayLine line[N];
    int   len[N] {};
    float gain[N] {}, damp[N] {}, lfoPhase[N] {}, lfoInc[N] {};
    float modDepth = 1.6f, dampA = 0.5f;

    DelayLine pre[2];
    int preSamples = 600;
    AllpassFilter diffuser[2][2];
    OnePole inHp[2], inLp[2];
};

//==============================================================================
class GoodizerEngine
{
public:
    /** Параметры всех эффектов (получаются из четырёх ручек). */
    struct Controls
    {
        float drive = 1.0f, bias = 0.0f, satMix = 0.0f, satComp = 1.0f;
        float compThresholdDb = 0.0f, compRatio = 1.0f, compAttackMs = 10.0f, compReleaseMs = 100.0f, compMakeupDb = 0.0f;
        float delayWet = 0.0f, delayFeedback = 0.0f;
        float reverbWet = 0.0f, reverbDecay = 1.0f;
        float ceilingMix = 0.0f;
    };

    /** Четыре ручки 0..1. */
    struct Amounts
    {
        float saturation = 0.0f, compressor = 0.0f, delay = 0.0f, reverb = 0.0f;
    };

    GoodizerEngine() = default;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Значения ручек 0..1. Внутри сглаживаются, поэтому щелчков при автоматизации нет. */
    void setAmounts (const Amounts& a) noexcept;

    /** Все четыре сразу (удобно для тестов). */
    void setAmount (float amount01) noexcept { setAmounts ({ amount01, amount01, amount01, amount01 }); }

    /** Темп хоста в ударах в минуту. Дилей = четверть ноты = 60 / bpm секунд. */
    void setTempo (double bpm) noexcept;

    int getLatencySamples() const noexcept;

    /** Стерео-буфер обрабатывается на месте. */
    void process (juce::AudioBuffer<float>& buffer) noexcept;

    /** Как значения ручек превращаются в параметры эффектов. Вся «настройка пресета» здесь. */
    static Controls mapAmounts (const Amounts& a) noexcept;

private:
    static constexpr int subBlockSize = 32;

    void applyControls (const Controls& c) noexcept;

    double sampleRate = 44100.0;
    double tempoBpm = 120.0;
    Amounts amountTarget;
    bool   firstAmount = true;

    // 0 = saturation, 1 = compressor, 2 = delay, 3 = reverb
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> amountSmoothed[4];
    juce::dsp::Oversampling<float> oversampler { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };

    Compressor compressor;
    TempoDelay delay;
    FdnReverb  reverb;

    Controls controls;
    float tanhBias = 0.0f;

    // оценка постоянной составляющей после сатуратора (смещение от bias)
    float dcLow[2] {};
    float dcCoef = 0.001f;
};

} // namespace sol
