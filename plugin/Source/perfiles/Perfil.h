#pragma once

#include <juce_core/juce_core.h>
#include <optional>
#include "nucleo/Curva.h"

namespace simulador
{

struct Compresion
{
    float umbralDb = 0.0f;
    float ratio = 1.0f;
    float ataqueMs = 5.0f;
    float relajacionMs = 100.0f;
};

struct Entorno
{
    bool ladoCercanoIzquierdo = true;
    float retardoMs = 0.0f;
    float atenuacionDb = 0.0f;
    Curva ruido;
};

struct Variante
{
    juce::String id, nombre;
    Curva curva;
};

struct Perfil
{
    juce::String id, nombre, marca, categoria, subtipo, nivel, notas;
    juce::String fuenteTipo, fuenteUrl, licencia, equipoMedicion;
    bool rolOyente = false;
    bool rolEscucha = false;
    Curva curva;
    bool mono = false;
    std::optional<Compresion> compresion;
    std::optional<Entorno> entorno;
    std::vector<Variante> variantes;

    Perfil conVariante (const juce::String& idVariante) const;

    static Curva respuestaFiltro (const Perfil* origen, const Perfil* escucha);
    static std::optional<Perfil> desdeJson (const juce::String& texto, juce::String& error);
};
}
