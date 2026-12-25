#include "PluginProcessor.h"
#include <Banco.h>
#include "ui/EditorSimulador.h"
#include "nucleo/Texto.h"

namespace
{
    const juce::Identifier propDispositivo ("dispositivo");
    const juce::Identifier propEscucha ("escucha");
    const juce::Identifier propVariante ("variante");
}

SimuladorAudioProcessor::SimuladorAudioProcessor (juce::File directorio)
    : AudioProcessor (BusesProperties()
                        .withInput  ("Entrada", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Salida",  juce::AudioChannelSet::stereo(), true)),
      parametros (*this, nullptr, "PARAMETROS", crearParametros()), directorioPrueba (std::move (directorio))
{
    paramActivo      = parametros.getRawParameterValue ("activo");
    paramIgualar     = parametros.getRawParameterValue ("igualarVolumen");
    paramPosicion    = parametros.getRawParameterValue ("posicionConductor");
    paramRuidoActivo = parametros.getRawParameterValue ("ruidoActivo");
    paramRuidoNivel  = parametros.getRawParameterValue ("ruidoNivel");

    parametros.state.setProperty (propDispositivo, "auto-generico-cavemove", nullptr);
    recargarPerfiles();
}

SimuladorAudioProcessor::~SimuladorAudioProcessor()
{
    hiloDescargas.removeAllJobs (true, 30000);
}

juce::String SimuladorAudioProcessor::urlPerfiles()
{
   #ifdef SIMULADOR_URL_PERFILES
    return SIMULADOR_URL_PERFILES;
   #else
    return {};
   #endif
}

juce::File SimuladorAudioProcessor::carpetaRepositorio()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("SimuladorSalida").getChildFile ("perfiles").getChildFile ("repositorio");
}

void SimuladorAudioProcessor::actualizarPerfiles()
{
    if (actualizando)
        return;

    if (urlPerfiles().isEmpty())
    {
        recargarPerfiles();
        textoEstadoPerfiles = "Perfiles locales recargados (no hay repositorio configurado para descargar)."_t;
        sendChangeMessage();
        return;
    }

    actualizando = true;
    textoEstadoPerfiles = "Descargando perfiles..."_t;
    sendChangeMessage();

    hiloDescargas.addJob ([referencia = juce::WeakReference<SimuladorAudioProcessor> (this),
                           url = urlPerfiles(), destino = carpetaRepositorio()]
    {
        auto resultado = simulador::actualizarPerfiles (url, destino, simulador::descargadorHttp());
        juce::MessageManager::callAsync ([referencia, resultado]
        {
            if (auto* procesador = referencia.get())
                procesador->terminarActualizacion (resultado);
        });
    });
}

void SimuladorAudioProcessor::terminarActualizacion (const simulador::ResultadoActualizacion& r)
{
    actualizando = false;
    recargarPerfiles();
    if (r.ok)
        textoEstadoPerfiles = juce::String (r.descargados) + " perfiles descargados del repositorio"_t
                            + (r.errores.isEmpty() ? juce::String (".") : ", " + juce::String (r.errores.size()) + " omitidos."_t);
    else
        textoEstadoPerfiles = r.errores.isEmpty() ? "No se pudo actualizar."_t : r.errores[0];
    sendChangeMessage();
}

juce::AudioProcessorValueTreeState::ParameterLayout SimuladorAudioProcessor::crearParametros()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "activo", 1 }, "Activo", true));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "igualarVolumen", 1 }, "Igualar volumen", true));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "posicionConductor", 1 }, "Posicion del conductor", true));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "ruidoActivo", 1 }, "Ruido de ruta", false));
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "ruidoNivel", 1 }, "Nivel del ruido (dB)",
        juce::NormalisableRange<float> (-30.0f, 6.0f, 0.5f), 0.0f));
    return layout;
}

juce::Array<juce::File> SimuladorAudioProcessor::carpetasPerfiles() const
{
    juce::Array<juce::File> carpetas;
    if (directorioPrueba != juce::File())
        return { directorioPrueba };
    carpetas.add (juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                      .getChildFile ("SimuladorSalida").getChildFile ("perfiles"));
   #ifdef SIMULADOR_RUTA_PERFILES_DEV

    carpetas.add (juce::File (SIMULADOR_RUTA_PERFILES_DEV));
   #endif
    return carpetas;
}

