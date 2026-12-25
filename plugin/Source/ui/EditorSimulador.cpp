#include "EditorSimulador.h"
#include "PluginProcessor.h"
#include "perfiles/Importar.h"
#include "nucleo/Texto.h"
#include <algorithm>
#include <cmath>

namespace
{
    const juce::Colour tinta { 0xff101010 }, borde { 0xff171717 }, acento { 0xffcd7007 };
    const juce::Colour gris { 0xff99999b }, campo { 0xffbdbdbf }, papel { 0xffe6dfca };
    const juce::Colour cabecera { 0xff3b3b3c }, claro { 0xffdddddf };
    constexpr int ancho = 908, alto = 434, division = 484;

    struct Categoria
    {
        const char* id;
        juce::String nombre;
        const char* inicial;
    };

    const std::array<Categoria, 4> categorias {{
        { "auto",     "Auto",         "auto-generico-cavemove" },
        { "telefono", "Celular",      "movil-estereo" },
        { "audifono", "Audífonos"_t, "boton-abierto" },
        { "monitor",  "Monitores",    "campo-cercano" }
    }};

    juce::Font fuente (float tamano, bool negrita = false)
    {
        auto opciones = juce::FontOptions (tamano, negrita ? juce::Font::bold : juce::Font::plain);
       #if JUCE_WINDOWS
        opciones = opciones.withName ("Segoe UI");
        if (negrita) opciones = opciones.withStyle ("Semibold");
       #endif
        return juce::Font (opciones);
    }

    juce::String idElegido (const juce::ComboBox& combo, const juce::StringArray& ids)
    {
        const auto i = combo.getSelectedId() - 2;
        return juce::isPositiveAndBelow (i, ids.size()) ? ids[i] : juce::String();
    }

