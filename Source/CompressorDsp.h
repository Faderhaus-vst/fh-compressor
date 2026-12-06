#pragma once

#include "DynCore.h"

/**
    DSP von FH Compressor: klassischer Kompressor, ohne Latenz, Kanäle gekoppelt.

    Pro Sample:
      1. Pegel   = Mode Peak: lauteste Kanal-Spitze, davon das Maximum der letzten 10 ms (liegt bei Tönen ab 50 Hz
                   genau auf der Spitze - die Regelung "flattert" nicht im Takt der Welle)
                   Mode RMS:  Effektivwert der lautesten Kanal-Spitze über 20 ms (Sinus: 3 dB unter der Spitze,
                   reagiert auf Lautheit statt auf einzelne Spitzen)
      2. Soll    = Kennlinie mit weichem Knie (Threshold, Ratio, Knee), Absenkung in dB
      3. Absenkung geglättet: steigt mit Attack, fällt mit Release (63 % des Weges nach der Zeit;
         beim Loslassen kommt das 10-ms-Fenster davor)
      4. Ausgang = Eingang * 10^((Makeup - Absenkung) / 20), mit Mix gegen das trockene Signal

    Threshold, Ratio, Knee, Makeup und Mix werden über 50 ms geglättet.
    Unter dem Knie, Makeup 0 und Mix 100 %: Ausgang bitgenau der Eingang.
*/
class CompressorDsp
{
public:
    enum class Mode { peak = 0, rms = 1 };

    struct Settings
    {
        Mode mode = Mode::peak;
        float thresholdDb = -18.0f;
        float ratio = 4.0f;
        float attackMs = 10.0f;
        float releaseMs = 120.0f;
        float kneeDb = 6.0f;
        float makeupDb = 0.0f;
        float mix = 1.0f;
    };

    static constexpr double windowMs = 10.0;
    static constexpr double rmsMs = 20.0;

    static float reductionDb (float levelDb, const Settings& s) noexcept
    {
        return dyn::compressDb (levelDb, s.thresholdDb, s.ratio, s.kneeDb);
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();
    void process (juce::AudioBuffer<float>&, const Settings&);

    float getReductionDb() const noexcept { return env; }   // für Tests
    dyn::Meter meter;

private:
    double sampleRate = 44100.0;
    bool first = true;
    dyn::SlidingMax detector;
    float env = 0.0f, meanSquare = 0.0f, rmsCoef = 0.0f;
    juce::SmoothedValue<float> threshold, ratio, knee, makeup, mix;
};
