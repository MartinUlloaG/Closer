#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
#include <cmath>

int main (int argc, char** argv)
{
    if (argc != 2)
        return 1;

    juce::ScopedJuceInitialiser_GUI entorno;
    juce::VST3PluginFormat formato;
    juce::OwnedArray<juce::PluginDescription> lista;
    formato.findAllTypesForFile (lista, juce::String::fromUTF8 (argv[1]));
    if (lista.size() != 1 || lista[0]->name != "Closer" || lista[0]->isInstrument)
    {
        std::cerr << "No se pudo identificar el efecto Closer" << std::endl;
        return 2;
    }

    juce::String error;
    auto vst = formato.createInstanceFromDescription (*lista[0], 48000., 256, error);
    if (vst == nullptr)
    {
        std::cerr << error << std::endl;
        return 3;
    }

    vst->setPlayConfigDetails (2, 2, 48000., 256);
    vst->prepareToPlay (48000., 256);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> bloque (2, 256);
    bool haySalida = false;
    for (int i = 0; i < 48; ++i)
    {
        bloque.clear();
        if (i == 2)
            bloque.setSample (0, 0, 0.2f);
        vst->processBlock (bloque, midi);
        for (int c = 0; c < 2; ++c)
            for (int j = 0; j < 256; ++j)
            {
                const auto muestra = bloque.getSample (c, j);
                if (! std::isfinite (muestra)) return 4;
                if (i >= 2 && std::abs (muestra) > 0.0001f) haySalida = true;
            }
    }
    juce::MemoryBlock estado;
    vst->getStateInformation (estado);
    if (! haySalida || estado.getSize() == 0 || ! vst->hasEditor())
        return 5;
    vst->setStateInformation (estado.getData(), (int) estado.getSize());
    std::unique_ptr<juce::AudioProcessorEditor> editor (vst->createEditorAndMakeActive());
    if (! editor || editor->getWidth() <= 0 || editor->getHeight() <= 0)
        return 6;
    std::cout << lista[0]->name << " " << lista[0]->version << " VST3 "
              << editor->getWidth() << "x" << editor->getHeight() << std::endl;
    editor.reset();
    vst->releaseResources();
    return 0;
}
