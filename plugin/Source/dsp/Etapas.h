#pragma once

#include <juce_dsp/juce_dsp.h>
#include <atomic>

namespace simulador
{

void sumarAMono (juce::dsp::AudioBlock<float>& bloque);

class PosicionConductor
{
public:
    static constexpr float retardoMaximoMs = 10.0f;

    void prepare (const juce::dsp::ProcessSpec& spec);
    void reset();
    void configurar (bool ladoCercanoIzquierdo, float retardoMs, float atenuacionDb);
    void process (juce::dsp::AudioBlock<float>& bloque);

private:
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> retardo;
    double sampleRate = 48000.0;
    std::atomic<bool> izquierdoCercano { true };
    std::atomic<float> retardoActualMs { 0.0f };
    std::atomic<float> atenuacionActualDb { 0.0f };
};

class IgualadorVolumen
{
public:
    static constexpr float maximoDb = 12.0f;

    void prepare (const juce::dsp::ProcessSpec& spec);
    void reset();
    void setActivo (bool activo) { estaActivo.store (activo); }
    void process (const juce::dsp::AudioBlock<const float>& referencia, juce::dsp::AudioBlock<float>& bloque);

private:
    std::atomic<bool> estaActivo { true };
    double coefEnergia = 0.0;
    double energiaReferencia = 0.0;
    double energiaSalida = 0.0;
    double gananciaActual = 1.0;
};
}
