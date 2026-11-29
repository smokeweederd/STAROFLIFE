#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "StarCommon.h"

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout STAROFLIFEProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    const char* names[numKnobs] = { "Saturation", "Delay", "Reverb", "Compressor" };

    for (int i = 0; i < numKnobs; ++i)
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { paramIds[i], 1 }, names[i],
            juce::NormalisableRange<float> (0.0f, 100.0f, 0.01f), 0.0f,
            juce::AudioParameterFloatAttributes()
                .withLabel ("%")
                .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)); })
                .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); })));

    return layout;
}

//==============================================================================
STAROFLIFEProcessor::STAROFLIFEProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMS", createParameterLayout())
{
    for (int i = 0; i < numKnobs; ++i)
        paramPtrs[i] = parameters.getRawParameterValue (paramIds[i]);

    formatManager.registerBasicFormats();
    musicThread.startThread (juce::Thread::Priority::normal);
}

STAROFLIFEProcessor::~STAROFLIFEProcessor()
{
    musicPlaying = false;
    musicTransport.setSource (nullptr);
    musicReader.reset();
    musicThread.stopThread (2000);
}

//==============================================================================
void STAROFLIFEProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    currentBlockSize = samplesPerBlock;

    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (engine.getLatencySamples());   // FL Studio сам скомпенсирует

    musicBuffer.setSize (2, juce::jmax (1, samplesPerBlock), false, false, true);
    musicTransport.prepareToPlay (samplesPerBlock, sampleRate);
}

void STAROFLIFEProcessor::releaseResources()
{
    musicTransport.releaseResources();
}

//==============================================================================
std::array<float, STAROFLIFEProcessor::numKnobs> STAROFLIFEProcessor::getKnobValues() const
{
    std::array<float, numKnobs> v {};
    for (int i = 0; i < numKnobs; ++i)
        v[(size_t) i] = paramPtrs[i]->load();
    return v;
}

void STAROFLIFEProcessor::setKnobValues (const std::array<float, numKnobs>& percent)
{
    for (int i = 0; i < numKnobs; ++i)
        if (auto* p = parameters.getParameter (paramIds[i]))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (0.0f, 100.0f, percent[(size_t) i])));
            p->endChangeGesture();
        }
}

void STAROFLIFEProcessor::randomizeKnobs()
{
    auto& rnd = juce::Random::getSystemRandom();
    std::array<float, numKnobs> v {};
    for (auto& x : v)
        x = rnd.nextFloat() * 100.0f;
    setKnobValues (v);
}

//==============================================================================
bool STAROFLIFEProcessor::startGameMusic()
{
    if (musicPlaying.load())
        return true;

    const auto file = StarMedia::findMusic();
    if (! file.existsAsFile())
        return false;

    auto* reader = formatManager.createReaderFor (file);
    if (reader == nullptr)
        return false;

    musicTransport.stop();
    musicTransport.setSource (nullptr);
    musicReader = std::make_unique<juce::AudioFormatReaderSource> (reader, true);
    musicReader->setLooping (true);

    // чтение файла идёт в отдельном потоке (readAhead), в аудио-потоке диск не трогаем
    musicTransport.setSource (musicReader.get(), 32768, &musicThread, reader->sampleRate, 2);
    musicTransport.prepareToPlay (currentBlockSize, currentSampleRate);
    musicTransport.setPosition (0.0);
    musicTransport.start();

    musicPlaying = true;
    return true;
}

void STAROFLIFEProcessor::stopGameMusic()
{
    musicPlaying = false;
    musicTransport.stop();
    musicTransport.setSource (nullptr);
    musicReader.reset();
}

void STAROFLIFEProcessor::setSiren (bool on)
{
    sirenOn.store (on);
}

//==============================================================================
void STAROFLIFEProcessor::beginRadio()
{
    if (radioActive.load())
        return;

    radioSnapshot = getKnobValues();
    radioStatic.store (1.0f);
    radioActive.store (true);
}

