#include "Biblioteca.h"

#include <algorithm>

namespace simulador
{

void Biblioteca::cargarDesde (const juce::Array<juce::File>& carpetas)
{
    lista.clear();
    listaErrores.clear();

    for (const auto& carpeta : carpetas)
    {
        if (! carpeta.isDirectory())
            continue;

        auto archivos = carpeta.findChildFiles (juce::File::findFiles, true, "*.json");
        archivos.sort();

        for (const auto& archivo : archivos)
        {
            if (archivo.getRelativePathFrom (carpeta).startsWith ("esquema") || archivo.getFileName() == "indice.json")
                continue;

            if (archivo.getRelativePathFrom (carpeta).startsWith (".closer-"))
                continue;
            if (archivo.getSize() > 4 * 1024 * 1024)
            {
                listaErrores.add (archivo.getFileName() + " supera los 4 MiB.");
                continue;
            }
            juce::String error;
            auto perfil = Perfil::desdeJson (archivo.loadFileAsString(), error);
            if (! perfil)
            {
                listaErrores.add (archivo.getFullPathName() + ": " + error);
                continue;
            }
            if (buscar (perfil->id) != nullptr)
            {
                listaErrores.add (archivo.getFullPathName() + ": id repetido '" + perfil->id + "', se ignora");
                continue;
            }
            lista.push_back (std::move (*perfil));
        }
    }
}

void Biblioteca::incluir (const juce::String& json)
{
    juce::String error;
    auto perfil = Perfil::desdeJson (json, error);
    if (! perfil)
        listaErrores.add (error);
    else if (buscar (perfil->id) == nullptr)
        lista.push_back (std::move (*perfil));
}

const Perfil* Biblioteca::buscar (const juce::String& id) const
{
    for (const auto& p : lista)
        if (p.id == id)
            return &p;
    return nullptr;
}

std::vector<const Perfil*> Biblioteca::conRol (bool oyente) const
{
    std::vector<const Perfil*> resultado;
    for (const auto& p : lista)
        if (oyente ? p.rolOyente : p.rolEscucha)
            resultado.push_back (&p);

    std::sort (resultado.begin(), resultado.end(), [] (const Perfil* a, const Perfil* b)
    {
        if (a->categoria != b->categoria)
            return a->categoria < b->categoria;
        return a->nombre.compareNatural (b->nombre) < 0;
    });
    return resultado;
}
}
