#include "CompressorDsp.h"

void CompressorDsp::prepare (double sr, int, int)
{
    sampleRate = sr;
    detector.prepare ((int) std::lround (windowMs * 0.001 * sr));
    rmsCoef = dyn::coefficient (rmsMs, sr);
    for (auto* v : { &threshold, &ratio, &knee, &makeup, &mix })
        v->reset (sr, 0.05);
    reset();
}

void CompressorDsp::reset()
{
    detector.reset();
    meanSquare = 0.0f;
    env = 0.0f;
    first = true;
}

void CompressorDsp::process (juce::AudioBuffer<float>& buffer, const Settings& s)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int n = buffer.getNumSamples();
    if (numChannels <= 0 || n <= 0)
        return;

    const float targets[] = { s.thresholdDb, juce::jmax (1.0f, s.ratio), juce::jmax (0.0f, s.kneeDb), s.makeupDb,
                              juce::jlimit (0.0f, 1.0f, s.mix) };
    juce::SmoothedValue<float>* values[] = { &threshold, &ratio, &knee, &makeup, &mix };
    for (int k = 0; k < 5; ++k)
    {
        if (first)
            values[k]->setCurrentAndTargetValue (targets[k]);
        values[k]->setTargetValue (targets[k]);
    }
    first = false;

    const float attack = dyn::coefficient (s.attackMs, sampleRate);
    const float release = dyn::coefficient (s.releaseMs, sampleRate);

    auto* l = buffer.getWritePointer (0);
    auto* r = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;
    float inMax = 0.0f, outMax = 0.0f, grMax = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float x = juce::jmax (std::abs (l[i]), r != nullptr ? std::abs (r[i]) : 0.0f);
        inMax = juce::jmax (inMax, x);
        const float peakLevel = detector.push (x);   // läuft immer mit, damit ein Umschalten nicht springt
        meanSquare = x * x + rmsCoef * (meanSquare - x * x);
        if (meanSquare < 1.0e-20f)
            meanSquare = 0.0f;
        const float level = s.mode == Mode::rms ? std::sqrt (meanSquare) : peakLevel;

        const float t = threshold.getNextValue();
        const float ra = ratio.getNextValue();
        const float k = knee.getNextValue();
        const float mk = makeup.getNextValue();
        const float m = mix.getNextValue();

        const float target = level > 1.0e-9f ? dyn::compressDb (dyn::toDb (level), t, ra, k) : 0.0f;
        env = target + (target > env ? attack : release) * (env - target);
        if (env < 1.0e-5f)
            env = 0.0f;
        grMax = juce::jmax (grMax, env);

        const float g = dyn::fromDb (mk - env);
        const auto apply = [g, m] (float in)
        {
            const float wet = in * g;
            return m >= 1.0f ? wet : (m <= 0.0f ? in : in + m * (wet - in));
        };

        l[i] = apply (l[i]);
        float o = std::abs (l[i]);
        if (r != nullptr)
        {
            r[i] = apply (r[i]);
            o = juce::jmax (o, std::abs (r[i]));
        }
        outMax = juce::jmax (outMax, o);
    }

    dyn::Meter::raise (meter.input, inMax);
    dyn::Meter::raise (meter.output, outMax);
    dyn::Meter::raise (meter.reduction, grMax);
}
