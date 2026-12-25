#include <juce_core/juce_core.h>
#include "nucleo/Texto.h"
#include "perfiles/Perfil.h"

using simulador::Perfil;

namespace
{
    juce::String textoPlantilla()
    {
        return juce::File (RUTA_REPO).getChildFile ("perfiles/esquema/plantilla.json").loadFileAsString();
    }

    const char* perfilAuto = R"({
      "formato": "1", "id": "auto-prueba", "nombre": "Auto de prueba", "categoria": "auto",
      "roles": ["oyente"], "nivel": "comunitario",
      "curva": { "referencia": "posicion-conductor", "puntos": [[80, 5], [1000, 0], [6300, -3]] },
      "medicion": { "equipo": "x", "metodo": "y" },
      "fuente": { "tipo": "derivado", "licencia": "CC-BY-4.0" },
      "limites": { "compresion": { "umbral_db": -12, "ratio": 4, "ataque_ms": 5, "relajacion_ms": 80 } },
      "entorno": {
        "lado_cercano": "derecho", "retardo_lado_lejano_ms": 1.26, "atenuacion_lado_lejano_db": 1.6,
        "ruido": { "velocidad_kmh": 100, "curva": { "referencia": "posicion-conductor", "puntos": [[100, 70], [1000, 50]] } }
      },
      "autores": [{ "nombre": "prueba" }]
    })";
}

class PruebasPerfil : public juce::UnitTest
{
public:
    PruebasPerfil() : juce::UnitTest ("Perfil", "perfiles") {}

