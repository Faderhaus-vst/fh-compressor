// Messprogramm für FH Compressor - läuft im Release-CI, Release nur wenn alles grün ist.
#include "CompressorDsp.h"
#include "PbTest.h"
#include <memory>

using namespace pbtest;

namespace
{
    std::unique_ptr<CompressorDsp> make (double sr)
    {
        auto d = std::make_unique<CompressorDsp>();
        d->prepare (sr, 512, 2);
        return d;
    }

    Buffer stepTone (double sr, float loDb, float hiDb, double switchAt, double backAt, double seconds)
    {
        auto b = sine (1000.0, seconds, sr, 1.0f);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr;
            const float g = juce::Decibels::decibelsToGain ((t >= switchAt && t < backAt) ? hiDb : loDb);
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, b.getSample (ch, i) * g);
        }
        return b;
    }

    /** Absenkung je Sample (Blöcke von 32 Samples, Wert am Blockende) - Zeitauflösung 32 Samples. */
    std::vector<float> reductionTrace (CompressorDsp& d, Buffer& x, const CompressorDsp::Settings& s, int hop)
    {
        std::vector<float> out;
        Buffer block (2, hop);
        for (int start = 0; start + hop <= x.getNumSamples(); start += hop)
        {
            for (int ch = 0; ch < 2; ++ch)
                block.copyFrom (ch, 0, x, ch, start, hop);
            d.process (block, s);
            out.push_back (d.getReductionDb());
        }
        return out;
    }

    int stepsToReach (const std::vector<float>& v, int from, float a, float b, float fraction)
    {
        const float target = a + fraction * (b - a);
        for (int k = from; k < (int) v.size(); ++k)
            if ((b > a && v[(size_t) k] >= target) || (b < a && v[(size_t) k] <= target))
                return k - from;
        return -1;
    }
}

