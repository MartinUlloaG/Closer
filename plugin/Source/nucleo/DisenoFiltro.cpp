#include "DisenoFiltro.h"

#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <complex>
#include <vector>

namespace simulador
{

juce::AudioBuffer<float> disenarFaseMinima (const Curva& curva, double sampleRate, int longitud)
{
    jassert (sampleRate > 0.0 && longitud > 0);

    int orden = 14;
    while ((1 << orden) < 4 * longitud)
        ++orden;
    const int n = 1 << orden;
    const int mitad = n / 2;

    juce::dsp::FFT fft (orden);
    using Complejo = juce::dsp::Complex<float>;
    std::vector<Complejo> a ((size_t) n), b ((size_t) n);

    constexpr double dbANeper = 0.11512925464970229;
    for (int k = 0; k <= mitad; ++k)
    {
        const double hz = std::max (k * sampleRate / n, 1.0);
        a[(size_t) k] = { (float) (curva.dbEn (hz) * dbANeper), 0.0f };
    }
    for (int k = mitad + 1; k < n; ++k)
        a[(size_t) k] = a[(size_t) (n - k)];

    fft.perform (a.data(), b.data(), true);

    for (int i = 1; i < mitad; ++i)  b[(size_t) i] *= 2.0f;
    for (int i = mitad + 1; i < n; ++i) b[(size_t) i] = {};
    b[(size_t) 0]     = { b[0].real(), 0.0f };
    b[(size_t) mitad] = { b[(size_t) mitad].real(), 0.0f };

    fft.perform (b.data(), a.data(), false);
    for (auto& z : a)
        z = std::exp (z);

    fft.perform (a.data(), b.data(), true);

    juce::AudioBuffer<float> ir (1, longitud);
    const int largoDesvanecido = std::max (1, longitud / 10);
    for (int i = 0; i < longitud; ++i)
    {
        float muestra = b[(size_t) i].real();
        const int desdeElFinal = longitud - 1 - i;
        if (desdeElFinal < largoDesvanecido)
            muestra *= 0.5f * (1.0f - std::cos (juce::MathConstants<float>::pi * (float) desdeElFinal / (float) largoDesvanecido));
        ir.setSample (0, i, muestra);
    }
    return ir;
}
}