    class EstiloCompacto final : public juce::LookAndFeel_V4
    {
    public:
        EstiloCompacto()
        {
            setColour (juce::ComboBox::textColourId, tinta);
            setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xffededed));
            setColour (juce::PopupMenu::textColourId, tinta);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, cabecera);
            setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
            setColour (juce::PopupMenu::headerTextColourId, cabecera);
            setColour (juce::Slider::textBoxTextColourId, tinta);
            setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& boton, const juce::Colour&,
                                   bool sobre, bool pulsado) override
        {
            auto color = boton.getToggleState() ? papel : juce::Colour (0xffa9a9ab);
            g.fillAll (pulsado ? color.darker (.14f) : sobre ? color.brighter (.13f) : color);
            g.setColour (boton.hasKeyboardFocus (false) ? acento : borde);
            g.drawRect (boton.getLocalBounds());
        }

        void drawButtonText (juce::Graphics& g, juce::TextButton& boton, bool, bool) override
        {
            const bool esPestana = boton.getRadioGroupId() != 0;
            const auto letra = fuente (esPestana ? 25.0f : 21.5f);
            auto r = boton.getLocalBounds().reduced (5, 0);
            g.setFont (letra);
            if (esPestana && boton.getToggleState())
            {
                const int w = juce::roundToInt (juce::GlyphArrangement::getStringWidth (letra, boton.getButtonText()));
                g.setColour (acento);
                g.fillRect (r.getCentreX() - w / 2 - 16, r.getCentreY() - 5, 11, 11);
                r.translate (5, 0);
            }
            g.setColour (boton.isEnabled() ? tinta : cabecera);
            g.drawText (boton.getButtonText(), r, juce::Justification::centred);
        }

        void drawToggleButton (juce::Graphics& g, juce::ToggleButton& boton, bool sobre, bool pulsado) override
        {
            const int y = boton.getHeight() / 2 - 11;
            g.setColour (pulsado ? gris : sobre ? claro : campo);
            g.fillRect (0, y, 22, 22);
            g.setColour (boton.hasKeyboardFocus (false) ? acento : borde);
            g.drawRect (0, y, 22, 22);
            if (boton.getToggleState() && boton.isEnabled())
            {
                if (boton.getComponentID() == "activo")
                {
                    g.setColour (acento);
                    g.fillRect (6, y + 6, 10, 10);
                }
                else
                {
                    juce::Path marca;
                    marca.startNewSubPath (5, (float) y + 11);
                    marca.lineTo (9, (float) y + 15);
                    marca.lineTo (17, (float) y + 6);
                    g.setColour (tinta);
                    g.strokePath (marca, juce::PathStrokeType (3));
                }
            }
            g.setColour (boton.isEnabled() ? tinta : juce::Colour (0xff505052));
            g.setFont (fuente (22, true));
            g.drawText (boton.getButtonText(), boton.getLocalBounds().withTrimmedLeft (35),
                        juce::Justification::centredLeft);
        }

        juce::Font getComboBoxFont (juce::ComboBox&) override { return fuente (21); }

        void positionComboBoxText (juce::ComboBox& caja, juce::Label& texto) override
        {
            texto.setBounds (6, 1, caja.getWidth() - 28, caja.getHeight() - 2);
            texto.setFont (getComboBoxFont (caja));
        }

        void drawComboBox (juce::Graphics& g, int w, int h, bool pulsado, int, int, int, int,
                           juce::ComboBox& caja) override
        {
            g.fillAll (pulsado ? gris : caja.isMouseOver (true) ? campo.brighter (.10f) : campo);
            g.setColour (caja.hasKeyboardFocus (true) ? acento : borde);
            g.drawRect (0, 0, w, h);
            juce::Path flecha;
            const auto x = (float) w - 15, y = h * .5f;
            flecha.addTriangle (x - 5, y - 3, x + 5, y - 3, x, y + 3);
            g.setColour (tinta);
            g.fillPath (flecha);
        }

        int getSliderThumbRadius (juce::Slider&) override { return 7; }

        void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                               juce::Slider::SliderStyle, juce::Slider& control) override
        {
            const int centro = y + h / 2, punto = juce::roundToInt (pos);
            juce::Rectangle<int> carril (x - 6, centro - 4, w + 12, 8);
            g.setColour (campo);
            g.fillRect (carril);
            g.setColour (cabecera);
            g.fillRect (carril.withRight (punto));
            g.setColour (borde);
            g.drawRect (carril);
            juce::Rectangle<int> cursor (punto - 7, centro - 10, 15, 20);
            g.setColour (control.isMouseOverOrDragging() && control.isEnabled() ? papel : claro);
            g.fillRect (cursor);
            g.setColour (control.hasKeyboardFocus (true) ? acento : borde);
            g.drawRect (cursor);
        }

        juce::Label* createSliderTextBox (juce::Slider& control) override
        {
            auto* texto = juce::LookAndFeel_V4::createSliderTextBox (control);
            texto->setFont (fuente (20.5f));
            texto->setBorderSize (juce::BorderSize<int>());
            texto->setColour (juce::TextEditor::backgroundColourId, campo);
            texto->setJustificationType (juce::Justification::centredRight);
            return texto;
        }
    };
}

