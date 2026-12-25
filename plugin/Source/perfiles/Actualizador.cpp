#include "Actualizador.h"
#include "Perfil.h"
#include "nucleo/Texto.h"

#include <juce_cryptography/juce_cryptography.h>

namespace simulador
{

namespace
{
    bool idSeguro (const juce::String& id)
    {
        return id.isNotEmpty() && ! id.startsWithChar ('-')
            && id.containsOnly ("abcdefghijklmnopqrstuvwxyz0123456789-");
    }

    bool rutaSegura (const juce::String& ruta)
    {
        return ruta.isNotEmpty() && ruta.endsWith (".json") && ! ruta.contains ("..") && ! ruta.startsWithChar ('/')
            && ruta.containsOnly ("abcdefghijklmnopqrstuvwxyz0123456789-_/.");
    }

    juce::String huella (const juce::String& texto)
    {
        return juce::SHA256 (texto.replace ("\r\n", "\n").toUTF8()).toHexString();
    }
}

ResultadoActualizacion actualizarPerfiles (const juce::String& urlBase, const juce::File& destino,
                                           const Descargador& descargar)
{
    ResultadoActualizacion r;

    const auto base = urlBase.trim().trimCharactersAtEnd ("/");
    if (! base.startsWith ("https://"))
    {
        r.errores.add ("No hay una URL de perfiles configurada."_t);
        return r;
    }

    const auto textoIndice = descargar (base + "/indice.json");
    if (! textoIndice)
    {
        r.errores.add ("No se pudo descargar el índice de perfiles (¿sin conexión?)."_t);
        return r;
    }

    juce::var indice;
    if (juce::JSON::parse (*textoIndice, indice).failed() || indice["formato"].toString() != "1" || ! indice["perfiles"].isArray())
    {
        r.errores.add ("El índice de perfiles no es válido."_t);
        return r;
    }

    const auto cantidad = indice["perfiles"].size();
    if (cantidad < 1 || cantidad > 2000)
    {
        r.errores.add ("El índice está vacío o supera el límite de perfiles."_t);
        return r;
    }

    juce::InterProcessLock bloqueo ("CloserPerfiles-" + juce::String::toHexString (destino.getFullPathName().hashCode()));
    if (! bloqueo.enter (0))
    {
        r.errores.add ("Otra instancia de Closer está actualizando los perfiles."_t);
        return r;
    }
    struct Salida { juce::InterProcessLock& l; ~Salida() { l.exit(); } } salida { bloqueo };
    const auto respaldo = destino.getSiblingFile (".closer-anterior");
    if (respaldo.exists() && ! destino.exists() && ! respaldo.moveFileTo (destino))
    {
        r.errores.add ("No se pudo recuperar la biblioteca anterior."_t);
        return r;
    }

    const auto temporal = destino.getSiblingFile (".closer-" + juce::Uuid().toString());
    if (! temporal.createDirectory())
    {
        r.errores.add ("No se pudo preparar la actualización."_t);
        return r;
    }
    struct Limpiar { juce::File dir; ~Limpiar() { dir.deleteRecursively(); } } limpiar { temporal };
    juce::StringArray vistos;
    int preparados = 0;
    for (const auto& entrada : *indice["perfiles"].getArray())
    {
        const auto id = entrada["id"].toString();
        const auto ruta = entrada["ruta"].toString();
        const auto hashEsperado = entrada["sha256"].toString().toLowerCase();

        if (! idSeguro (id) || ! rutaSegura (ruta) || vistos.contains (id) || id.length() > 100
            || ! ruta.endsWith ("/" + id + ".json"))
        {
            r.errores.add ("Entrada del índice rechazada (id o ruta no permitidos): "_t + id + " / " + ruta);
            continue;
        }

        vistos.add (id);
        const auto texto = descargar (base + "/" + ruta);
        if (! texto)
        {
            r.errores.add (id + ": no se pudo descargar"_t);
            continue;
        }
        if (huella (*texto) != hashEsperado)
        {
            r.errores.add (id + ": la huella no coincide con el índice (archivo alterado o incompleto)"_t);
            continue;
        }

        juce::String error;
        const auto perfil = Perfil::desdeJson (*texto, error);
        if (! perfil)
        {
            r.errores.add (id + ": " + error);
            continue;
        }
        if (perfil->id != id || perfil->nivel != entrada["nivel"].toString())
        {
            r.errores.add (id + ": el archivo dice tener id '"_t + perfil->id + "'");
            continue;
        }

        if (! temporal.getChildFile (id + ".json").replaceWithText (*texto, false, false, "\n"))
        {
            r.errores.add (id + ": no se pudo guardar"_t);
            continue;
        }
        ++preparados;
    }

    if (! r.errores.isEmpty() || preparados != cantidad)
        return r;

    const bool habiaCopia = destino.isDirectory();
    if (respaldo.exists() || (habiaCopia && ! destino.moveFileTo (respaldo)))
    {
        r.errores.add ("No se pudo guardar la copia de respaldo. La biblioteca sigue intacta."_t);
        return r;
    }
    if (! temporal.moveFileTo (destino))
    {
        if (habiaCopia && ! respaldo.moveFileTo (destino))
            r.errores.add ("La biblioteca anterior está en "_t + respaldo.getFullPathName());
        else
            r.errores.add ("Se canceló la actualización."_t);
        return r;
    }
    if (habiaCopia && ! respaldo.deleteRecursively())
        r.errores.add ("No se pudo limpiar el respaldo anterior."_t);
    r.descargados = preparados;
    r.ok = true;
    return r;
}

Descargador descargadorHttp()
{
    return [] (const juce::String& url) -> std::optional<juce::String>
    {
        int estado = 0;
        const auto opciones = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                  .withConnectionTimeoutMs (10000)
                                  .withNumRedirectsToFollow (5)
                                  .withStatusCode (&estado);
        auto flujo = juce::URL (url).createInputStream (opciones);
        if (flujo == nullptr || estado != 200)
            return std::nullopt;
        constexpr int limite = 4 * 1024 * 1024;
        juce::MemoryOutputStream datos;
        if (datos.writeFromInputStream (*flujo, limite + 1) > limite)
            return std::nullopt;
        return datos.toUTF8();
    };
}
}
