#include <juce_cryptography/juce_cryptography.h>
#include "nucleo/Texto.h"
#include "perfiles/Actualizador.h"
#include "perfiles/Biblioteca.h"

using simulador::actualizarPerfiles;

namespace
{
    const juce::String base = "https://ejemplo.org/perfiles";

    juce::String perfilJson (const juce::String& id)
    {
        return R"({ "formato": "1", "id": ")" + id + R"(", "nombre": ")" + id + R"(", "categoria": "audifono",
            "roles": ["oyente"], "nivel": "comunitario",
            "curva": { "referencia": "timpano", "puntos": [[100, 0], [1000, 0]] },
            "medicion": { "equipo": "x", "metodo": "y" }, "fuente": { "tipo": "derivado", "licencia": "CC-BY-SA-4.0" },
            "autores": [{ "nombre": "prueba" }] })";
    }

    juce::String sha (const juce::String& texto)
    {
        return juce::SHA256 (texto.replace ("\r\n", "\n").toUTF8()).toHexString();
    }

    struct Red
    {
        std::map<juce::String, juce::String> respuestas;
        juce::StringArray pedidas;

        simulador::Descargador descargador()
        {
            return [this] (const juce::String& url) -> std::optional<juce::String>
            {
                pedidas.add (url);
                auto it = respuestas.find (url);
                if (it == respuestas.end()) return std::nullopt;
                return it->second;
            };
        }

        void publicar (const juce::StringArray& ids, const juce::StringArray& rutas, const juce::StringArray& contenidos,
                       const juce::StringArray& huellas = {})
        {
            juce::String lista;
            for (int i = 0; i < ids.size(); ++i)
            {
                lista << (i > 0 ? "," : "") << R"({ "id": ")" << ids[i] << R"(", "nivel": "comunitario", "ruta": ")"
                      << rutas[i] << R"(", "sha256": ")" << (i < huellas.size() ? huellas[i] : sha (contenidos[i])) << "\" }";
                respuestas[base + "/" + rutas[i]] = contenidos[i];
            }
            respuestas[base + "/indice.json"] = R"({ "formato": "1", "perfiles": [)" + lista + "] }";
        }
    };

    struct CarpetaTemporal
    {
        juce::File raiz = juce::File::getSpecialLocation (juce::File::tempDirectory)
                              .getNonexistentChildFile ("pruebas_actualizador", {}, false);
        juce::File destino = raiz.getChildFile ("repositorio");
        CarpetaTemporal()  { raiz.createDirectory(); }
        ~CarpetaTemporal() { raiz.deleteRecursively(); }
    };
}

class PruebasActualizador : public juce::UnitTest
{
public:
    PruebasActualizador() : juce::UnitTest ("Actualizador", "perfiles") {}