void STAROFLIFEProcessor::endRadio (bool restoreKnobs)
{
    if (! radioActive.load())
        return;

    radioActive.store (false);
    radioStatic.store (0.0f);

    if (restoreKnobs)
        setKnobValues (radioSnapshot);
}

bool STAROFLIFEProcessor::isSafeMode() const
{
    return (bool) parameters.state.getProperty ("safeMode", false);
}

void STAROFLIFEProcessor::setSafeMode (bool on)
{
    parameters.state.setProperty ("safeMode", on, nullptr);
}

//==============================================================================
void STAROFLIFEProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (auto ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    const int numSamples = buffer.getNumSamples();

    // --- эффекты: темп проекта нужен, чтобы дилей был ровно 1/4
    if (auto* host = getPlayHead())
        if (auto position = host->getPosition())
            if (auto bpm = position->getBpm())
                engine.setTempo (*bpm);

    engine.setAmounts ({ paramPtrs[0]->load() * 0.01f,    // saturation
                         paramPtrs[3]->load() * 0.01f,    // compressor
                         paramPtrs[1]->load() * 0.01f,    // delay
                         paramPtrs[2]->load() * 0.01f }); // reverb
    engine.process (buffer);

    const int numCh = buffer.getNumChannels();

    // --- музыка из Тетриса (после эффектов, чтобы звучала чисто)
    if (musicPlaying.load() && numCh >= 2 && numSamples <= musicBuffer.getNumSamples())
    {
        musicBuffer.clear();
        juce::AudioSourceChannelInfo info (&musicBuffer, 0, numSamples);
        musicTransport.getNextAudioBlock (info);

        for (int ch = 0; ch < 2; ++ch)
            buffer.addFrom (ch, 0, musicBuffer, ch, 0, numSamples, 0.9f);
    }

    // --- сирена: 650 Гц ± 250 Гц, «воет» 1.2 раза в секунду
    if (sirenOn.load())
    {
        const float twoPi = juce::MathConstants<float>::twoPi;
        const float lfoInc = twoPi * 1.2f / (float) currentSampleRate;

        for (int i = 0; i < numSamples; ++i)
        {
            const float f = 650.0f + 250.0f * std::sin (sirenLfo);
            sirenLfo += lfoInc;
            if (sirenLfo > twoPi) sirenLfo -= twoPi;

            sirenPhase += twoPi * f / (float) currentSampleRate;
            if (sirenPhase > twoPi) sirenPhase -= twoPi;

            const float s = 0.12f * std::sin (sirenPhase);
            for (int ch = 0; ch < numCh; ++ch)
                buffer.getWritePointer (ch)[i] += s;
        }
    }
    else
    {
        sirenPhase = sirenLfo = 0.0f;
    }

    // --- рация: звук тонет в шуме, пока частота не настроена
    {
        const float target = radioStatic.load();
        if (target > 0.0f || staticSmoothed > 0.001f)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                staticSmoothed += 0.0008f * (target - staticSmoothed);

                const float white = noiseRandom.nextFloat() * 2.0f - 1.0f;
                staticLp += 0.45f * (white - staticLp);   // немного темнее белого шума
                const float noise = staticLp * 0.35f * staticSmoothed;

                for (int ch = 0; ch < numCh; ++ch)
                {
                    float* d = buffer.getWritePointer (ch);
                    d[i] = d[i] * (1.0f - 0.9f * staticSmoothed) + noise;
                }
            }
        }
        else
        {
            staticSmoothed = 0.0f;
        }
    }
}

//==============================================================================
juce::AudioProcessorEditor* STAROFLIFEProcessor::createEditor()
{
    return new STAROFLIFEEditor (*this);
}

void STAROFLIFEProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();

    // если сейчас идёт «рация», сохраняем настоящие значения ручек, а не временные
    if (radioActive.load())
        for (int i = 0; i < numKnobs; ++i)
        {
            auto child = state.getChildWithProperty ("id", paramIds[i]);
            if (child.isValid())
                child.setProperty ("value", radioSnapshot[(size_t) i], nullptr);
        }

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void STAROFLIFEProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new STAROFLIFEProcessor();
}
