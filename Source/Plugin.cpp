#include "Kitsmith.h"
#include "KitsmithEditor.h"

// Kitsmith on its own (standalone app and VST3): the same drums Tracksmith builds in.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    ts::BuiltInProcessor::editorFactory() = [] (juce::AudioProcessor& p) -> juce::AudioProcessorEditor*
    {
        if (auto* k = dynamic_cast<ts::KitsmithProcessor*> (&p)) return new ts::KitsmithEditor (*k);
        return nullptr;
    };
    return new ts::KitsmithProcessor();
}
