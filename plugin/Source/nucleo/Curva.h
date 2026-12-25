#pragma once

#include <vector>

namespace simulador
{

struct PuntoCurva
{
    double hz;
    double db;
};

class Curva
{
public:
    Curva() = default;
    explicit Curva (std::vector<PuntoCurva> puntos);

    bool vacia() const;
    double dbEn (double hz) const;
    Curva normalizadaEn (double hz) const;
    const std::vector<PuntoCurva>& puntos() const { return listaPuntos; }

    static Curva diferencia (const Curva& a, const Curva& b);

private:
    std::vector<PuntoCurva> listaPuntos;
};
}
