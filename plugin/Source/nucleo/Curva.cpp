#include "Curva.h"

#include <algorithm>
#include <cmath>

namespace simulador
{

Curva::Curva (std::vector<PuntoCurva> puntos) : listaPuntos (std::move (puntos))
{
    std::sort (listaPuntos.begin(), listaPuntos.end(),
               [] (const PuntoCurva& a, const PuntoCurva& b) { return a.hz < b.hz; });
}

bool Curva::vacia() const { return listaPuntos.empty(); }

double Curva::dbEn (double hz) const
{
    if (listaPuntos.empty())
        return 0.0;

    if (hz <= listaPuntos.front().hz) return listaPuntos.front().db;
    if (hz >= listaPuntos.back().hz)  return listaPuntos.back().db;

    auto siguiente = std::lower_bound (listaPuntos.begin(), listaPuntos.end(), hz,
                                       [] (const PuntoCurva& p, double f) { return p.hz < f; });
    auto anterior = std::prev (siguiente);

    const double t = (std::log10 (hz) - std::log10 (anterior->hz))
                   / (std::log10 (siguiente->hz) - std::log10 (anterior->hz));
    return anterior->db + t * (siguiente->db - anterior->db);
}

Curva Curva::normalizadaEn (double hz) const
{
    const double referencia = dbEn (hz);
    auto puntos = listaPuntos;
    for (auto& p : puntos)
        p.db -= referencia;
    return Curva (std::move (puntos));
}

Curva Curva::diferencia (const Curva& a, const Curva& b)
{
    std::vector<double> frecuencias;
    for (const auto& p : a.listaPuntos) frecuencias.push_back (p.hz);
    for (const auto& p : b.listaPuntos) frecuencias.push_back (p.hz);
    std::sort (frecuencias.begin(), frecuencias.end());
    frecuencias.erase (std::unique (frecuencias.begin(), frecuencias.end()), frecuencias.end());

    std::vector<PuntoCurva> puntos;
    puntos.reserve (frecuencias.size());
    for (double hz : frecuencias)
        puntos.push_back ({ hz, a.dbEn (hz) - b.dbEn (hz) });
    return Curva (std::move (puntos));
}
}
