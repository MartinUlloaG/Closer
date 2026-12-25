#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/MotorSimulacion.h"
#include "perfiles/Biblioteca.h"
#include "perfiles/Actualizador.h"

class SimuladorAudioProcessor : public juce::AudioProcessor,
                                public juce::ChangeBroadcaster
{
public:
    explicit SimuladorAudioProcessor (juce::File directorio = {});
    ~SimuladorAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Closer"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    const simulador::Biblioteca& biblioteca() const { return bibliotecaPerfiles; }
    juce::Array<juce::File> carpetasPerfiles() const;
    void recargarPerfiles();
    juce::Result importar (const juce::String& contenido);
    juce::File misPerfiles() const { return carpetasPerfiles()[0].getChildFile ("locales"); }
    bool conSeleccion() const { return haySeleccion.load(); }

    juce::String idDispositivo() const;
    juce::String idEscucha() const;
    juce::String idVariante() const;
    void seleccionarDispositivo (const juce::String& id);
    void seleccionarEscucha (const juce::String& id);
    void seleccionarVariante (const juce::String& id);

    void actualizarPerfiles();
    bool estaActualizando() const { return actualizando; }
    juce::String estadoPerfiles() const { return textoEstadoPerfiles; }
    static juce::File carpetaRepositorio();
    static juce::String urlPerfiles();

    juce::AudioProcessorValueTreeState parametros;

private:
    juce::AudioProcessorEditor* createEditor() override;

    static juce::AudioProcessorValueTreeState::ParameterLayout crearParametros();
    void aplicarSeleccion();

    const juce::File directorioPrueba;
    std::atomic<bool> haySeleccion { false };
    simulador::Biblioteca bibliotecaPerfiles;
    simulador::MotorSimulacion motor;

    std::atomic<float>* paramActivo = nullptr;
    std::atomic<float>* paramIgualar = nullptr;
    std::atomic<float>* paramPosicion = nullptr;
    std::atomic<float>* paramRuidoActivo = nullptr;
    std::atomic<float>* paramRuidoNivel = nullptr;

    void terminarActualizacion (const simulador::ResultadoActualizacion& resultado);
    juce::ThreadPool hiloDescargas { 1 };
    bool actualizando = false;
    juce::String textoEstadoPerfiles;

    JUCE_DECLARE_WEAK_REFERENCEABLE (SimuladorAudioProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimuladorAudioProcessor)
};