EditorSimulador::EditorSimulador (SimuladorAudioProcessor& p)
    : AudioProcessorEditor (&p), procesador (p), estilo (std::make_unique<EstiloCompacto>())
{
    setLookAndFeel (estilo.get());
    for (size_t i = 0; i < pestanas.size(); ++i)
    {
        auto& tab = pestanas[i];
        tab.setButtonText (categorias[i].nombre);
        tab.setComponentID (categorias[i].id);
        tab.setRadioGroupId (1);
        tab.onClick = [this, i] { elegirCategoria (i); };
        addAndMakeVisible (tab);
    }

    botonImportar.setButtonText ("Importar medición"_t);
    botonImportar.onClick = [this] { abrirArchivo(); };
    botonCarpeta.setButtonText ("Mis perfiles");
    botonCarpeta.onClick = [this]
    {
        auto carpeta = procesador.misPerfiles();
        const auto resultado = carpeta.createDirectory();
        if (resultado.wasOk()) carpeta.revealToUser();
        else mostrarResultado (resultado);
    };
    addAndMakeVisible (botonImportar);
    addAndMakeVisible (botonCarpeta);

    selectorDispositivo.setName ("Simular en");
    selectorVariante.setName ("Variante");
    selectorEscucha.setName ("Escucho con");
    selectorEscucha.setTooltip ("Equipo de escucha que se va a compensar.");
    addAndMakeVisible (selectorDispositivo);
    addChildComponent (selectorVariante);
    addAndMakeVisible (selectorEscucha);
    selectorDispositivo.onChange = [this]
    {
        procesador.seleccionarDispositivo (idElegido (selectorDispositivo, idsDispositivo));
        llenarSelectores();
    };
    selectorVariante.onChange = [this]
    {
        procesador.seleccionarVariante (idElegido (selectorVariante, idsVariante));
        actualizarInfo();
    };
    selectorEscucha.onChange = [this]
    {
        procesador.seleccionarEscucha (idElegido (selectorEscucha, idsEscucha));
        actualizarInfo();
    };

    botonActivo.setComponentID ("activo");
    botonActivo.setButtonText ("Simulación activa"_t);
    botonIgualar.setButtonText ("Igualar volumen"_t);
    botonPosicion.setButtonText ("Asiento del conductor"_t);
    botonRuido.setButtonText ("Ruido de ruta"_t);
    for (auto* b : { &botonActivo, &botonIgualar, &botonPosicion, &botonRuido })
        addAndMakeVisible (*b);

    addAndMakeVisible (nivelRuido);
    nivelRuido.setName ("Nivel del ruido");
    nivelRuido.setSliderStyle (juce::Slider::LinearHorizontal);
    nivelRuido.setTextBoxStyle (juce::Slider::TextBoxRight, false, 65, 28);
    nivelRuido.setTextValueSuffix (" dB");

    botonActualizar.setButtonText ("Actualizar perfiles"_t);
    botonActualizar.setTooltip (SimuladorAudioProcessor::urlPerfiles().isEmpty()
                                    ? "Vuelve a leer los perfiles de tu equipo."_t
                                    : "Descarga los perfiles públicos del repositorio y vuelve a leer los de tu equipo."_t);
    botonActualizar.onClick = [this] { procesador.actualizarPerfiles(); };
    addAndMakeVisible (botonActualizar);

    estado.setJustificationType (juce::Justification::centredLeft);
    estado.setFont (fuente (14));
    estado.setColour (juce::Label::textColourId, tinta);
    addAndMakeVisible (estado);

    auto& apvts = procesador.parametros;
    adjActivo     = std::make_unique<AdjuntoBoton>  (apvts, "activo", botonActivo);
    adjIgualar    = std::make_unique<AdjuntoBoton>  (apvts, "igualarVolumen", botonIgualar);
    adjPosicion   = std::make_unique<AdjuntoBoton>  (apvts, "posicionConductor", botonPosicion);
    adjRuido      = std::make_unique<AdjuntoBoton>  (apvts, "ruidoActivo", botonRuido);
    adjNivelRuido = std::make_unique<AdjuntoSlider> (apvts, "ruidoNivel", nivelRuido);

    nivelRuido.textFromValueFunction = [] (double v)
    {
        return juce::String (v, v == std::floor (v) ? 0 : 1);
    };
    nivelRuido.updateText();

    activoDibujado = botonActivo.getToggleState();
    setSize (ancho, alto);
    llenarSelectores();
    procesador.addChangeListener (this);
    startTimerHz (10);
}

EditorSimulador::~EditorSimulador()
{
    procesador.removeChangeListener (this);
    stopTimer();
    setLookAndFeel (nullptr);
}

void EditorSimulador::changeListenerCallback (juce::ChangeBroadcaster*)
{
    llenarSelectores();
}

