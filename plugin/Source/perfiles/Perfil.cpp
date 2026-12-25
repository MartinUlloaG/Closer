#include "Perfil.h"
#include <algorithm>
#include <cmath>
#include "nucleo/Texto.h"

namespace simulador
{

namespace
{
    bool numeroValido (const juce::var& valor)
    {
        return (valor.isDouble() || valor.isInt() || valor.isInt64()) && std::isfinite ((double) valor);
    }

    std::optional<Curva> leerCurva (const juce::var& v, juce::String& error, const juce::String& nombre)
    {
        const auto* puntos = v["puntos"].getArray();
        if (puntos == nullptr || puntos->size() < 2 || puntos->size() > 65536)
        {
            error = nombre + ": se necesitan entre 2 y 65536 puntos [frecuencia_hz, nivel_db]"_t;
            return std::nullopt;
        }

        std::vector<PuntoCurva> lista;
        lista.reserve ((size_t) puntos->size());
        for (const auto& p : *puntos)
        {
            const auto* par = p.getArray();
            if (par == nullptr || par->size() != 2 || ! numeroValido ((*par)[0]) || ! numeroValido ((*par)[1]))
            {
                error = nombre + ": cada punto debe ser [frecuencia_hz, nivel_db]"_t;
                return std::nullopt;
            }
            const double hz = (double) (*par)[0];
            const double db = (double) (*par)[1];
            const bool ruido = nombre == "entorno.ruido.curva";
            if (db < (ruido ? 0 : -80) || db > (ruido ? 140 : 40))
            {
                error = nombre + " tiene un nivel en dB fuera de rango.";
                return std::nullopt;
            }
            if (hz < 10.0 || hz > 30000.0 || (! lista.empty() && hz <= lista.back().hz))
            {
                error = nombre + ": usa frecuencias ascendentes sin repetir, entre 10 y 30000 Hz"_t;
                return std::nullopt;
            }
            lista.push_back ({ hz, (double) (*par)[1] });
        }
        return Curva (std::move (lista));
    }

