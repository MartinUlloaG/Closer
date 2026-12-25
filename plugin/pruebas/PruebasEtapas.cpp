#include <juce_dsp/juce_dsp.h>
#include "nucleo/Texto.h"
#include "dsp/Etapas.h"

namespace
{
    constexpr double fs = 48000.0;

    juce::dsp::ProcessSpec spec (int bloque) { return { fs, (juce::uint32) bloque, 2 }; }

    template <typename Funcion>
    void enTrozos (juce::AudioBuffer<float>& buffer, int bloque, Funcion&& f)
    {
        for (int inicio = 0; inicio < buffer.getNumSamples(); inicio += bloque)
        {
            const int n = std::min (bloque, buffer.getNumSamples() - inicio);
            juce::dsp::AudioBlock<float> b (buffer);
            auto trozo = b.getSubBlock ((size_t) inicio, (size_t) n);
            f (trozo, inicio, n);
        }
    }

    double rms (const juce::AudioBuffer<float>& b, int canal, int desde, int hasta)
    {
        double suma = 0.0;
        for (int i = desde; i < hasta; ++i)
            suma += (double) b.getSample (canal, i) * b.getSample (canal, i);
        return std::sqrt (suma / (hasta - desde));
    }

    double db (double x) { return 20.0 * std::log10 (x); }

    juce::AudioBuffer<float> seno (int muestras, float amplitud, double hz = 1000.0)
    {
        juce::AudioBuffer<float> b (2, muestras);
        for (int i = 0; i < muestras; ++i)
        {
            const float v = amplitud * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / fs);
            b.setSample (0, i, v);
            b.setSample (1, i, v);
        }
        return b;
    }

    bool iguales (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, float tolerancia)
    {
        for (int c = 0; c < a.getNumChannels(); ++c)
            for (int i = 0; i < a.getNumSamples(); ++i)
                if (std::abs (a.getSample (c, i) - b.getSample (c, i)) > tolerancia)
                    return false;
        return true;
    }
}

class PruebasEtapas : public juce::UnitTest
{
public:
    PruebasEtapas() : juce::UnitTest ("Etapas", "dsp") {}

