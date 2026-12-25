#include <juce_dsp/juce_dsp.h>
#include "nucleo/Texto.h"
#include "nucleo/DisenoFiltro.h"

using simulador::Curva;

namespace
{
    double magnitudDbEn (const juce::AudioBuffer<float>& ir, double sampleRate, double hz)
    {
        constexpr int orden = 15;
        constexpr int n = 1 << orden;
        juce::dsp::FFT fft (orden);
        std::vector<juce::dsp::Complex<float>> entrada ((size_t) n), salida ((size_t) n);
        for (int i = 0; i < ir.getNumSamples() && i < n; ++i)
            entrada[(size_t) i] = { ir.getSample (0, i), 0.0f };
        fft.perform (entrada.data(), salida.data(), false);
        const auto bin = (size_t) std::lround (hz * n / sampleRate);
        return 20.0 * std::log10 (std::abs (salida[bin]) + 1e-12);
    }

    double energia (const juce::AudioBuffer<float>& ir, int desde, int hasta)
    {
        double e = 0.0;
        for (int i = desde; i < hasta; ++i)
            e += (double) ir.getSample (0, i) * ir.getSample (0, i);
        return e;
    }
}

class PruebasDisenoFiltro : public juce::UnitTest
{
public:
    PruebasDisenoFiltro() : juce::UnitTest ("DisenoFiltro", "nucleo") {}

    void runTest() override
    {
        beginTest ("Entrega un canal con la longitud pedida"_t);
        {
            auto ir = simulador::disenarFaseMinima (Curva ({ { 100.0, 0.0 }, { 1000.0, 0.0 } }), 48000.0, 4096);
            expectEquals (ir.getNumChannels(), 1);
            expectEquals (ir.getNumSamples(), 4096);
        }

        beginTest ("Una curva plana de 0 dB da un impulso unitario (el audio pasa intacto)"_t);
        {
            auto ir = simulador::disenarFaseMinima (Curva ({ { 20.0, 0.0 }, { 20000.0, 0.0 } }), 48000.0, 4096);
            expectWithinAbsoluteError (ir.getSample (0, 0), 1.0f, 1e-3f);
            expect (energia (ir, 1, ir.getNumSamples()) < 1e-6);
        }

        beginTest ("Una curva plana de +6.02 dB duplica la amplitud"_t);
        {
            auto ir = simulador::disenarFaseMinima (Curva ({ { 20.0, 6.0206 }, { 20000.0, 6.0206 } }), 48000.0, 4096);
            expectWithinAbsoluteError (ir.getSample (0, 0), 2.0f, 2e-3f);
        }

        const Curva telefonoDeJuguete ({ { 50.0, -20.0 }, { 200.0, -10.0 }, { 1000.0, 0.0 },
                                         { 4000.0, 6.0 }, { 10000.0, 0.0 }, { 16000.0, -10.0 } });

        for (double fs : { 44100.0, 48000.0 })
        {
            beginTest ("La magnitud del filtro sigue la curva a " + juce::String (fs) + " Hz"_t);
            auto ir = simulador::disenarFaseMinima (telefonoDeJuguete, fs, 4096);
            for (double hz : { 150.0, 500.0, 1000.0, 3000.0, 8000.0, 12000.0 })
                expectWithinAbsoluteError (magnitudDbEn (ir, fs, hz), telefonoDeJuguete.dbEn (hz), 0.5,
                                           "a " + juce::String (hz) + " Hz");
        }

        beginTest ("Es de fase mínima: la energía se concentra al inicio"_t);
        {
            auto ir = simulador::disenarFaseMinima (telefonoDeJuguete, 48000.0, 4096);
            const double total = energia (ir, 0, ir.getNumSamples());
            expect (energia (ir, 0, ir.getNumSamples() / 10) > 0.95 * total);
        }
    }
};

static PruebasDisenoFiltro pruebasDisenoFiltro;