    float numero (const juce::var& v, float porDefecto)
    {
        return v.isVoid() ? porDefecto : (float) (double) v;
    }
}

Curva Perfil::respuestaFiltro (const Perfil* origen, const Perfil* escucha)
{
    const Curva curvaDispositivo = origen ? origen->curva : Curva {};
    Curva curvaEscucha = escucha ? escucha->curva : Curva {};
    const auto& puntosEscucha = curvaEscucha.puntos();
    const bool gravesPlanos = ! puntosEscucha.empty() && puntosEscucha.front().hz < 150.
        && std::all_of (puntosEscucha.begin(), puntosEscucha.end(), [] (const auto& p)
        {
            return p.hz >= 150. || std::abs (p.db) < 1.e-6;
        });
    if (escucha && escucha->categoria == "monitor" && ! gravesPlanos)
    {
        auto puntos = curvaEscucha.puntos();
        for (double hz : { 150., 200., 250., 300. })
            if (std::none_of (puntos.begin(), puntos.end(), [hz] (const auto& p) { return p.hz == hz; }))
                puntos.push_back ({ hz, curvaEscucha.dbEn (hz) });
        for (auto& p : puntos)
            p.db *= juce::jlimit (0., 1., (p.hz - 150.) / 150.);
        curvaEscucha = Curva (std::move (puntos));
    }

    auto diferencia = Curva::diferencia (curvaDispositivo, curvaEscucha).puntos();
    for (auto& p : diferencia)
        p.db = juce::jlimit (-80., 12., p.db);
    return Curva (std::move (diferencia));
}

Perfil Perfil::conVariante (const juce::String& idVariante) const
{
    Perfil copia = *this;
    for (const auto& v : variantes)
        if (v.id == idVariante && idVariante.isNotEmpty())
            copia.curva = v.curva;
    return copia;
}

std::optional<Perfil> Perfil::desdeJson (const juce::String& texto, juce::String& error)
{
    error = {};

    juce::var json;
    const auto resultado = juce::JSON::parse (texto, json);
    if (resultado.failed() || ! json.isObject())
    {
        error = "JSON inválido: "_t + resultado.getErrorMessage();
        return std::nullopt;
    }

    Perfil p;
    p.id = json["id"].toString();
    p.nombre = json["nombre"].toString();
    p.categoria = json["categoria"].toString();
    p.nivel = json["nivel"].toString();

    for (auto [campo, valor] : { std::pair { "id", &p.id }, { "nombre", &p.nombre },
                                 { "categoria", &p.categoria }, { "nivel", &p.nivel } })
    {
        if (valor->isEmpty())
        {
            error = juce::String ("falta el campo obligatorio '") + campo + "'";
            return std::nullopt;
        }
    }

    if (json["formato"].toString() != "1" || p.id.length() > 100
        || ! p.id.containsOnly ("abcdefghijklmnopqrstuvwxyz0123456789-")
        || p.id.startsWithChar ('-') || p.id.endsWithChar ('-') || p.id.contains ("--")
        || ! juce::StringArray { "telefono", "auto", "audifono", "monitor" }.contains (p.categoria)
        || ! juce::StringArray { "comunitario", "revisado", "verificado" }.contains (p.nivel))
    {
        error = "Formato, id, nivel o categoría de perfil incorrectos."_t;
        return std::nullopt;
    }

    p.notas = json["notas"].toString();
    p.marca = json["marca"].toString();
    p.subtipo = json["subtipo"].toString();
    p.fuenteTipo = json["fuente"]["tipo"].toString();
    p.fuenteUrl = json["fuente"]["url"].toString();
    p.licencia = json["fuente"]["licencia"].toString();
    p.equipoMedicion = json["medicion"]["equipo"].toString();

    if (const auto* roles = json["roles"].getArray())
    {
        p.rolOyente  = roles->contains ("oyente");
        p.rolEscucha = roles->contains ("escucha");
    }
    if (! p.rolOyente && ! p.rolEscucha)
    {
        error = "el perfil debe tener al menos un rol (oyente o escucha)";
        return std::nullopt;
    }

    if (! json.hasProperty ("curva"))
    {
        error = "falta el campo obligatorio 'curva'";
        return std::nullopt;
    }
    auto curva = leerCurva (json["curva"], error, "curva");
    if (! curva)
        return std::nullopt;
    p.curva = std::move (*curva);

    const auto& limites = json["limites"];
    p.mono = (bool) limites.getProperty ("mono", false);

    const auto& comp = limites["compresion"];
    if (comp.isObject())
    {
        Compresion c;
        c.umbralDb     = numero (comp["umbral_db"], 0.0f);
        c.ratio        = numero (comp["ratio"], 1.0f);
        c.ataqueMs     = numero (comp["ataque_ms"], c.ataqueMs);
        c.relajacionMs = numero (comp["relajacion_ms"], c.relajacionMs);
        if (! std::isfinite (c.umbralDb + c.ratio + c.ataqueMs + c.relajacionMs)
            || c.ratio < 1 || c.ratio > 1000 || c.umbralDb > 0 || c.umbralDb < -180
            || c.ataqueMs < 0 || c.relajacionMs < 0 || c.ataqueMs > 60000 || c.relajacionMs > 60000)
        {
            error = "Compresión fuera de rango."_t;
            return std::nullopt;
        }
        p.compresion = c;
    }

    const auto& ent = json["entorno"];
    if (ent.isObject())
    {
        Entorno e;
        e.ladoCercanoIzquierdo = ent["lado_cercano"].toString() != "derecho";
        e.retardoMs    = juce::jlimit (0.0f, 10.0f, numero (ent["retardo_lado_lejano_ms"], 0.0f));
        e.atenuacionDb = juce::jlimit (0.0f, 12.0f, numero (ent["atenuacion_lado_lejano_db"], 0.0f));
        if (ent["ruido"].isObject())
        {
            auto ruido = leerCurva (ent["ruido"]["curva"], error, "entorno.ruido.curva");
            if (! ruido)
                return std::nullopt;
            e.ruido = std::move (*ruido);
        }
        p.entorno = std::move (e);
    }

    if (const auto* variantes = json["variantes"].getArray())
    {
        juce::StringArray ids;
        for (int i = 0; i < variantes->size(); ++i)
        {
            const auto& v = (*variantes)[i];
            Variante variante;
            variante.id = v["id"].toString();
            variante.nombre = v["nombre"].toString();
            if (variante.id.isEmpty() || variante.nombre.isEmpty())
            {
                error = "variantes[" + juce::String (i) + "]: faltan id o nombre";
                return std::nullopt;
            }
            if (ids.contains (variante.id))
            {
                error = "Identificador de variante repetido.";
                return std::nullopt;
            }
            ids.add (variante.id);
            auto curvaVariante = leerCurva (v["curva"], error, "variantes[" + juce::String (i) + "].curva");
            if (! curvaVariante)
                return std::nullopt;
            variante.curva = std::move (*curvaVariante);
            p.variantes.push_back (std::move (variante));
        }
    }

    return p;
}
}