    void runTest() override
    {
        beginTest ("Mono: lo que está en contrafase se cancela"_t);
        {
            juce::AudioBuffer<float> b (2, 4);
            for (int i = 0; i < 4; ++i) { b.setSample (0, i, 0.5f); b.setSample (1, i, -0.5f); }
            juce::dsp::AudioBlock<float> bloque (b);
            simulador::sumarAMono (bloque);
            expectWithinAbsoluteError (b.getSample (0, 2), 0.0f, 1e-7f);
            expectWithinAbsoluteError (b.getSample (1, 2), 0.0f, 1e-7f);
        }

        beginTest ("Mono: un sonido solo a la izquierda queda a la mitad en ambos lados"_t);
        {
            juce::AudioBuffer<float> b (2, 1);
            b.setSample (0, 0, 1.0f);
            b.setSample (1, 0, 0.0f);
            juce::dsp::AudioBlock<float> bloque (b);
            simulador::sumarAMono (bloque);
            expectWithinAbsoluteError (b.getSample (0, 0), 0.5f, 1e-7f);
            expectWithinAbsoluteError (b.getSample (1, 0), 0.5f, 1e-7f);
        }

        beginTest ("Conductor a la izquierda: el canal derecho llega después y más bajo"_t);
        {
            simulador::PosicionConductor pos;
            pos.prepare (spec (512));
            pos.configurar (true, 1.0f, 1.6f);

            juce::AudioBuffer<float> b (2, 512);
            b.clear();
            b.setSample (0, 0, 1.0f);
            b.setSample (1, 0, 1.0f);
            juce::dsp::AudioBlock<float> bloque (b);
            pos.process (bloque);

            expectWithinAbsoluteError (b.getSample (0, 0), 1.0f, 1e-6f);
            expectWithinAbsoluteError (b.getSample (1, 0), 0.0f, 1e-6f);
            expectWithinAbsoluteError (b.getSample (1, 48), juce::Decibels::decibelsToGain (-1.6f), 1e-3f);
        }

        beginTest ("Conductor a la derecha: se retrasa el canal izquierdo"_t);
        {
            simulador::PosicionConductor pos;
            pos.prepare (spec (512));
            pos.configurar (false, 1.0f, 0.0f);

            juce::AudioBuffer<float> b (2, 512);
            b.clear();
            b.setSample (0, 0, 1.0f);
            b.setSample (1, 0, 1.0f);
            juce::dsp::AudioBlock<float> bloque (b);
            pos.process (bloque);

            expectWithinAbsoluteError (b.getSample (1, 0), 1.0f, 1e-6f);
            expectWithinAbsoluteError (b.getSample (0, 48), 1.0f, 1e-3f);
        }

        beginTest ("Posición del conductor: el resultado no depende del buffer size"_t);
        {
            auto procesar = [] (int bloqueMax)
            {
                simulador::PosicionConductor pos;
                pos.prepare (spec (bloqueMax));
                pos.configurar (true, 1.26f, 1.6f);
                auto b = seno (4800, 0.5f, 440.0);
                enTrozos (b, bloqueMax, [&] (auto& trozo, int, int) { pos.process (trozo); });
                return b;
            };
            expect (iguales (procesar (7), procesar (512), 1e-6f));
        }

        auto igualar = [] (const juce::AudioBuffer<float>& referencia, juce::AudioBuffer<float> procesado,
                           int bloqueMax, bool activo)
        {
            simulador::IgualadorVolumen ig;
            ig.prepare (spec (bloqueMax));
            ig.setActivo (activo);
            enTrozos (procesado, bloqueMax, [&] (auto& trozo, int inicio, int n)
            {
                juce::dsp::AudioBlock<const float> ref (referencia);
                auto refTrozo = ref.getSubBlock ((size_t) inicio, (size_t) n);
                ig.process (refTrozo, trozo);
            });
            return procesado;
        };

        const int tresSegundos = (int) fs * 3;
        const int ultimoMedioSegundo = tresSegundos - (int) fs / 2;

        beginTest ("Igualador: una señal 6 dB más baja vuelve al nivel de la original"_t);
        {
            auto referencia = seno (tresSegundos, 0.5f);
            auto salida = igualar (referencia, seno (tresSegundos, 0.25f), 512, true);
            expectWithinAbsoluteError (db (rms (salida, 0, ultimoMedioSegundo, tresSegundos)),
                                       db (rms (referencia, 0, ultimoMedioSegundo, tresSegundos)), 0.5);
        }

        beginTest ("Igualador: no sube más de 12 dB"_t);
        {
            auto referencia = seno (tresSegundos, 0.5f);
            auto salida = igualar (referencia, seno (tresSegundos, 0.5f * 0.0316f), 512, true);
            expectWithinAbsoluteError (db (rms (salida, 0, ultimoMedioSegundo, tresSegundos)),
                                       db (rms (referencia, 0, ultimoMedioSegundo, tresSegundos)) - 18.0, 0.5);
        }

        beginTest ("Igualador desactivado: no cambia nada"_t);
        {
            auto referencia = seno (4800, 0.5f);
            auto procesado = seno (4800, 0.25f);
            expect (iguales (igualar (referencia, procesado, 512, false), procesado, 0.0f));
        }

        beginTest ("Igualador: con silencio no produce valores inválidos"_t);
        {
            juce::AudioBuffer<float> silencio (2, 4800);
            silencio.clear();
            auto salida = igualar (silencio, silencio, 512, true);
            bool finitos = true;
            for (int i = 0; i < salida.getNumSamples(); ++i)
                finitos = finitos && std::isfinite (salida.getSample (0, i)) && salida.getSample (0, i) == 0.0f;
            expect (finitos);
        }

        beginTest ("Igualador: el resultado no depende del buffer size"_t);
        {
            auto referencia = seno (24000, 0.5f);
            auto procesado = seno (24000, 0.2f, 200.0);
            expect (iguales (igualar (referencia, procesado, 32, true), igualar (referencia, procesado, 480, true), 1e-6f));
        }
    }
};

static PruebasEtapas pruebasEtapas;
