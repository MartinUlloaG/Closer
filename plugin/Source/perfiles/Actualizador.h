#pragma once

#include <juce_core/juce_core.h>
#include <functional>
#include <optional>

namespace simulador
{

using Descargador = std::function<std::optional<juce::String> (const juce::String& url)>;

struct ResultadoActualizacion
{
    bool ok = false;
    int descargados = 0;
    juce::StringArray errores;
};

ResultadoActualizacion actualizarPerfiles (const juce::String& urlBase, const juce::File& destino,
                                           const Descargador& descargar);

Descargador descargadorHttp();
}
