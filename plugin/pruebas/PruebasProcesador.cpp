#include <iostream>
#include <cstring>
#include "PluginProcessor.h"
#include "perfiles/Importar.h"

namespace
{
int comprobaciones = 0;

void verificar (bool ok, const juce::String& mensaje)
{
    ++comprobaciones;
    if (! ok)
        throw std::runtime_error (mensaje.toStdString());
}

void fijar (SimuladorAudioProcessor& p, const char* id, float valor)
{
    auto* parametro = p.parametros.getParameter (id);
    parametro->setValueNotifyingHost (parametro->convertTo0to1 (valor));
}

void probarPestanas (const juce::File& carpeta)
{
    SimuladorAudioProcessor p (carpeta);
    p.seleccionarEscucha ("estudio-cerrado");
    std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditorAndMakeActive());

    auto cambiar = [&] (const char* categoria, const char* id)
    {
        auto* boton = dynamic_cast<juce::TextButton*> (editor->findChildWithID (categoria));
        verificar (boton && boton->isEnabled() && boton->onClick, categoria);
        boton->onClick();
        verificar (boton->getToggleState() && p.idDispositivo() == id, id);
    };

    cambiar ("telefono", "movil-estereo");
    juce::ComboBox* variantes = nullptr;
    for (auto* hijo : editor->getChildren())
        if (hijo->getName() == "Variante")
            variantes = dynamic_cast<juce::ComboBox*> (hijo);
    verificar (variantes && variantes->isVisible() && variantes->getNumItems() > 1, "Variantes del celular");
    variantes->setSelectedItemIndex (1, juce::sendNotificationSync);
    verificar (p.idVariante() == "brillante", "Variante seleccionada");

    cambiar ("auto", "auto-generico-cavemove");
    verificar (! variantes->isVisible() && p.idVariante().isEmpty(), "Auto sin variantes");
    cambiar ("audifono", "boton-abierto");
    cambiar ("monitor", "campo-cercano");
    cambiar ("telefono", "movil-estereo");
    verificar (p.idVariante() == "brillante" && variantes->getSelectedItemIndex() == 1, "Restaurar variante");
    verificar (p.idEscucha() == "estudio-cerrado", "Conservar la escucha");
}

void probar (const juce::File& carpeta, double fs)
{
    SimuladorAudioProcessor p (carpeta);
    verificar (p.biblioteca().errores().isEmpty(), "Errores en el banco");
    verificar (p.biblioteca().perfiles().size() >= 8, "Banco sin conexión"_t);
    verificar (p.biblioteca().buscar ("movil-mono") != nullptr, "Perfil mono");
    verificar (p.biblioteca().buscar ("auto-generico-cavemove") != nullptr, "Perfil de auto");

    p.seleccionarDispositivo ("boton-abierto");
    p.seleccionarVariante ("suelto");
    p.seleccionarEscucha ("campo-cercano");
    fijar (p, "activo", 0);
    fijar (p, "ruidoNivel", -10.5f);
    fijar (p, "igualarVolumen", 0);
    juce::MemoryBlock estado;
    p.getStateInformation (estado);

    SimuladorAudioProcessor q (carpeta);
    q.setStateInformation (estado.getData(), (int) estado.getSize());
    verificar (q.idDispositivo() == "boton-abierto" && q.idVariante() == "suelto", "Variante");
    verificar (q.idEscucha() == "campo-cercano", "Escucha");
    verificar (q.parametros.getRawParameterValue ("activo")->load() == 0, "Bypass");
    verificar (q.parametros.getRawParameterValue ("ruidoNivel")->load() == -10.5f, "Nivel");
    verificar (q.parametros.getRawParameterValue ("igualarVolumen")->load() == 0, "Igualador");

    juce::MidiBuffer midi;
    q.prepareToPlay (fs, 256);
    for (int n : { 1, 31, 64, 128, 255, 256, 515, 1024 })
    {
        juce::AudioBuffer<float> b (2, n);
        for (int i = 0; i < n; ++i)
        {
            b.setSample (0, i, (i % 79 - 39) * .005f);
            b.setSample (1, i, (i % 31 - 15) * .001f);
        }
        const auto copia = b;
        q.processBlock (b, midi);
        for (int c = 0; c < 2; ++c)
            verificar (std::memcmp (b.getReadPointer (c), copia.getReadPointer (c), (size_t) n * sizeof (float)) == 0,
                       "El bypass modificó el audio"_t);
    }

    q.seleccionarDispositivo ("movil-mono");
    q.seleccionarEscucha ({});
    fijar (q, "activo", 1);
    q.prepareToPlay (fs, 128);
    juce::AudioBuffer<float> b (2, 513);
    b.clear();
    b.setSample (0, 300, .5f);
    q.processBlock (b, midi);
    verificar (b.getMagnitude (0, 513) > .001f, "Filtro silencioso");
    verificar (std::memcmp (b.getReadPointer (0), b.getReadPointer (1), 513 * sizeof (float)) == 0, "Suma mono");
    q.releaseResources();

    juce::String csv = "frecuencia_hz;db\n";
    juce::String txt = "* REW\n* Freq SPL Phase\n";
    for (int f : { 25, 50, 100, 150, 200, 500, 1000, 2000, 3000, 6000, 10000, 16000 })
    {
        csv << f << ";76,5\n";
        txt << f << " 76.5 -12\n";
    }
    simulador::Medicion m { "Equipo local", "monitor", false, false, true, "Mic", "Prueba" };
    juce::String json, alternativo, error;
    verificar (simulador::convertirMedicion (csv, m, json).wasOk(), "Importar CSV decimal");
    verificar (simulador::convertirMedicion (txt, m, alternativo).wasOk() && json == alternativo, "Importar REW");
    verificar (! simulador::convertirMedicion (csv + "200;33", m, alternativo).wasOk(), "Orden de frecuencias");
    verificar (! simulador::convertirMedicion ("NaN,0\n", m, alternativo).wasOk(), "NaN");
    auto importado = simulador::Perfil::desdeJson (json, error);
    verificar (importado.has_value(), error);
    verificar (std::abs (importado->curva.dbEn (1000)) < 0.0001, "Nivel de referencia");
    verificar (p.importar (json).wasOk(), "Instalar perfil");
    verificar (p.idEscucha() == importado->id, "Seleccionar el perfil importado");
    verificar (p.importar (json).wasOk(), "Importar dos veces la misma curva");
    verificar (p.importar (json.replace ("\r\n", "\n")).wasOk(), "Cambiar fin de línea"_t);
    verificar (! p.importar (json.replace ("Equipo local", "Cambio")).wasOk(), "No sobrescribir");
    q.recargarPerfiles();
    verificar (q.biblioteca().buscar (importado->id) != nullptr, "Reabrir perfil");
    std::cout << fs << " Hz OK\n";
}
}

int main()
{
    juce::ScopedJuceInitialiser_GUI entorno;
    struct CarpetaPrueba
    {
        juce::File raiz = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (juce::Uuid().toString());
        ~CarpetaPrueba() { raiz.deleteRecursively(); }
    } carpeta;
    try
    {
        probarPestanas (carpeta.raiz.getChildFile ("editor"));
        for (double sr : { 44100., 48000., 96000. })
            probar (carpeta.raiz.getChildFile (juce::String ((int) sr)), sr);
        std::cout << comprobaciones << " verificaciones del procesador OK\n";
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }
    return 0;
}
