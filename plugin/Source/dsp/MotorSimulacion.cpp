#include "MotorSimulacion.h"
#include "nucleo/DisenoFiltro.h"

#include <cmath>

namespace simulador
{

void MotorSimulacion::prepare (const juce::dsp::ProcessSpec& spec)
{
    std::lock_guard<std::mutex> lock (candado);
    specActual = spec;

    compresor.prepare (spec);
    posicion.prepare (spec);
    igualador.prepare (spec);

    copiaReferencia.setSize ((int) spec.numChannels, (int) spec.maximumBlockSize);
    bufferRuido.setSize ((int) spec.numChannels, (int) spec.maximumBlockSize);

    actualizarFiltros();
    adoptarFiltros();
    filtro.prepare (spec);
    filtroRuido.prepare (spec);
}

void MotorSimulacion::reset()
{
    filtro.reset();
    filtroRuido.reset();
    compresor.reset();
    posicion.reset();
    igualador.reset();
}

void MotorSimulacion::configurar (const Perfil* dispositivo, const Perfil* escucha)
{
    std::lock_guard<std::mutex> lock (candado);
    dispositivoActual = dispositivo != nullptr ? std::optional<Perfil> (*dispositivo) : std::nullopt;
    escuchaActual     = escucha     != nullptr ? std::optional<Perfil> (*escucha)     : std::nullopt;
    actualizarFiltros();
}

void MotorSimulacion::actualizarFiltros()
{
    esMono.store (dispositivoActual && dispositivoActual->mono);

    const bool conCompresion = dispositivoActual && dispositivoActual->compresion.has_value();
    if (conCompresion)
    {
        const auto& c = *dispositivoActual->compresion;
        compUmbral.store (c.umbralDb);
        compRatio.store (juce::jmax (1.0f, c.ratio));
        compAtaque.store (c.ataqueMs);
        compRelajacion.store (c.relajacionMs);
    }
    usaCompresor.store (conCompresion);

    const bool conEntorno = dispositivoActual && dispositivoActual->entorno.has_value();
    if (conEntorno)
    {
        const auto& e = *dispositivoActual->entorno;
        posicion.configurar (e.ladoCercanoIzquierdo, e.retardoMs, e.atenuacionDb);
    }
    esAuto.store (conEntorno);
    const bool conRuido = conEntorno && ! dispositivoActual->entorno->ruido.vacia();
    tieneRuido.store (conRuido);

    const double fs = specActual.sampleRate;
    if (fs <= 0.0)
        return;

    const auto curva = Perfil::respuestaFiltro (dispositivoActual ? &*dispositivoActual : nullptr,
                                                escuchaActual ? &*escuchaActual : nullptr);
    auto principal = disenarFaseMinima (curva, fs, largoFiltro);
    juce::AudioBuffer<float> ruidoDisenado;
    largoFiltroEsperado.store (largoFiltro);

    if (conRuido)
    {
        auto ir = disenarFaseMinima (dispositivoActual->entorno->ruido.normalizadaEn (1000.0), fs, largoFiltro);

        double energia = 0.0;
        for (int i = 0; i < ir.getNumSamples(); ++i)
            energia += (double) ir.getSample (0, i) * ir.getSample (0, i);
        const double rmsFiltrado = std::sqrt (energia / 3.0);
        gananciaRuidoBase.store ((float) (juce::Decibels::decibelsToGain ((double) nivelRuidoReferenciaDbfs)
                                          / juce::jmax (rmsFiltrado, 1e-12)));

        ruidoDisenado = std::move (ir);
        largoRuidoEsperado.store (largoFiltro);
    }
    const juce::SpinLock::ScopedLockType lock (intercambio);
    pendiente = std::move (principal);
    pendienteRuido = std::move (ruidoDisenado);
}

void MotorSimulacion::adoptarFiltros()
{
    const juce::SpinLock::ScopedTryLockType lock (intercambio);
    if (! lock.isLocked() || pendiente.getNumSamples() == 0)
        return;
    auto cargar = [this] (auto& convolucion, auto& datos)
    {
        convolucion.loadImpulseResponse (std::move (datos), specActual.sampleRate,
            juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::no,
            juce::dsp::Convolution::Normalise::no);
    };
    cargar (filtro, pendiente);
    if (pendienteRuido.getNumSamples() != 0)
        cargar (filtroRuido, pendienteRuido);
}

bool MotorSimulacion::listo() const
{
    if (filtro.getCurrentIRSize() != largoFiltroEsperado.load())
        return false;
    if (tieneRuido.load() && ruidoActivo.load() && filtroRuido.getCurrentIRSize() != largoRuidoEsperado.load())
        return false;
    return true;
}

void MotorSimulacion::process (juce::dsp::AudioBlock<float>& bloque)
{
    adoptarFiltros();
    if (! estaActivo.load())
        return;

    const auto n = bloque.getNumSamples();
    const auto canales = juce::jmin (bloque.getNumChannels(), (size_t) copiaReferencia.getNumChannels());
    const auto capacidad = (size_t) copiaReferencia.getNumSamples();
    if (n == 0 || canales == 0 || capacidad == 0)
        return;

    if (n > capacidad)
    {
        for (size_t inicio = 0; inicio < n; inicio += capacidad)
        {
            auto parte = bloque.getSubBlock (inicio, std::min (capacidad, n - inicio));
            process (parte);
        }
        return;
    }

    auto audio = bloque.getSubsetChannelBlock (0, canales);

    auto referencia = juce::dsp::AudioBlock<float> (copiaReferencia).getSubBlock (0, n).getSubsetChannelBlock (0, canales);
    referencia.copyFrom (audio);

    if (esMono.load())
        sumarAMono (audio);

    juce::dsp::ProcessContextReplacing<float> contexto (audio);

    if (usaCompresor.load())
    {
        compresor.setThreshold (compUmbral.load());
        compresor.setRatio (compRatio.load());
        compresor.setAttack (compAtaque.load());
        compresor.setRelease (compRelajacion.load());
        compresor.process (contexto);
    }

    filtro.process (contexto);

    const bool autoActivo = esAuto.load();
    if (autoActivo && posicionActiva.load())
        posicion.process (audio);

    igualador.process (juce::dsp::AudioBlock<const float> (referencia), audio);

    if (autoActivo && tieneRuido.load() && ruidoActivo.load())
    {
        auto ruido = juce::dsp::AudioBlock<float> (bufferRuido).getSubBlock (0, n).getSubsetChannelBlock (0, canales);
        for (size_t c = 0; c < canales; ++c)
        {
            auto* datos = ruido.getChannelPointer (c);
            for (size_t i = 0; i < n; ++i)
                datos[i] = aleatorio.nextFloat() * 2.0f - 1.0f;
        }
        juce::dsp::ProcessContextReplacing<float> contextoRuido (ruido);
        filtroRuido.process (contextoRuido);
        ruido.multiplyBy (gananciaRuidoBase.load() * juce::Decibels::decibelsToGain (ruidoNivelDb.load()));
        audio.add (ruido);
    }
}
}
