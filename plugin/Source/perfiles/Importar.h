#pragma once
#include "Perfil.h"
#include "nucleo/Texto.h"
#include <cmath>
#include <sstream>
#include <locale>

namespace simulador
{
struct Medicion
{
    juce::String nombre, categoria;
    bool mono = false, oyente = true, escucha = false;
    juce::String equipo, autor;
};

inline bool leerNumero (juce::String entrada, double& valor)
{
    std::istringstream flujo (entrada.unquoted().trim().replaceCharacter (',', '.').toStdString());
    flujo.imbue (std::locale::classic());
    return (flujo >> valor) && flujo.eof() && std::isfinite (valor);
}

inline juce::Result convertirMedicion (const juce::String& texto, const Medicion& m, juce::String& json)
{
    using namespace juce;
    if (m.nombre.trim().isEmpty() || (! m.oyente && ! m.escucha))
        return Result::fail ("Indica el nombre y el uso de la medición."_t);
    std::vector<PuntoCurva> puntos;
    int indice = 0;
    for (auto linea : StringArray::fromLines (texto))
    {
        ++indice;
        linea = linea.trim().trimCharactersAtStart (String::charToString (0xfeff));
        if (linea.isEmpty() || linea.startsWithChar ('#') || linea.startsWithChar ('*') || linea.startsWith ("//"))
            continue;
        if (puntos.empty() && (linea.containsIgnoreCase ("freq") || linea.containsIgnoreCase ("frecuencia")
                                                         || linea.startsWithIgnoreCase ("hz")))
            continue;
        const String sep = linea.containsChar (';') ? ";" : linea.containsChar ('\t') ? "\t" :
                           linea.containsChar (',') ? "," : " ";
        auto celda = StringArray::fromTokens (linea, sep, "\"");
        celda.trim();
        if (sep == " ") celda.removeEmptyStrings();
        double hz = 0, db = 0;
        if (celda.size() < 2 || ! leerNumero (celda[0], hz) || ! leerNumero (celda[1], db)
            || hz <= 0 || db < -300 || db > 300)
            return Result::fail ("Revisa la línea "_t + String (indice) + ". Se esperan Hz y dB.");
        if (hz < 10 || hz > 30000)
            continue;
        if (! puntos.empty() && hz <= puntos.back().hz)
            return Result::fail ("Las frecuencias deben subir sin repetirse. Línea "_t + String (indice));
        puntos.push_back ({ hz, db });
    }
    if (puntos.size() < 10 || puntos.front().hz > 300 || puntos.back().hz < 3000)
        return Result::fail ("Faltan datos. Usa al menos 10 puntos que cubran de 300 Hz a 3 kHz."_t);

    const double inicio = puntos.front().hz, fin = puntos.back().hz;
    const Curva medida (std::move (puntos));
    double media = 0;
    for (int i = 0; i <= 96; ++i)
        media += medida.dbEn (300. * std::pow (10., i / 96.)) / 97.;
    Array<var> curva;
    const int bandas = (int) std::ceil (std::log2 (fin / inicio) * 24.);
    for (int i = 0; i <= bandas; ++i)
    {
        const auto hz = jlimit (inicio, fin, inicio * std::pow (fin / inicio, (double) i / bandas));
        double db = 0;
        for (int j = -2; j <= 2; ++j)
            db += medida.dbEn (hz * std::exp2 (j / 24.)) * .2;
        db -= media;
        if (db < -80. || db > 40.)
            return Result::fail ("La curva supera el rango de −80 a +40 dB. Revisa el archivo."_t);
        curva.add (var (Array<var> { hz, db }));
    }
    auto obj = JSON::parse (R"({"formato":"1","nivel":"comunitario","medicion":{"metodo":"Respuesta relativa suavizada a 1/6 de octava"},"limites":{},"fuente":{"tipo":"medicion-propia","licencia":"LicenseRef-Privado"},"autores":[{}],"curva":{"referencia":"otro"}})");
    auto* root = obj.getDynamicObject();
    root->setProperty ("nombre", m.nombre.trim().substring (0, 100));
    root->setProperty ("categoria", m.categoria);
    Array<var> roles;
    if (m.oyente) roles.add ("oyente");
    if (m.escucha) roles.add ("escucha");
    root->setProperty ("roles", roles);
    obj["curva"].getDynamicObject()->setProperty ("puntos", curva);
    obj["medicion"].getDynamicObject()->setProperty ("equipo", m.equipo.trim().isEmpty() ? "Sin especificar" : m.equipo);
    obj["limites"].getDynamicObject()->setProperty ("mono", m.mono);
    obj["autores"][0].getDynamicObject()->setProperty ("nombre", m.autor.trim().isEmpty() ? "Local" : m.autor);
    const auto id = String::toHexString (JSON::toString (obj, true).hashCode64());
    root->setProperty ("id", "local-" + id);
    json = JSON::toString (obj);
    return Result::ok();
}
}