void EditorSimulador::elegirCategoria (size_t indice)
{
    const auto& bib = procesador.biblioteca();
    const auto& categoria = categorias[indice];
    const auto* perfil = bib.buscar (ultimosPerfiles[indice]);
    if (! perfil || ! perfil->rolOyente || perfil->categoria != categoria.id)
        perfil = bib.buscar (categoria.inicial);
    if (! perfil || ! perfil->rolOyente || perfil->categoria != categoria.id)
    {
        perfil = nullptr;
        for (const auto* candidato : bib.conRol (true))
            if (candidato->categoria == categoria.id)
            {
                perfil = candidato;
                break;
            }
    }
    if (perfil == nullptr || procesador.idDispositivo() == perfil->id)
        return;

    procesador.seleccionarDispositivo (perfil->id);
    if (perfil->id == ultimosPerfiles[indice])
        for (const auto& variante : perfil->variantes)
            if (variante.id == ultimasVariantes[indice])
                procesador.seleccionarVariante (variante.id);
    llenarSelectores();
}

void EditorSimulador::llenarSelectores()
{
    const auto& bib = procesador.biblioteca();
    const auto* actual = bib.buscar (procesador.idDispositivo());
    const auto dispositivos = bib.conRol (true);
    juce::String filtro;
    for (size_t i = 0; i < pestanas.size(); ++i)
    {
        const auto& categoria = categorias[i];
        const bool activa = actual && actual->rolOyente && actual->categoria == categoria.id;
        pestanas[i].setToggleState (activa, juce::dontSendNotification);
        pestanas[i].setEnabled (std::any_of (dispositivos.begin(), dispositivos.end(),
            [&categoria] (const auto* perfil) { return perfil->categoria == categoria.id; }));
        if (activa)
        {
            filtro = categoria.id;
            ultimosPerfiles[i] = actual->id;
        }
    }

    auto llenar = [] (juce::ComboBox& combo, juce::StringArray& ids, const std::vector<const simulador::Perfil*>& perfiles,
                      const juce::String& grupo, const juce::String& neutro, const juce::String& elegido)
    {
        combo.clear (juce::dontSendNotification);
        ids.clear();
        combo.addItem (neutro, 1);
        for (const auto* perfil : perfiles)
        {
            if (grupo.isNotEmpty() && perfil->categoria != grupo)
                continue;
            auto nombre = perfil->nombre;
            if (perfil->id == "auto-generico-cavemove")
                nombre = "Auto";
            else if (grupo.isNotEmpty() && perfil->fuenteTipo == "modelo" && nombre.contains (" · "_t))
            {
                nombre = nombre.fromFirstOccurrenceOf (" · "_t, false, false);
                nombre = nombre.substring (0, 1).toUpperCase() + nombre.substring (1);
            }
            ids.add (perfil->id);
            combo.addItem (nombre, ids.size() + 1);
        }
        combo.setSelectedId (ids.indexOf (elegido) + 2, juce::dontSendNotification);
    };

    llenar (selectorDispositivo, idsDispositivo, dispositivos, filtro, "Ninguno", procesador.idDispositivo());
    llenar (selectorEscucha, idsEscucha, bib.conRol (false), {}, "Neutro", procesador.idEscucha());
    llenarVariantes();
    actualizarInfo();
}

void EditorSimulador::llenarVariantes()
{
    selectorVariante.clear (juce::dontSendNotification);
    idsVariante.clear();

    const auto* p = procesador.biblioteca().buscar (procesador.idDispositivo());
    const bool hayVariantes = p != nullptr && ! p->variantes.empty();
    if (hayVariantes)
    {
        selectorVariante.addItem ("Uso normal"_t, 1);
        for (const auto& v : p->variantes)
        {
            idsVariante.add (v.id);
            selectorVariante.addItem (v.nombre, idsVariante.size() + 1);
        }
        const int indice = idsVariante.indexOf (procesador.idVariante());
        selectorVariante.setSelectedId (indice >= 0 ? indice + 2 : 1, juce::dontSendNotification);
    }

    if (selectorVariante.isVisible() != hayVariantes)
    {
        selectorVariante.setVisible (hayVariantes);
        resized();
    }
}

