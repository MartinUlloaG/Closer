#pragma once

#include <vector>
#include "Perfil.h"

namespace simulador
{

class Biblioteca
{
public:
    void incluir (const juce::String& json);
    void cargarDesde (const juce::Array<juce::File>& carpetas);

    const std::vector<Perfil>& perfiles() const { return lista; }
    const juce::StringArray& errores() const { return listaErrores; }

    const Perfil* buscar (const juce::String& id) const;

    std::vector<const Perfil*> conRol (bool oyente) const;

private:
    std::vector<Perfil> lista;
    juce::StringArray listaErrores;
};
}
