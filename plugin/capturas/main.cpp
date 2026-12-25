#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>
#include "PluginProcessor.h"

namespace
{
    void fijar (SimuladorAudioProcessor& p, const char* id, float valorReal)
    {
        auto* param = p.parametros.getParameter (id);
        param->setValueNotifyingHost (param->convertTo0to1 (valorReal));
    }

    template <typename Preparar>
    void capturar (const juce::File& carpeta, const juce::String& nombre, Preparar&& preparar)
    {
        SimuladorAudioProcessor procesador (carpeta.getChildFile ("prueba-vacia"));
        procesador.prepareToPlay (48000.0, 512);
        preparar (procesador);

        std::unique_ptr<juce::AudioProcessorEditor> editor (procesador.createEditorAndMakeActive());
        const auto imagen = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.25f);

        auto archivo = carpeta.getChildFile (nombre);
        archivo.deleteFile();
        juce::FileOutputStream salida (archivo);
        juce::PNGImageFormat().writeImageToStream (imagen, salida);
        std::cout << "ok " << archivo.getFullPathName() << std::endl;
    }
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File carpeta (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    carpeta.createDirectory();

    capturar (carpeta, "closer.png", [] (SimuladorAudioProcessor& p) { fijar (p, "ruidoNivel", -6); });
    capturar (carpeta, "celular.png", [] (SimuladorAudioProcessor& p)
    {
        p.seleccionarDispositivo ("movil-estereo");
        p.seleccionarVariante ("brillante");
        p.seleccionarEscucha ("estudio-cerrado");
    });
    capturar (carpeta, "directo.png", [] (SimuladorAudioProcessor& p)
    {
        fijar (p, "activo", 0.0f);
    });
    return 0;
}