void EditorSimulador::actualizarInfo()
{
    const auto& biblioteca = procesador.biblioteca();
    const auto* dispositivo = biblioteca.buscar (procesador.idDispositivo());
    const auto* escucha = biblioteca.buscar (procesador.idEscucha());
    const bool esAuto = dispositivo && dispositivo->entorno.has_value();
    const bool conRuido = esAuto && ! dispositivo->entorno->ruido.vacia();
    botonPosicion.setEnabled (esAuto);
    botonRuido.setEnabled (conRuido);
    nivelRuido.setEnabled (conRuido);
    juce::String texto;
    if (dispositivo)
    {
        for (size_t i = 0; i < categorias.size(); ++i)
            if (dispositivo->categoria == categorias[i].id)
                ultimasVariantes[i] = procesador.idVariante();

        texto << dispositivo->nombre << "\n";
        const bool local = dispositivo->licencia.startsWith ("LicenseRef");
        texto << (local ? "Perfil local"_t : dispositivo->fuenteTipo == "modelo" ? "Modelo aproximado"_t
                           : "Perfil "_t + dispositivo->nivel)
              << "   /   " << (dispositivo->mono ? "Mono"_t : "Estéreo"_t);
        if (! local && dispositivo->licencia.isNotEmpty())
            texto << "   /   " << dispositivo->licencia;
        if (dispositivo->id == "auto-generico-cavemove")
            texto << "\nCabina promedio de tres autos. Medición disponible de 80 Hz a 6,3 kHz."_t;
        else if (dispositivo->fuenteTipo == "modelo")
            texto << "\n" << dispositivo->notas;
        else if (dispositivo->equipoMedicion.isNotEmpty())
            texto << "\nEquipo de medición   /   "_t << dispositivo->equipoMedicion.substring (0, 72);
    }
    else
        texto = "Elige un dispositivo o importa tu medición en CSV, TXT o JSON."_t;
    if (escucha && escucha->categoria == "monitor")
        texto << "\nCompensación aproximada. En graves influye la sala."_t;
    selectorDispositivo.setTooltip (texto);
    actualizarEstado();
    repaint();
}

void EditorSimulador::actualizarEstado()
{
    const auto& bib = procesador.biblioteca();
    auto texto = procesador.estadoPerfiles();
    if ((procesador.idDispositivo().isNotEmpty() && ! bib.buscar (procesador.idDispositivo()))
        || (procesador.idEscucha().isNotEmpty() && ! bib.buscar (procesador.idEscucha())))
        texto = "Falta un perfil guardado. Impórtalo de nuevo o elige otro."_t;
    else if (texto.isEmpty() && ! bib.errores().isEmpty())
        texto = "Perfiles omitidos: " + juce::String (bib.errores().size());
    estado.setText (texto, juce::dontSendNotification);
    estado.setTooltip (texto);
    botonActualizar.setEnabled (! procesador.estaActualizando());
}

void EditorSimulador::mostrarResultado (const juce::Result& resultado)
{
    if (resultado.failed())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
            "No se pudo importar", resultado.getErrorMessage(), "Cerrar", this);
}

void EditorSimulador::abrirArchivo()
{
    selectorArchivo = std::make_unique<juce::FileChooser> ("Importar perfil o respuesta en frecuencia",
                                                           juce::File(), "*.json;*.csv;*.txt");
    selectorArchivo->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [seguro = juce::Component::SafePointer<EditorSimulador> (this)] (const juce::FileChooser& fc)
        {
            const auto archivo = fc.getResult();
            if (seguro && archivo.existsAsFile())
                seguro->importarArchivo (archivo);
        });
}