juce::Result SimuladorAudioProcessor::importar (const juce::String& contenido)
{
    juce::String error;
    auto perfil = simulador::Perfil::desdeJson (contenido, error);
    if (! perfil)
        return juce::Result::fail (error);
    auto archivo = misPerfiles().getChildFile (perfil->id + ".json");
    if (bibliotecaPerfiles.buscar (perfil->id) != nullptr || archivo.exists())
    {
        if (! archivo.existsAsFile() || archivo.loadFileAsString().replace ("\r\n", "\n").trim() != contenido.replace ("\r\n", "\n").trim())
            return juce::Result::fail ("Este identificador ya existe. Usa otro nombre o id.");
    }
    else if (! misPerfiles().createDirectory() || ! archivo.replaceWithText (contenido, false, false, "\n"))
        return juce::Result::fail ("No se pudo escribir el perfil local.");
    recargarPerfiles();
    if (perfil->rolOyente)
        seleccionarDispositivo (perfil->id);
    else
        seleccionarEscucha (perfil->id);
    textoEstadoPerfiles = "Guardado en este equipo · "_t + perfil->nombre;
    sendChangeMessage();
    return juce::Result::ok();
}

void SimuladorAudioProcessor::recargarPerfiles()
{
    bibliotecaPerfiles.cargarDesde (carpetasPerfiles());
    for (int i = 0; i < DatosPerfiles::namedResourceListSize; ++i)
    {
        int bytes = 0;
        auto* data = DatosPerfiles::getNamedResource (DatosPerfiles::namedResourceList[i], bytes);
        if (data != nullptr)
            bibliotecaPerfiles.incluir (juce::String::fromUTF8 (data, bytes));
    }
   #if JUCE_DEBUG
    for (const auto& error : bibliotecaPerfiles.errores())
        DBG ("Perfil ignorado: " << error);
   #endif
    aplicarSeleccion();
}

juce::String SimuladorAudioProcessor::idDispositivo() const { return parametros.state.getProperty (propDispositivo).toString(); }
juce::String SimuladorAudioProcessor::idEscucha() const     { return parametros.state.getProperty (propEscucha).toString(); }
juce::String SimuladorAudioProcessor::idVariante() const    { return parametros.state.getProperty (propVariante).toString(); }

void SimuladorAudioProcessor::seleccionarDispositivo (const juce::String& id)
{
    parametros.state.setProperty (propDispositivo, id, nullptr);
    parametros.state.setProperty (propVariante, juce::String(), nullptr);
    aplicarSeleccion();
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void SimuladorAudioProcessor::seleccionarVariante (const juce::String& id)
{
    parametros.state.setProperty (propVariante, id, nullptr);
    aplicarSeleccion();
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void SimuladorAudioProcessor::seleccionarEscucha (const juce::String& id)
{
    parametros.state.setProperty (propEscucha, id, nullptr);
    aplicarSeleccion();
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void SimuladorAudioProcessor::aplicarSeleccion()
{
    std::optional<simulador::Perfil> dispositivo;
    if (const auto* p = bibliotecaPerfiles.buscar (idDispositivo()))
        dispositivo = p->conVariante (idVariante());
    const auto* escucha = bibliotecaPerfiles.buscar (idEscucha());
    const auto* origen = dispositivo && dispositivo->rolOyente ? &*dispositivo : nullptr;
    const auto* referencia = escucha && escucha->rolEscucha ? escucha : nullptr;
    motor.configurar (origen, referencia);
    haySeleccion.store (origen != nullptr || referencia != nullptr);
}

bool SimuladorAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto salida = layouts.getMainOutputChannelSet();
    if (salida != juce::AudioChannelSet::stereo() && salida != juce::AudioChannelSet::mono())
        return false;
    return layouts.getMainInputChannelSet() == salida;
}

void SimuladorAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    motor.prepare ({ sampleRate, (juce::uint32) juce::jmax (1, samplesPerBlock), (juce::uint32) getTotalNumOutputChannels() });
}

void SimuladorAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals sinDenormales;

    for (int canal = getTotalNumInputChannels(); canal < getTotalNumOutputChannels(); ++canal)
        buffer.clear (canal, 0, buffer.getNumSamples());

    motor.setActivo (haySeleccion.load() && paramActivo->load() > 0.5f);
    motor.setIgualarVolumen (paramIgualar->load() > 0.5f);
    motor.setPosicionConductor (paramPosicion->load() > 0.5f);
    motor.setRuido (paramRuidoActivo->load() > 0.5f, paramRuidoNivel->load());

    juce::dsp::AudioBlock<float> bloque (buffer);
    motor.process (bloque);
}

juce::AudioProcessorEditor* SimuladorAudioProcessor::createEditor()
{
    return new EditorSimulador (*this);
}

void SimuladorAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parametros.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void SimuladorAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (! xml->hasTagName ("PARAMETROS"))
            return;
        parametros.replaceState (juce::ValueTree::fromXml (*xml));
        aplicarSeleccion();
        sendChangeMessage();
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SimuladorAudioProcessor();
}
