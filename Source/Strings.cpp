// FH Compressor: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: FH Kit\I18N.md.
// Preset-Namen: Schlüssel = bisheriger deutscher Name (steht so in gespeicherten Projekten), nie ändern.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter (Host und Editor)
        { "param.threshold", "Threshold", "Threshold" },
        { "param.ratio",     "Ratio",     "Ratio" },
        { "param.attack",    "Attack",    "Attack" },
        { "param.release",   "Release",   "Release" },
        { "param.knee",      "Knee",      "Knee" },
        { "param.makeup",    "Makeup",    "Makeup" },
        { "param.mix",       "Mix",       "Mix" },
        { "param.mode",      "Mode",      "Mode" },

        // Anzeige
        { "tip.history", "History: input (area), output (line), gain reduction (from the top). Drag the threshold line.",
                         "Verlauf: Eingang (Fläche), Ausgang (Linie), Absenkung (von oben) - Threshold-Linie zum Ziehen" },

        // Werks-Presets (Schlüssel = bisheriger deutscher Name)
        { "Kick mit Punch",         "Punchy Kick",        "Kick mit Punch" },
        { "Snare knallt",           "Snappy Snare",       "Snare knallt" },
        { "Drumbus zusammenhalten", "Drum Bus Glue",      "Drumbus zusammenhalten" },
        { "Parallel zerquetscht",   "Parallel Smash",     "Parallel zerquetscht" },
        { "Bass gleichmäßig",       "Even Bass",          "Bass gleichmäßig" },
        { "Bass mit Biss",          "Bass with Bite",     "Bass mit Biss" },
        { "Gesang sanft",           "Gentle Vocals",      "Gesang sanft" },
        { "Gesang nach vorn",       "Vocals Upfront",     "Gesang nach vorn" },
        { "Mixbus kleben",          "Mix Bus Glue",       "Mixbus kleben" },
        { "Master sanft",           "Gentle Master",      "Master sanft" },
        { "Pumpen",                 "Pumping",            "Pumpen" },
        { "Sustain aufblasen",      "Huge Sustain",       "Sustain aufblasen" },
    };
    return table;
}