void EditorSimulador::importarArchivo (const juce::File& archivo)
{
    if (archivo.getSize() > 4 * 1024 * 1024)
        return mostrarResultado (juce::Result::fail ("El archivo supera los 4 MiB."));
    const auto texto = archivo.loadFileAsString();
    if (archivo.hasFileExtension ("json"))
        return mostrarResultado (procesador.importar (texto));

    auto* ventana = new juce::AlertWindow ("Nueva medición"_t,
        "Dos columnas en Hz y dB. Se toma como referencia el promedio entre 300 Hz y 3 kHz. Se guarda solo en tu equipo."_t,
        juce::MessageBoxIconType::NoIcon, this);
    ventana->addTextEditor ("nombre", archivo.getFileNameWithoutExtension(), "Nombre del dispositivo");
    ventana->addComboBox ("tipo", { "Audífonos"_t, "Monitor", "Celular mono", "Celular estéreo"_t, "Auto" }, "Dispositivo");
    ventana->addComboBox ("rol", { "Simular", "Compensar mi escucha", "Ambos" }, "Usar para");
    ventana->addTextEditor ("equipo", {}, "Equipo de medición (opcional)"_t);
    ventana->addTextEditor ("autor", {}, "Autor o alias (opcional)"_t);
    ventana->addButton ("Guardar", 1, juce::KeyPress (juce::KeyPress::returnKey));
    ventana->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    ventana->enterModalState (true, juce::ModalCallbackFunction::create (
        [seguro = juce::Component::SafePointer<EditorSimulador> (this), ventana, texto] (int accion)
        {
            if (! seguro || accion != 1) return;
            const auto tipo = ventana->getComboBoxComponent ("tipo")->getSelectedItemIndex();
            const auto rol = ventana->getComboBoxComponent ("rol")->getSelectedItemIndex();
            const juce::StringArray tipos { "audifono", "monitor", "telefono", "telefono", "auto" };
            const simulador::Medicion datos { ventana->getTextEditorContents ("nombre"), tipos[tipo],
                tipo == 2, rol != 1, rol != 0, ventana->getTextEditorContents ("equipo"), ventana->getTextEditorContents ("autor") };
            juce::String json;
            const auto resultado = simulador::convertirMedicion (texto, datos, json);
            seguro->mostrarResultado (resultado.failed() ? resultado : seguro->procesador.importar (json));
        }), true);
}

void EditorSimulador::timerCallback()
{
    const bool activo = procesador.parametros.getRawParameterValue ("activo")->load() > 0.5f;
    if (activo != activoDibujado)
    {
        activoDibujado = activo;
        repaint();
    }
}