    void runTest() override
    {
        beginTest ("Compensa el monitor una sola vez y limita el realce");
        {
            Perfil monitor;
            monitor.categoria = "monitor";
            monitor.curva = simulador::Curva ({{ 20, -40 }, { 200, -6 }, { 300, -6 }, { 1000, -18 }});
            auto respuesta = Perfil::respuestaFiltro (nullptr, &monitor);
            expectWithinAbsoluteError (respuesta.dbEn (80), 0., 1.e-6);
            expectWithinAbsoluteError (respuesta.dbEn (200), 2., 1.e-6);
            expectWithinAbsoluteError (respuesta.dbEn (300), 6., 1.e-6);
            expectWithinAbsoluteError (respuesta.dbEn (1000), 12., 1.e-6);
            monitor.curva = simulador::Curva ({{ 20, 0 }, { 150, 0 }, { 200, -2 }, { 300, -6 }});
            respuesta = Perfil::respuestaFiltro (nullptr, &monitor);
            expectWithinAbsoluteError (respuesta.dbEn (200), 2., 1.e-6);
        }

        beginTest ("Lee la plantilla del repositorio"_t);
        {
            juce::String error;
            auto p = Perfil::desdeJson (textoPlantilla(), error);
            expect (p.has_value(), error);
            if (p)
            {
                expectEquals (p->id, juce::String ("plantilla-ejemplo"));
                expectEquals (p->categoria, juce::String ("telefono"));
                expectEquals (p->nivel, juce::String ("comunitario"));
                expect (p->rolOyente);
                expect (! p->rolEscucha);
                expect (p->mono);
                expectWithinAbsoluteError (p->curva.dbEn (400.0), -11.0, 1e-9);
                expect (! p->entorno.has_value());
            }
        }

        beginTest ("Lee la compresión y el entorno de un auto"_t);
        {
            juce::String error;
            auto p = Perfil::desdeJson (perfilAuto, error);
            expect (p.has_value(), error);
            if (p)
            {
            expect (! p->mono);
            expect (p->compresion.has_value());
            if (p->compresion)
            {
                expectWithinAbsoluteError (p->compresion->umbralDb, -12.0f, 1e-6f);
                expectWithinAbsoluteError (p->compresion->ratio, 4.0f, 1e-6f);
            }
            expect (p->entorno.has_value());
            if (p->entorno)
            {
                expect (! p->entorno->ladoCercanoIzquierdo);
                expectWithinAbsoluteError (p->entorno->retardoMs, 1.26f, 1e-6f);
                expectWithinAbsoluteError (p->entorno->atenuacionDb, 1.6f, 1e-6f);
                expectWithinAbsoluteError (p->entorno->ruido.dbEn (1000.0), 50.0, 1e-9);
            }
            }
        }

        beginTest ("Rechaza texto que no es JSON"_t);
        {
            juce::String error;
            expect (! Perfil::desdeJson ("{ esto no es json", error).has_value());
            expect (error.isNotEmpty());
        }

        beginTest ("Rechaza un perfil sin curva"_t);
        {
            auto json = juce::JSON::parse (textoPlantilla());
            json.getDynamicObject()->removeProperty ("curva");
            juce::String error;
            expect (! Perfil::desdeJson (juce::JSON::toString (json), error).has_value());
            expect (error.contains ("curva"), error);
        }

        beginTest ("Rechaza un perfil sin id"_t);
        {
            auto json = juce::JSON::parse (textoPlantilla());
            json.getDynamicObject()->removeProperty ("id");
            juce::String error;
            expect (! Perfil::desdeJson (juce::JSON::toString (json), error).has_value());
            expect (error.contains ("id"), error);
        }

        beginTest ("Rechaza una curva con menos de dos puntos"_t);
        {
            auto json = juce::JSON::parse (textoPlantilla());
            json["curva"].getDynamicObject()->setProperty ("puntos", juce::Array<juce::var> { juce::var (juce::Array<juce::var> { 1000, 0 }) });
            juce::String error;
            expect (! Perfil::desdeJson (juce::JSON::toString (json), error).has_value());
            expect (error.contains ("curva"), error);
        }

        beginTest ("Lee las variantes de un perfil"_t);
        {
            auto json = juce::JSON::parse (textoPlantilla());
            json.getDynamicObject()->setProperty ("variantes", juce::JSON::parse (R"json([
                { "id": "suelto", "nombre": "Mal puesto (suelto)",
                  "curva": { "referencia": "timpano", "puntos": [[100, -20], [1000, 0]] } }
            ])json"));
            juce::String error;
            auto p = Perfil::desdeJson (juce::JSON::toString (json), error);
            expect (p.has_value(), error);
            if (p)
            {
                expectEquals ((int) p->variantes.size(), 1);
                if (! p->variantes.empty())
                {
                    expectEquals (p->variantes[0].id, juce::String ("suelto"));
                    expectEquals (p->variantes[0].nombre, juce::String ("Mal puesto (suelto)"));
                    expectWithinAbsoluteError (p->variantes[0].curva.dbEn (100.0), -20.0, 1e-9);
                }
            }
        }

        beginTest ("Rechaza una variante con curva inválida"_t);
        {
            auto json = juce::JSON::parse (textoPlantilla());
            json.getDynamicObject()->setProperty ("variantes", juce::JSON::parse (R"json([
                { "id": "suelto", "nombre": "Suelto", "curva": { "referencia": "timpano", "puntos": [[100, -20]] } }
            ])json"));
            juce::String error;
            expect (! Perfil::desdeJson (juce::JSON::toString (json), error).has_value());
            expect (error.contains ("variantes"), error);
        }

        beginTest ("Elegir una variante reemplaza la curva; una desconocida deja la principal"_t);
        {
            Perfil p;
            p.id = "earpods";
            p.curva = simulador::Curva ({ { 100.0, -5.0 }, { 1000.0, 0.0 } });
            p.variantes.push_back ({ "suelto", "Suelto", simulador::Curva ({ { 100.0, -20.0 }, { 1000.0, 0.0 } }) });

            expectWithinAbsoluteError (p.conVariante ("suelto").curva.dbEn (100.0), -20.0, 1e-9);
            expectWithinAbsoluteError (p.conVariante ("no-existe").curva.dbEn (100.0), -5.0, 1e-9);
            expectWithinAbsoluteError (p.conVariante ({}).curva.dbEn (100.0), -5.0, 1e-9);
        }
    }
};

static PruebasPerfil pruebasPerfil;
