#include <juce_core/juce_core.h>
#include "nucleo/Texto.h"
#include "perfiles/Biblioteca.h"

using simulador::Biblioteca;

namespace
{
    juce::String perfilJson (const juce::String& id, const juce::String& nombre, const juce::String& categoria,
                             const juce::String& roles)
    {
        return R"({ "formato": "1", "id": ")" + id + R"(", "nombre": ")" + nombre + R"(", "categoria": ")" + categoria
             + R"(", "roles": )" + roles + R"(, "nivel": "comunitario",
               "curva": { "referencia": "timpano", "puntos": [[100, 0], [1000, 0]] },
               "medicion": { "equipo": "x", "metodo": "y" }, "fuente": { "tipo": "derivado", "licencia": "CC-BY-SA-4.0" },
               "autores": [{ "nombre": "prueba" }] })";
    }

    struct CarpetaTemporal
    {
        juce::File raiz = juce::File::getSpecialLocation (juce::File::tempDirectory)
                              .getNonexistentChildFile ("pruebas_biblioteca", {}, false);
        CarpetaTemporal()  { raiz.createDirectory(); }
        ~CarpetaTemporal() { raiz.deleteRecursively(); }

        void escribir (const juce::String& ruta, const juce::String& contenido)
        {
            auto f = raiz.getChildFile (ruta);
            f.getParentDirectory().createDirectory();
            f.replaceWithText (contenido);
        }
    };
}

class PruebasBiblioteca : public juce::UnitTest
{
public:
    PruebasBiblioteca() : juce::UnitTest ("Biblioteca", "perfiles") {}

    void runTest() override
    {
        beginTest ("Carga los perfiles válidos y reporta los inválidos sin detenerse"_t);
        {
            CarpetaTemporal t;
            t.escribir ("verificados/earpods.json", perfilJson ("earpods", "EarPods", "audifono", R"(["oyente"])"));
            t.escribir ("comunitarios/m40x.json", perfilJson ("m40x", "ATH-M40x", "audifono", R"(["escucha"])"));
            t.escribir ("comunitarios/roto.json", "{ no es json");

            Biblioteca b;
            b.cargarDesde ({ t.raiz });
            expectEquals ((int) b.perfiles().size(), 2);
            expectEquals (b.errores().size(), 1);
            expect (b.errores()[0].contains ("roto.json"), b.errores()[0]);
        }

        beginTest ("Ignora la carpeta del esquema (plantilla)"_t);
        {
            CarpetaTemporal t;
            t.escribir ("esquema/plantilla.json", perfilJson ("plantilla", "Plantilla", "telefono", R"(["oyente"])"));
            Biblioteca b;
            b.cargarDesde ({ t.raiz });
            expectEquals ((int) b.perfiles().size(), 0);
        }

        beginTest ("Ignora el índice de perfiles (indice.json)"_t);
        {
            CarpetaTemporal t;
            t.escribir ("indice.json", R"({ "formato": "1", "perfiles": [] })");
            t.escribir ("repositorio/indice.json", R"({ "formato": "1", "perfiles": [] })");
            Biblioteca b;
            b.cargarDesde ({ t.raiz });
            expectEquals ((int) b.perfiles().size(), 0);
            expectEquals (b.errores().size(), 0);
        }

        beginTest ("Busca un perfil por id"_t);
        {
            CarpetaTemporal t;
            t.escribir ("a.json", perfilJson ("earpods", "EarPods", "audifono", R"(["oyente"])"));
            Biblioteca b;
            b.cargarDesde ({ t.raiz });
            expect (b.buscar ("earpods") != nullptr);
            expect (b.buscar ("no-existe") == nullptr);
        }

        beginTest ("Separa por rol y ordena por categoría y nombre"_t);
        {
            CarpetaTemporal t;
            t.escribir ("1.json", perfilJson ("iphone", "iPhone genérico", "telefono", R"(["oyente"])"));
            t.escribir ("2.json", perfilJson ("earpods", "EarPods", "audifono", R"(["oyente"])"));
            t.escribir ("3.json", perfilJson ("airpods", "AirPods", "audifono", R"(["oyente", "escucha"])"));
            t.escribir ("4.json", perfilJson ("m40x", "ATH-M40x", "audifono", R"(["escucha"])"));
            Biblioteca b;
            b.cargarDesde ({ t.raiz });

            auto oyentes = b.conRol (true);
            expectEquals ((int) oyentes.size(), 3);
            if (oyentes.size() == 3)
            {
                expectEquals (oyentes[0]->id, juce::String ("airpods"));
                expectEquals (oyentes[1]->id, juce::String ("earpods"));
                expectEquals (oyentes[2]->id, juce::String ("iphone"));
            }
            expectEquals ((int) b.conRol (false).size(), 2);
        }

        beginTest ("Un id repetido se carga una sola vez y se reporta"_t);
        {
            CarpetaTemporal t;
            t.escribir ("primera/earpods.json", perfilJson ("earpods", "EarPods A", "audifono", R"(["oyente"])"));
            t.escribir ("segunda/earpods.json", perfilJson ("earpods", "EarPods B", "audifono", R"(["oyente"])"));
            Biblioteca b;
            b.cargarDesde ({ t.raiz.getChildFile ("primera"), t.raiz.getChildFile ("segunda") });
            expectEquals ((int) b.perfiles().size(), 1);
            expectEquals (b.buscar ("earpods")->nombre, juce::String ("EarPods A"));
            expectEquals (b.errores().size(), 1);
        }

        beginTest ("Una carpeta inexistente no produce perfiles ni errores"_t);
        {
            Biblioteca b;
            b.cargarDesde ({ juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("no_existe_xyz_123") });
            expectEquals ((int) b.perfiles().size(), 0);
            expectEquals (b.errores().size(), 0);
        }
    }
};

static PruebasBiblioteca pruebasBiblioteca;
