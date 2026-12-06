#include "PbPlugin.h"
#include "CompressorDsp.h"
#include "DynDemo.h"

using namespace juce;

/** FH Compressor: Mode (Peak/RMS), Threshold, Ratio, Attack, Release, Knee, Makeup, Mix - ohne Latenz. */
class CompressorProcessor : public pb::Processor
{
public:
    CompressorProcessor() : pb::Processor (createLayout()) {}

    static pb::Layout createLayout()
    {
        pb::Layout layout;
        layout.add (pb::dbParam ("threshold", "param.threshold", -60.0f, 0.0f, -18.0f));
        layout.add (pb::floatParam ("ratio", "param.ratio", 1.0f, 20.0f, 4.0f, ": 1", 4.0f, 1));
        layout.add (pb::msParam ("attack", "param.attack", 0.1f, 100.0f, 10.0f));
        layout.add (pb::msParam ("release", "param.release", 10.0f, 1000.0f, 120.0f));
        layout.add (pb::dbParam ("knee", "param.knee", 0.0f, 24.0f, 6.0f));
        layout.add (pb::dbParam ("makeup", "param.makeup", 0.0f, 24.0f, 0.0f));
        layout.add (pb::percentParam ("mix", "param.mix", 1.0f));
        layout.add (pb::choiceParam ("mode", "param.mode", { "Peak", "RMS" }, 0));   // 1.1.0: hinten angehängt
        return layout;
    }

    StringArray getEditorParameters() const override { return { "mode", "threshold", "ratio", "attack", "release", "knee", "makeup", "mix" }; }
    Point<int> getEditorSize() const override { return { 820, 340 }; }
    Colour getPluginColour() const override { return Colour (0xffff6b4a); }   // Schema §4: Compressor

    // Werks-Presets: je Kategorie von sanft bis extrem. Nur Abweichungen vom Standard
    // (Threshold -18, Ratio 4, Attack 10, Release 120, Knee 6, Makeup 0, Mix 100 %, Peak).
    std::vector<pb::Preset> getFactoryPresets() const override
    {
        return {
            { "Drums", "Kick mit Punch",        { { "threshold", -20 }, { "ratio", 4 },   { "attack", 25 },  { "release", 80 },  { "knee", 3 },  { "makeup", 3 } } },
            { "Drums", "Snare knallt",          { { "threshold", -18 }, { "ratio", 5 },   { "attack", 8 },   { "release", 60 },  { "knee", 2 },  { "makeup", 3 } } },
            { "Drums", "Drumbus zusammenhalten", { { "threshold", -16 }, { "ratio", 2.5f }, { "attack", 30 }, { "release", 150 }, { "knee", 6 },  { "makeup", 2 }, { "mix", 80 } } },
            { "Drums", "Parallel zerquetscht",  { { "threshold", -36 }, { "ratio", 12 },  { "attack", 1 },   { "release", 80 },  { "knee", 0 },  { "makeup", 12 }, { "mix", 35 } } },

            { "Bass", "Bass gleichmäßig",   { { "threshold", -22 }, { "ratio", 3 },   { "attack", 15 },  { "release", 150 }, { "knee", 9 },  { "makeup", 3 }, { "mode", 1 } } },
            { "Bass", "Bass mit Biss",          { { "threshold", -18 }, { "ratio", 4.5f }, { "attack", 35 }, { "release", 90 },  { "knee", 3 },  { "makeup", 3 } } },

            { "Gesang", "Gesang sanft",         { { "threshold", -20 }, { "ratio", 2.5f }, { "attack", 8 },  { "release", 120 }, { "knee", 9 },  { "makeup", 3 }, { "mode", 1 } } },
            { "Gesang", "Gesang nach vorn",     { { "threshold", -24 }, { "ratio", 5 },   { "attack", 3 },   { "release", 70 },  { "knee", 4 },  { "makeup", 6 } } },

            { "Bus", "Mixbus kleben",           { { "threshold", -12 }, { "ratio", 2 },   { "attack", 30 },  { "release", 200 }, { "knee", 12 }, { "makeup", 1 }, { "mode", 1 } } },
            { "Bus", "Master sanft",            { { "threshold", -8 },  { "ratio", 1.5f }, { "attack", 30 }, { "release", 300 }, { "knee", 12 }, { "makeup", 0.5f }, { "mode", 1 } } },

            { "Kreativ", "Pumpen",              { { "threshold", -30 }, { "ratio", 10 },  { "attack", 0.5f }, { "release", 300 }, { "knee", 0 }, { "makeup", 8 } } },
            { "Kreativ", "Sustain aufblasen",   { { "threshold", -40 }, { "ratio", 20 },  { "attack", 0.1f }, { "release", 500 }, { "knee", 0 }, { "makeup", 15 }, { "mix", 50 } } },
        };
    }

    std::unique_ptr<Component> createDisplay() override
    {
        auto d = std::make_unique<pb::HistoryDisplay> ([this] { return dyn::takeFrame (dsp.meter); });
        d->gainRangeDb = 60.0f;   // GR-Meter auf der Pegelskala (Alu v2, Soll-Bild): 12 dB je Rasterlinie
        d->lineLabels = pb::HistoryDisplay::LineLabels::plain;   // Beschriftung ohne Grund (wie die lokale Kopie)
        d->lines.push_back ({ "param.threshold", [this] { return param ("threshold"); },
                              [this] (float db) { dyn::setParameter (params, "threshold", db); } });
        pb::setTooltipKey (*d, "tip.history");

        if (dyn::demoRequested())
        {
            auto demo = std::make_unique<CompressorDsp>();
            demo->prepare (48000.0, 1600, 2);
            const auto s = settings();
            d->fill (dyn::demoFrames ([&] (AudioBuffer<float>& b) { demo->process (b, s); },
                                      [&] { return dyn::takeFrame (demo->meter); }));
        }
        return d;
    }

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
    }

    void resetDsp() override { dsp.reset(); }

    void processDsp (AudioBuffer<float>& buffer) override { dsp.process (buffer, settings()); }

private:
    CompressorDsp::Settings settings() const
    {
        CompressorDsp::Settings s;
        s.mode = param ("mode") > 0.5f ? CompressorDsp::Mode::rms : CompressorDsp::Mode::peak;
        s.thresholdDb = param ("threshold");
        s.ratio = param ("ratio");
        s.attackMs = param ("attack");
        s.releaseMs = param ("release");
        s.kneeDb = param ("knee");
        s.makeupDb = param ("makeup");
        s.mix = param ("mix");
        return s;
    }

    CompressorDsp dsp;
};

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CompressorProcessor(); }
