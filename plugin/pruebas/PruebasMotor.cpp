#include <juce_dsp/juce_dsp.h>
#include "nucleo/Texto.h"
#include "dsp/MotorSimulacion.h"
#include "perfiles/Biblioteca.h"

using simulador::Curva;
using simulador::MotorSimulacion;
using simulador::Perfil;

namespace
{
    constexpr double fs = 48000.0;

    Perfil perfilPlano (const juce::String& id, double db, bool mono = false)
    {
        Perfil p;
        p.id = id;
        p.nombre = id;
        p.categoria = "audifono";
        p.nivel = "comunitario";
        p.rolOyente = p.rolEscucha = true;
        p.curva = Curva ({ { 20.0, db }, { 20000.0, db } });
        p.mono = mono;
        return p;
    }

    Perfil perfilAuto (bool conRuido)
    {
        Perfil p = perfilPlano ("auto", 0.0);
        p.categoria = "auto";
        simulador::Entorno e;
        e.ladoCercanoIzquierdo = true;
        e.retardoMs = 1.0f;
        e.atenuacionDb = 0.0f;
        if (conRuido)
            e.ruido = Curva ({ { 50.0, 75.0 }, { 200.0, 65.0 }, { 1000.0, 50.0 }, { 8000.0, 35.0 } });
        p.entorno = e;
        return p;
    }

    bool esperarListo (MotorSimulacion& motor, int bloque)
    {
        juce::AudioBuffer<float> silencio (2, bloque);
        for (int intento = 0; intento < 400; ++intento)
        {
            if (motor.listo())
                return true;
            silencio.clear();
            juce::dsp::AudioBlock<float> b (silencio);
            motor.process (b);
            juce::Thread::sleep (5);
        }
        return false;
    }

    juce::AudioBuffer<float> seno (int muestras, float amplitud, bool contrafase = false, double hz = 1000.0)
    {
        juce::AudioBuffer<float> b (2, muestras);
        for (int i = 0; i < muestras; ++i)
        {
            const float v = amplitud * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / fs);
            b.setSample (0, i, v);
            b.setSample (1, i, contrafase ? -v : v);
        }
        return b;
    }

    void procesarEnTrozos (MotorSimulacion& motor, juce::AudioBuffer<float>& buffer, int bloque)
    {
        for (int inicio = 0; inicio < buffer.getNumSamples(); inicio += bloque)
        {
            const int n = std::min (bloque, buffer.getNumSamples() - inicio);
            juce::dsp::AudioBlock<float> b (buffer);
            auto trozo = b.getSubBlock ((size_t) inicio, (size_t) n);
            motor.process (trozo);
        }
    }

    double rmsDb (const juce::AudioBuffer<float>& b, int canal, int desde, int hasta)
    {
        double suma = 0.0;
        for (int i = desde; i < hasta; ++i)
            suma += (double) b.getSample (canal, i) * b.getSample (canal, i);
        return 10.0 * std::log10 (suma / (hasta - desde) + 1e-30);
    }

    std::unique_ptr<MotorSimulacion> motorListo (const Perfil* dispositivo, const Perfil* escucha, int bloque,
                                                 bool igualar = false)
    {
        auto motor = std::make_unique<MotorSimulacion>();
        motor->setIgualarVolumen (igualar);
        motor->configurar (dispositivo, escucha);
        motor->prepare ({ fs, (juce::uint32) bloque, 2 });
        if (! esperarListo (*motor, bloque))
            return nullptr;
        motor->reset();
        return motor;
    }
}

class PruebasMotor : public juce::UnitTest
{
public:
    PruebasMotor() : juce::UnitTest ("MotorSimulacion", "dsp") {}

