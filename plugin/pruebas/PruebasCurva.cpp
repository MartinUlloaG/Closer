#include <juce_core/juce_core.h>
#include "nucleo/Texto.h"
#include "nucleo/Curva.h"

using simulador::Curva;

class PruebasCurva : public juce::UnitTest
{
public:
    PruebasCurva() : juce::UnitTest ("Curva", "nucleo") {}

    void runTest() override
    {
        beginTest ("Una curva vacía vale 0 dB en todas partes"_t);
        {
            Curva vacia;
            expect (vacia.vacia());
            expectEquals (vacia.dbEn (1000.0), 0.0);
        }

        beginTest ("En un punto medido devuelve exactamente su valor"_t);
        {
            Curva c ({ { 100.0, -10.0 }, { 1000.0, 0.0 }, { 4000.0, 6.0 } });
            expectWithinAbsoluteError (c.dbEn (1000.0), 0.0, 1e-9);
            expectWithinAbsoluteError (c.dbEn (4000.0), 6.0, 1e-9);
        }

        beginTest ("Entre dos puntos interpola en escala logarítmica de frecuencia"_t);
        {
            Curva c ({ { 100.0, 0.0 }, { 1000.0, 10.0 } });

            expectWithinAbsoluteError (c.dbEn (std::sqrt (100.0 * 1000.0)), 5.0, 1e-9);
        }

        beginTest ("Fuera del rango medido mantiene el valor del extremo"_t);
        {
            Curva c ({ { 100.0, -10.0 }, { 1000.0, 3.0 } });
            expectWithinAbsoluteError (c.dbEn (20.0), -10.0, 1e-9);
            expectWithinAbsoluteError (c.dbEn (20000.0), 3.0, 1e-9);
        }

        beginTest ("Normalizar deja 0 dB en la frecuencia indicada"_t);
        {
            Curva c ({ { 100.0, -4.0 }, { 1000.0, 2.0 }, { 4000.0, 8.0 } });
            auto n = c.normalizadaEn (1000.0);
            expectWithinAbsoluteError (n.dbEn (1000.0), 0.0, 1e-9);
            expectWithinAbsoluteError (n.dbEn (100.0), -6.0, 1e-9);
            expectWithinAbsoluteError (n.dbEn (4000.0), 6.0, 1e-9);
        }

        beginTest ("La diferencia resta las curvas sobre todas sus frecuencias"_t);
        {
            Curva a ({ { 100.0, 0.0 }, { 1000.0, 10.0 } });
            Curva b ({ { 100.0, 5.0 }, { 10000.0, 5.0 } });
            auto d = Curva::diferencia (a, b);
            expectWithinAbsoluteError (d.dbEn (100.0), -5.0, 1e-9);
            expectWithinAbsoluteError (d.dbEn (1000.0), 5.0, 1e-9);
            expectWithinAbsoluteError (d.dbEn (10000.0), 5.0, 1e-9);
        }

        beginTest ("Restar una curva vacía deja la original"_t);
        {
            Curva a ({ { 100.0, -3.0 }, { 1000.0, 1.0 } });
            auto d = Curva::diferencia (a, Curva {});
            expectWithinAbsoluteError (d.dbEn (100.0), -3.0, 1e-9);
            expectWithinAbsoluteError (d.dbEn (1000.0), 1.0, 1e-9);
        }

        beginTest ("Los puntos desordenados se ordenan al crear la curva"_t);
        {
            Curva c ({ { 1000.0, 10.0 }, { 100.0, 0.0 } });
            expectWithinAbsoluteError (c.dbEn (std::sqrt (100.0 * 1000.0)), 5.0, 1e-9);
        }
    }
};

static PruebasCurva pruebasCurva;
