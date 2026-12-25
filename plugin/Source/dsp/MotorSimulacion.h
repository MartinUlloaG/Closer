#pragma once

#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <mutex>
#include <optional>
#include "Etapas.h"
#include "perfiles/Perfil.h"

namespace simulador
{

class MotorSimulacion
{
public:
    static constexpr int largoFiltro = 4096;

    static constexpr float nivelRuidoReferenciaDbfs = -24.0f;

    void prepare (const juce::dsp::ProcessSpec& spec);
    void reset();

    void configurar (const Perfil* dispositivo, const Perfil* escucha);

    void setActivo (bool activo)                { estaActivo.store (activo); }
    void setIgualarVolumen (bool igualar)       { igualador.setActivo (igualar); }
    void setPosicionConductor (bool activa)     { posicionActiva.store (activa); }
    void setRuido (bool activo, float nivelDb)  { ruidoActivo.store (activo); ruidoNivelDb.store (nivelDb); }

    void process (juce::dsp::AudioBlock<float>& bloque);

    bool listo() const;

private:
    void actualizarFiltros();

    std::mutex candado;
    std::optional<Perfil> dispositivoActual, escuchaActual;
    juce::dsp::ProcessSpec specActual { 0.0, 0, 0 };

    juce::SpinLock intercambio;
    juce::AudioBuffer<float> pendiente, pendienteRuido;
    void adoptarFiltros();
    juce::dsp::Convolution filtro, filtroRuido;
    juce::dsp::Compressor<float> compresor;
    PosicionConductor posicion;
    IgualadorVolumen igualador;
    juce::AudioBuffer<float> copiaReferencia, bufferRuido;
    juce::Random aleatorio { 1234 };

    std::atomic<bool> estaActivo { true };
    std::atomic<bool> esMono { false };
    std::atomic<bool> usaCompresor { false };
    std::atomic<float> compUmbral { 0.0f }, compRatio { 1.0f }, compAtaque { 5.0f }, compRelajacion { 100.0f };
    std::atomic<bool> esAuto { false };
    std::atomic<bool> posicionActiva { true };
    std::atomic<bool> tieneRuido { false };
    std::atomic<bool> ruidoActivo { false };
    std::atomic<float> ruidoNivelDb { 0.0f };
    std::atomic<float> gananciaRuidoBase { 0.0f };
    std::atomic<int> largoFiltroEsperado { 0 };
    std::atomic<int> largoRuidoEsperado { 0 };
};
}