    void runTest() override
    {
        beginTest ("Descarga los perfiles del índice y quedan cargables"_t);
        {
            CarpetaTemporal t;
            Red red;
            red.publicar ({ "earpods", "auto" }, { "comunitarios/earpods.json", "comunitarios/auto.json" },
                          { perfilJson ("earpods"), perfilJson ("auto") });
            auto r = actualizarPerfiles (base, t.destino, red.descargador());
            expect (r.ok, r.errores.joinIntoString ("; "));
            expectEquals (r.descargados, 2);
            simulador::Biblioteca b;
            b.cargarDesde ({ t.destino });
            expectEquals ((int) b.perfiles().size(), 2);
        }

        beginTest ("Si el índice no responde, no toca la carpeta existente"_t);
        {
            CarpetaTemporal t;
            t.destino.createDirectory();
            t.destino.getChildFile ("previo.json").replaceWithText (perfilJson ("previo"));
            Red red;
            auto r = actualizarPerfiles (base, t.destino, red.descargador());
            expect (! r.ok);
            expect (r.errores.size() > 0);
            expect (t.destino.getChildFile ("previo.json").existsAsFile());
        }

        beginTest ("Un perfil inválido cancela la actualización completa"_t);
        {
            CarpetaTemporal t;
            Red red;
            red.publicar ({ "bueno", "roto", "alterado" },
                          { "comunitarios/bueno.json", "comunitarios/roto.json", "comunitarios/alterado.json" },
                          { perfilJson ("bueno"), "{ no es json", perfilJson ("alterado") },
                          { sha (perfilJson ("bueno")), sha ("{ no es json"), "0000" });
            auto r = actualizarPerfiles (base, t.destino, red.descargador());
            expect (! r.ok);
            expectEquals (r.descargados, 0);
            expectEquals (r.errores.size(), 2);
            expect (! t.destino.getChildFile ("bueno.json").existsAsFile());
            expect (! t.destino.getChildFile ("alterado.json").existsAsFile());
        }

        beginTest ("Los perfiles retirados del repositorio desaparecen de la copia local"_t);
        {
            CarpetaTemporal t;
            t.destino.createDirectory();
            t.destino.getChildFile ("retirado.json").replaceWithText (perfilJson ("retirado"));
            Red red;
            red.publicar ({ "nuevo" }, { "comunitarios/nuevo.json" }, { perfilJson ("nuevo") });
            auto r = actualizarPerfiles (base, t.destino, red.descargador());
            expect (r.ok);
            expect (! t.destino.getChildFile ("retirado.json").existsAsFile());
            expect (t.destino.getChildFile ("nuevo.json").existsAsFile());
        }

        beginTest ("Rechaza rutas e ids que intentan salir de la carpeta"_t);
        {
            CarpetaTemporal t;
            Red red;
            red.publicar ({ "malo", "../escape" }, { "../../fuera.json", "comunitarios/x.json" },
                          { perfilJson ("malo"), perfilJson ("../escape") });
            auto r = actualizarPerfiles (base, t.destino, red.descargador());
            expectEquals (r.descargados, 0);
            expectEquals (r.errores.size(), 2);
            expect (! red.pedidas.contains (base + "/../../fuera.json"));
            expect (! t.raiz.getChildFile ("fuera.json").existsAsFile());
        }

        beginTest ("El id del archivo debe coincidir con el del índice"_t);
        {
            CarpetaTemporal t;
            Red red;
            red.publicar ({ "earpods" }, { "comunitarios/earpods.json" }, { perfilJson ("otro-id") });
            auto r = actualizarPerfiles (base, t.destino, red.descargador());
            expectEquals (r.descargados, 0);
            expectEquals (r.errores.size(), 1);
        }

        beginTest ("Un lote cortado, duplicado o vacío preserva el último lote completo"_t);
        {
            CarpetaTemporal t;
            Red red;
            red.publicar ({ "uno" }, { "comunitarios/uno.json" }, { perfilJson ("uno") });
            expect (actualizarPerfiles (base, t.destino, red.descargador()).ok);
            const auto previo = t.destino.getChildFile ("uno.json");
            red.publicar ({ "dos", "tres" }, { "comunitarios/dos.json", "comunitarios/tres.json" },
                          { perfilJson ("dos"), perfilJson ("tres") });
            red.respuestas.erase (base + "/comunitarios/tres.json");
            expect (! actualizarPerfiles (base, t.destino, red.descargador()).ok);
            expectEquals (previo.loadFileAsString(), perfilJson ("uno"));
            expect (! t.destino.getChildFile ("dos.json").exists());
            red.publicar ({ "dos", "dos" }, { "comunitarios/dos.json", "comunitarios/dos.json" },
                          { perfilJson ("dos"), perfilJson ("dos") });
            expect (! actualizarPerfiles (base, t.destino, red.descargador()).ok);
            red.publicar ({}, {}, {});
            expect (! actualizarPerfiles (base, t.destino, red.descargador()).ok);
            expectEquals (previo.loadFileAsString(), perfilJson ("uno"));
        }

        beginTest ("Sin URL configurada no intenta descargar"_t);
        {
            CarpetaTemporal t;
            Red red;
            auto r = actualizarPerfiles ({}, t.destino, red.descargador());
            expect (! r.ok);
            expectEquals (red.pedidas.size(), 0);
        }
    }
};

static PruebasActualizador pruebasActualizador;