int main()
{
    Report r ("FH Compressor");

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        const juce::String at = " @ " + juce::String ((int) sr / 1000) + " kHz";

        // Kennlinie: Threshold -24, Ratio 4, Knee 6 - Ausgang = Eingang - Kennlinie (Spitze)
        {
            CompressorDsp::Settings s;
            s.thresholdDb = -24.0f;
            s.ratio = 4.0f;
            s.kneeDb = 6.0f;
            float worst = 0.0f;
            juce::String detail;
            for (float inDb : { -40.0f, -27.0f, -24.0f, -21.0f, -12.0f, -6.0f, 0.0f })
            {
                auto d = make (sr);
                auto x = sine (1000.0, 1.0, sr, juce::Decibels::decibelsToGain (inDb));
                d->process (x, s);
                const float expected = inDb - CompressorDsp::reductionDb (inDb, s);
                const float got = peakDb (x, (int) (0.6 * sr), (int) (0.3 * sr));
                worst = juce::jmax (worst, std::abs (got - expected));
                detail << fmt (inDb, 0) << "->" << fmt (got, 1) << " ";
            }
            r.check (worst < 0.1f, "Kennlinie 4:1, Knie 6 dB: Abweichung max. " + fmt (worst, 3) + " dB" + at
                                       + (sr == 48000.0 ? " (" + detail.trim() + ")" : juce::String()));
        }

        // Attack 10 ms / Release 120 ms (+10 ms Fenster): 63 % des Weges
        {
            auto d = make (sr);
            CompressorDsp::Settings s;
            s.thresholdDb = -30.0f;
            s.ratio = 20.0f;
            s.kneeDb = 0.0f;
            s.attackMs = 10.0f;
            s.releaseMs = 120.0f;
            const int hop = 8;
            auto x = stepTone (sr, -40.0f, -6.0f, 0.5, 1.5, 3.0);
            const auto gr = reductionTrace (*d, x, s, hop);
            const int on = (int) (0.5 * sr) / hop, off = (int) (1.5 * sr) / hop;
            const float hi = gr[(size_t) off - 1];
            const double attackMs = stepsToReach (gr, on, 0.0f, hi, 0.632f) * hop * 1000.0 / sr;
            const double releaseMs = stepsToReach (gr, off, hi, 0.0f, 0.632f) * hop * 1000.0 / sr;
            r.check (near (hi, 0.95f * 24.0f, 0.05f), "Absenkung -6 dB bei Threshold -30, 20:1: " + fmt (hi, 2) + " dB (soll 22,8)" + at);
            r.check (std::abs (attackMs - 10.0) < 0.5, "Attack 10 ms gemessen " + fmt ((float) attackMs, 2) + " ms" + at);
            r.check (std::abs (releaseMs - 130.0) < 1.0, "Release 120 ms (+10 ms Fenster) gemessen " + fmt ((float) releaseMs, 1) + " ms" + at);
        }
    }

    constexpr double sr = 48000.0;

    // Unter dem Knie, Makeup 0: bitgenau, Latenz 0
    {
        auto d = make (sr);
        CompressorDsp::Settings s;
        s.thresholdDb = -6.0f;
        auto x = sine (440.0, 0.5, sr, 0.25f);   // -12 dBFS, Knie endet bei -9
        const auto original = x;
        d->process (x, s);
        float diff = 0.0f;
        for (int i = 0; i < x.getNumSamples(); ++i)
            diff = juce::jmax (diff, std::abs (x.getSample (0, i) - original.getSample (0, i)));
        r.check (diff == 0.0f, "unter der Schwelle: bitgenau, Latenz 0");
    }

    // Makeup +6 dB und Mix 50 %
    {
        auto d = make (sr);
        CompressorDsp::Settings s;
        s.thresholdDb = -60.0f;
        s.ratio = 20.0f;
        s.kneeDb = 0.0f;
        s.makeupDb = 6.0f;
        s.mix = 0.5f;
        auto x = sine (1000.0, 1.0, sr, 0.5f);
        d->process (x, s);
        const float wet = juce::Decibels::decibelsToGain (6.0f - CompressorDsp::reductionDb (-6.02f, s));
        const float expected = 0.5f * (0.5f + 0.5f * wet);
        const float got = peak (x, 30000, 12000);
        r.check (near (got, expected, 0.003f), "Mix 50 % mit Makeup: Spitze " + fmt (got, 4) + " (soll " + fmt (expected, 4) + ")");
    }

    // Threshold drehen während ein Ton läuft: kein Sprung
    {
        auto d = make (sr);
        auto x = sine (200.0, 2.0, sr, 0.5f);
        const int half = x.getNumSamples() / 2;
        juce::AudioBuffer<float> a (x.getArrayOfWritePointers(), 2, 0, half), b (x.getArrayOfWritePointers(), 2, half, half);
        CompressorDsp::Settings s;
        s.thresholdDb = 0.0f;
        s.attackMs = 0.1f;
        d->process (a, s);
        s.thresholdDb = -40.0f;
        s.ratio = 20.0f;
        d->process (b, s);
        r.check (maxStep (x) < 0.03f, "Threshold 0 -> -40 dB: kein Sprung (größter Schritt " + fmt (maxStep (x), 4) + ")");
    }

    // Mode RMS: Kennlinie auf dem Effektivwert (Sinus 3 dB unter der Spitze)
    {
        CompressorDsp::Settings s;
        s.mode = CompressorDsp::Mode::rms;
        s.thresholdDb = -24.0f;
        s.ratio = 4.0f;
        s.kneeDb = 6.0f;
        float worst = 0.0f;
        juce::String detail;
        for (float inDb : { -30.0f, -21.0f, -12.0f, -6.0f, 0.0f })
        {
            auto d = make (sr);
            auto x = sine (1000.0, 1.0, sr, juce::Decibels::decibelsToGain (inDb));
            d->process (x, s);
            const float expected = inDb - CompressorDsp::reductionDb (inDb - 3.0103f, s);
            const float got = peakDb (x, (int) (0.6 * sr), (int) (0.3 * sr));
            worst = juce::jmax (worst, std::abs (got - expected));
            detail << fmt (inDb, 0) << "->" << fmt (got, 1) << " ";
        }
        r.check (worst < 0.1f, "Mode RMS, Kennlinie 4:1 auf dem Effektivwert: Abweichung max. " + fmt (worst, 3) + " dB (" + detail.trim() + ")");
    }

    // Mode RMS reagiert kaum auf kurze Spitzen, Peak voll
    {
        float gr[2] {};
        for (int k = 0; k < 2; ++k)
        {
            auto d = make (sr);
            CompressorDsp::Settings s;
            s.mode = k == 0 ? CompressorDsp::Mode::peak : CompressorDsp::Mode::rms;
            s.thresholdDb = -30.0f;
            s.ratio = 20.0f;
            s.kneeDb = 0.0f;
            s.attackMs = 0.1f;
            auto x = sine (1000.0, 0.5, sr, juce::Decibels::decibelsToGain (-40.0f));
            for (int i = 12000; i < 12000 + 96; ++i)   // 2 ms Spitze bei -6 dB
                for (int ch = 0; ch < 2; ++ch)
                    x.setSample (ch, i, x.getSample (ch, i) * juce::Decibels::decibelsToGain (34.0f));
            juce::AudioBuffer<float> a (x.getArrayOfWritePointers(), 2, 0, 12096);
            d->process (a, s);
            gr[k] = d->getReductionDb();
        }
        r.check (gr[0] > 20.0f && gr[1] < 0.5f * gr[0],
                 "2-ms-Spitze: Peak senkt " + fmt (gr[0], 1) + " dB ab, RMS nur " + fmt (gr[1], 1) + " dB");
    }

    // Mono, keine ungültigen Werte, Stille bleibt still
    {
        auto d = make (sr);
        CompressorDsp::Settings s;
        auto m = sine (1000.0, 1.0, sr, 0.5f, 1);
        d->process (m, s);
        r.check (allFinite (m) && peak (m, 30000, 12000) > 0.1f, "Mono: läuft");

        auto d2 = make (sr);
        s.thresholdDb = -60.0f;
        s.ratio = 20.0f;
        s.attackMs = 0.1f;
        s.releaseMs = 10.0f;
        s.makeupDb = 24.0f;
        auto x = noise (1.0, sr, 1.0f);
        d2->process (x, s);
        r.check (allFinite (x), "extreme Einstellung, lautes Rauschen: keine ungültigen Werte");
        auto q = silence (1.0, sr);
        d2->process (q, s);
        r.check (peak (q) == 0.0f, "Stille bleibt still");
    }

    return r.finish();
}
