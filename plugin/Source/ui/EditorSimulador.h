#pragma once

#include <array>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

class SimuladorAudioProcessor;

class EditorSimulador : public juce::AudioProcessorEditor,
                        private juce::Timer,
                        private juce::ChangeListener
{
public:
    explicit EditorSimulador (SimuladorAudioProcessor&);
    ~EditorSimulador() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void elegirCategoria (size_t indice);
    void llenarSelectores();
    void llenarVariantes();
    void actualizarInfo();
    void actualizarEstado();
    void abrirArchivo();
    void importarArchivo (const juce::File&);
    void mostrarResultado (const juce::Result&);
    void dibujarCurva (juce::Graphics&);

    SimuladorAudioProcessor& procesador;

    std::unique_ptr<juce::LookAndFeel_V4> estilo;
    std::array<juce::TextButton, 4> pestanas;
    std::array<juce::String, 4> ultimosPerfiles, ultimasVariantes;
    juce::Label estado;
    juce::ComboBox selectorDispositivo, selectorVariante, selectorEscucha;
    juce::StringArray idsDispositivo, idsEscucha, idsVariante;

    juce::ToggleButton botonActivo, botonIgualar, botonPosicion, botonRuido;
    juce::Slider nivelRuido;
    juce::TextButton botonActualizar, botonImportar, botonCarpeta;
    std::unique_ptr<juce::FileChooser> selectorArchivo;
    juce::TooltipWindow ayuda { this, 600 };

    using AdjuntoBoton = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using AdjuntoSlider = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<AdjuntoBoton> adjActivo, adjIgualar, adjPosicion, adjRuido;
    std::unique_ptr<AdjuntoSlider> adjNivelRuido;

    bool activoDibujado = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EditorSimulador)
};