void EditorSimulador::dibujarCurva (juce::Graphics& g)
{
    const auto* origen = procesador.biblioteca().buscar (procesador.idDispositivo());
    const auto* escucha = procesador.biblioteca().buscar (procesador.idEscucha());
    const auto seleccion = origen ? origen->conVariante (procesador.idVariante()) : simulador::Perfil {};
    const auto curva = simulador::Perfil::respuestaFiltro (origen ? &seleccion : nullptr, escucha);
    const juce::Rectangle<int> grafico (61, 224, 397, 113);

    int paso = 4;
    for (const auto& punto : curva.puntos())
        paso = std::max (paso, 2 * (int) std::ceil (std::abs (punto.db) / 4.0));

    const auto x = [&] (double hz)
    {
        return (float) (grafico.getX() + (grafico.getWidth() - 1) * std::log10 (hz / 20.0) / 3.0);
    };
    const auto y = [&] (double db)
    {
        return (float) (grafico.getCentreY() - db * (grafico.getHeight() - 1) / (4.0 * paso));
    };

    g.setColour (juce::Colour (0xff363637));
    g.fillRect (grafico);
    g.setFont (fuente (15.0f));
    for (int i = -2; i <= 2; ++i)
    {
        const auto db = i * paso;
        const int fila = juce::roundToInt (y (db));
        g.setColour (juce::Colour (i == 0 ? 0xff7a7a7a : 0xff59595a));
        g.drawHorizontalLine (fila, (float) grafico.getX(), (float) grafico.getRight());
        g.setColour (tinta);
        const auto etiqueta = (db > 0 ? "+" : "") + juce::String (db) + " dB";
        g.drawText (etiqueta, 4, fila - 9, 51, 18, juce::Justification::centredRight);
    }
    for (int hz : { 20, 100, 300, 1000, 2000, 5000, 10000, 20000 })
    {
        const int columna = juce::roundToInt (x (hz));
        g.setColour (juce::Colour (0xff555556));
        g.drawVerticalLine (columna, (float) grafico.getY(), (float) grafico.getBottom());
        g.setColour (tinta);
        const auto etiqueta = hz < 1000 ? juce::String (hz) + " Hz" : juce::String (hz / 1000) + " kHz";
        g.drawText (etiqueta, columna - 22, grafico.getBottom() + 1, 44, 19, juce::Justification::centred);
    }

    juce::Path trazo;
    trazo.startNewSubPath (x (20), y (curva.dbEn (20)));
    for (const auto& punto : curva.puntos())
        if (punto.hz > 20 && punto.hz < 20000)
            trazo.lineTo (x (punto.hz), y (punto.db));
    trazo.lineTo (x (20000), y (curva.dbEn (20000)));
    g.setColour (activoDibujado ? claro : gris);
    g.strokePath (trazo, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved));
}

void EditorSimulador::paint (juce::Graphics& g)
{
    g.fillAll (gris);
    g.setColour (cabecera);
    g.fillRect (0, 0, ancho, 42);
    g.setColour (borde);
    g.drawRect (getLocalBounds());
    for (const int fila : { 42, 107, 377 })
        g.fillRect (0, fila, ancho, 1);
    g.fillRect (division, 107, 1, 270);
    g.setColour (claro);
    g.setFont (fuente (33));
    g.drawText ("Closer", 23, 0, 180, 42, juce::Justification::centredLeft);
    const bool enUso = activoDibujado && procesador.conSeleccion();
    g.setFont (fuente (23));
    g.drawText (enUso ? "Simulación activa"_t : "Escucha directa", 540, 0, 352, 42, juce::Justification::centredRight);
    g.setColour (tinta);
    g.setFont (fuente (22, true));
    g.drawText ("Simular en", 25, 126, 118, 30, juce::Justification::centredLeft);
    g.drawText ("Escucho con", 25, 167, 118, 30, juce::Justification::centredLeft);
    if (enUso)
    {
        g.fillRect (699, 139, 1, 23);
        g.setFont (fuente (18.0f));
        g.drawText ("Desactivar antes de exportar", 714, 134, 181, 32, juce::Justification::centredLeft);
    }
    g.setColour (botonRuido.isEnabled() ? borde : cabecera);
    g.fillRect (664, 282, 1, 23);
    dibujarCurva (g);
}

void EditorSimulador::resized()
{
    for (size_t i = 0; i < pestanas.size(); ++i)
        pestanas[i].setBounds (10 + 222 * (int) i, 54, 223, 40);
    selectorDispositivo.setBounds (146, 126, selectorVariante.isVisible() ? 161 : 313, 30);
    selectorVariante.setBounds (312, 126, 147, 30);
    selectorEscucha.setBounds (146, 167, 313, 30);

    botonActivo.setBounds (507, 133, 187, 34);
    botonIgualar.setBounds (507, 180, 365, 34);
    botonPosicion.setBounds (507, 228, 365, 34);
    botonRuido.setBounds (507, 276, 155, 34);
    nivelRuido.setBounds (679, 276, 218, 34);
    estado.setBounds (507, 313, 380, 56);

    botonImportar.setBounds (65, 388, 250, 34);
    botonCarpeta.setBounds (328, 388, 250, 34);
    botonActualizar.setBounds (596, 388, 250, 34);
}