    void runTest() override
    {
        const int muestras = (int) fs;
        const int desde = muestras / 2;

        beginTest ("Sin dispositivo y con escucha neutra, el audio pasa igual"_t);
        {
            auto motor = motorListo (nullptr, nullptr, 512, true);
            expect (motor != nullptr, "los filtros no se cargaron a tiempo");
            if (motor)
            {
                auto original = seno (muestras, 0.5f);
                auto b = original;
                procesarEnTrozos (*motor, b, 512);
                float maxDif = 0.0f;
                for (int i = 0; i < muestras; ++i)
                    maxDif = std::max (maxDif, std::abs (b.getSample (0, i) - original.getSample (0, i)));
                expect (maxDif < 1e-4f, "diferencia máxima: "_t + juce::String (maxDif));
            }
        }

        beginTest ("Desactivado: no toca el audio"_t);
        {
            auto dispositivo = perfilPlano ("bajo", -12.0);
            auto motor = motorListo (&dispositivo, nullptr, 512);
            expect (motor != nullptr);
            if (motor)
            {
                motor->setActivo (false);
                auto original = seno (4800, 0.5f);
                auto b = original;
                procesarEnTrozos (*motor, b, 512);
                expectWithinAbsoluteError (b.getSample (0, 100), original.getSample (0, 100), 0.0f);
            }
        }

        beginTest ("Aplica la curva del dispositivo menos la de tu escucha"_t);
        {
            auto dispositivo = perfilPlano ("disp", -12.0);
            auto escucha = perfilPlano ("escucha", -6.0);
            auto motor = motorListo (&dispositivo, &escucha, 512);
            expect (motor != nullptr);
            if (motor)
            {
                auto b = seno (muestras, 0.5f);
                procesarEnTrozos (*motor, b, 512);
                expectWithinAbsoluteError (rmsDb (b, 0, desde, muestras), rmsDb (seno (muestras, 0.5f), 0, desde, muestras) - 6.0, 0.2);
            }
        }

        beginTest ("Dispositivo mono: lo que está en contrafase desaparece"_t);
        {
            auto telefono = perfilPlano ("telefono", 0.0, true);
            auto motor = motorListo (&telefono, nullptr, 512);
            expect (motor != nullptr);
            if (motor)
            {
                auto b = seno (muestras, 0.5f, true);
                procesarEnTrozos (*motor, b, 512);
                expect (rmsDb (b, 0, desde, muestras) < -80.0);
            }
        }

        beginTest ("Auto: el parlante lejano llega después"_t);
        {
            auto autoPerfil = perfilAuto (false);
            auto motor = motorListo (&autoPerfil, nullptr, 512);
            expect (motor != nullptr);
            if (motor)
            {
                juce::AudioBuffer<float> b (2, 512);
                b.clear();
                b.setSample (0, 0, 1.0f);
                b.setSample (1, 0, 1.0f);
                juce::dsp::AudioBlock<float> bloque (b);
                motor->process (bloque);
                expectWithinAbsoluteError (b.getSample (0, 0), 1.0f, 1e-3f);
                expectWithinAbsoluteError (b.getSample (1, 0), 0.0f, 1e-3f);
                expectWithinAbsoluteError (b.getSample (1, 48), 1.0f, 1e-2f);
            }
        }

        beginTest ("Auto: sin la opción de posición, ambos lados llegan juntos"_t);
        {
            auto autoPerfil = perfilAuto (false);
            auto motor = motorListo (&autoPerfil, nullptr, 512);
            expect (motor != nullptr);
            if (motor)
            {
                motor->setPosicionConductor (false);
                juce::AudioBuffer<float> b (2, 512);
                b.clear();
                b.setSample (0, 0, 1.0f);
                b.setSample (1, 0, 1.0f);
                juce::dsp::AudioBlock<float> bloque (b);
                motor->process (bloque);
                expectWithinAbsoluteError (b.getSample (1, 0), 1.0f, 1e-3f);
            }
        }

        beginTest ("Auto: el ruido de ruta suena solo si se activa, al nivel pedido"_t);
        {
            auto autoPerfil = perfilAuto (true);
            auto motor = motorListo (&autoPerfil, nullptr, 512);
            expect (motor != nullptr);
            if (motor)
            {
                juce::AudioBuffer<float> b (2, muestras);
                b.clear();
                procesarEnTrozos (*motor, b, 512);
                expect (rmsDb (b, 0, desde, muestras) < -100.0, "sin activar no debe haber ruido");

                motor->setRuido (true, -10.0f);
                b.clear();
                procesarEnTrozos (*motor, b, 512);
                expectWithinAbsoluteError (rmsDb (b, 0, desde, muestras),
                                           (double) MotorSimulacion::nivelRuidoReferenciaDbfs - 10.0, 1.0);
            }
        }

        beginTest ("La cadena completa no depende del buffer size"_t);
        {
            auto autoPerfil = perfilAuto (false);
            autoPerfil.curva = Curva ({ { 60.0, 6.0 }, { 300.0, 2.0 }, { 2000.0, -3.0 }, { 8000.0, -8.0 } });
            auto escucha = perfilPlano ("escucha", -2.0);

            auto procesar = [&] (int bloque)
            {
                auto motor = motorListo (&autoPerfil, &escucha, bloque, true);
                auto b = seno (24000, 0.3f, false, 220.0);
                if (motor)
                    procesarEnTrozos (*motor, b, bloque);
                return b;
            };
            auto a = procesar (64);
            auto c = procesar (512);
            float maxDif = 0.0f;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < a.getNumSamples(); ++i)
                    maxDif = std::max (maxDif, std::abs (a.getSample (ch, i) - c.getSample (ch, i)));
            expect (maxDif < 1e-4f, "diferencia máxima: "_t + juce::String (maxDif));
        }
        beginTest ("El perfil de auto del repositorio se carga y se procesa sin valores inválidos"_t);
        {
            simulador::Biblioteca bib;
            bib.cargarDesde ({ juce::File (RUTA_REPO).getChildFile ("perfiles") });
            const auto* autoReal = bib.buscar ("auto-generico-cavemove");
            expect (autoReal != nullptr, "no se encontró perfiles/comunitarios/auto-generico-cavemove.json");
            if (autoReal != nullptr)
            {
                expect (autoReal->entorno.has_value() && ! autoReal->entorno->ruido.vacia());
                auto motor = motorListo (autoReal, nullptr, 512, true);
                expect (motor != nullptr);
                if (motor)
                {
                    motor->setRuido (true, 0.0f);
                    auto b = seno (muestras, 0.3f, false, 100.0);
                    procesarEnTrozos (*motor, b, 512);
                    bool finitos = true;
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < muestras; ++i)
                            finitos = finitos && std::isfinite (b.getSample (ch, i)) && std::abs (b.getSample (ch, i)) < 4.0f;
                    expect (finitos);
                    expect (rmsDb (b, 0, desde, muestras) > -40.0);
                }
            }
        }
    }
};

static PruebasMotor pruebasMotor;
