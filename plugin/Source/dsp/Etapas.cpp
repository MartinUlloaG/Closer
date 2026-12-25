#include "Etapas.h"

#include <cmath>

namespace simulador
{

void sumarAMono (juce::dsp::AudioBlock<float>& bloque)
{
    if (bloque.getNumChannels() < 2)
        return;

    auto* izq = bloque.getChannelPointer (0);
    auto* der = bloque.getChannelPointer (1);
    for (size_t i = 0; i < bloque.getNumSamples(); ++i)
    {
        const float mono = 0.5f * (izq[i] + der[i]);
        izq[i] = mono;
        der[i] = mono;
    }
}

void PosicionConductor::prepare (const juce::dsp::ProcessSpec& spec)
{
    sampleRate = spec.sampleRate;
    retardo.setMaximumDelayInSamples ((int) std::ceil (retardoMaximoMs * 0.001 * sampleRate) + 4);
    retardo.prepare ({ spec.sampleRate, spec.maximumBlockSize, 1 });
    reset();
}

void PosicionConductor::reset()
{
    retardo.reset();
}

void PosicionConductor::configurar (bool ladoCercanoIzquierdo, float retardoMs, float atenuacionDb)
{
    izquierdoCercano.store (ladoCercanoIzquierdo);
    retardoActualMs.store (juce::jlimit (0.0f, retardoMaximoMs, retardoMs));
    atenuacionActualDb.store (juce::jmax (0.0f, atenuacionDb));
}

void PosicionConductor::process (juce::dsp::AudioBlock<float>& bloque)
{
    if (bloque.getNumChannels() < 2)
        return;

    retardo.setDelay ((float) (retardoActualMs.load() * 0.001 * sampleRate));
    const float ganancia = juce::Decibels::decibelsToGain (-atenuacionActualDb.load());

    auto* lejano = bloque.getChannelPointer (izquierdoCercano.load() ? 1 : 0);
    for (size_t i = 0; i < bloque.getNumSamples(); ++i)
    {
        retardo.pushSample (0, lejano[i]);
        lejano[i] = ganancia * retardo.popSample (0);
    }
}

void IgualadorVolumen::prepare (const juce::dsp::ProcessSpec& spec)
{
    constexpr double constanteTiempoSeg = 0.3;
    coefEnergia = 1.0 - std::exp (-1.0 / (constanteTiempoSeg * spec.sampleRate));
    reset();
}

void IgualadorVolumen::reset()
{
    energiaReferencia = 0.0;
    energiaSalida = 0.0;
    gananciaActual = 1.0;
}

void IgualadorVolumen::process (const juce::dsp::AudioBlock<const float>& referencia, juce::dsp::AudioBlock<float>& bloque)
{
    if (! estaActivo.load())
        return;

    const size_t canalesRef = referencia.getNumChannels();
    const size_t canales = bloque.getNumChannels();
    if (canalesRef == 0 || canales == 0)
        return;

    static const double gananciaMaxima = juce::Decibels::decibelsToGain ((double) maximoDb);
    static const double gananciaMinima = 1.0 / gananciaMaxima;

    for (size_t i = 0; i < bloque.getNumSamples(); ++i)
    {
        double cuadradoRef = 0.0, cuadradoSal = 0.0;
        for (size_t c = 0; c < canalesRef; ++c)
            cuadradoRef += (double) referencia.getSample ((int) c, (int) i) * referencia.getSample ((int) c, (int) i);
        for (size_t c = 0; c < canales; ++c)
            cuadradoSal += (double) bloque.getSample ((int) c, (int) i) * bloque.getSample ((int) c, (int) i);

        energiaReferencia += coefEnergia * (cuadradoRef / (double) canalesRef - energiaReferencia);
        energiaSalida     += coefEnergia * (cuadradoSal / (double) canales - energiaSalida);

        if (energiaSalida > 1e-12 && energiaReferencia > 1e-12)
            gananciaActual = juce::jlimit (gananciaMinima, gananciaMaxima, std::sqrt (energiaReferencia / energiaSalida));

        for (size_t c = 0; c < canales; ++c)
            bloque.getChannelPointer (c)[i] *= (float) gananciaActual;
    }
}
}
