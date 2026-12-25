set(FORMATOS VST3 Standalone)
if(APPLE)
    list(APPEND FORMATOS AU)
endif()

set(NUCLEO_FUENTES
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/nucleo/Curva.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/nucleo/DisenoFiltro.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/perfiles/Perfil.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/perfiles/Biblioteca.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/perfiles/Actualizador.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/dsp/Etapas.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/dsp/MotorSimulacion.cpp)

set(DEFINICIONES_COMUNES
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

option(SIMULADOR_PERFILES_DEL_REPO
    "Desarrollo: el plugin busca perfiles también en la carpeta perfiles/ del repositorio. Apagar para publicar." OFF)
set(SIMULADOR_URL_PERFILES "https://raw.githubusercontent.com/MartinUlloaG/Closer/main/perfiles" CACHE STRING
    "URL base pública de la carpeta perfiles/")

set(DEFINICIONES_APP
    SIMULADOR_URL_PERFILES="${SIMULADOR_URL_PERFILES}")
if(SIMULADOR_PERFILES_DEL_REPO)
    list(APPEND DEFINICIONES_APP SIMULADOR_RUTA_PERFILES_DEV="${CMAKE_SOURCE_DIR}/perfiles")
endif()

file(GLOB PERFILES_INCLUIDOS CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/perfiles/comunitarios/*.json"
    "${CMAKE_SOURCE_DIR}/perfiles/revisados/*.json"
    "${CMAKE_SOURCE_DIR}/perfiles/verificados/*.json")
juce_add_binary_data(Banco NAMESPACE DatosPerfiles HEADER_NAME Banco.h SOURCES ${PERFILES_INCLUIDOS})

juce_add_plugin(SimuladorSalida
    COMPANY_NAME "MartinUlloaG"
    BUNDLE_ID "com.martinulloag.closer"
    VST3_CATEGORIES Fx Tools
    PLUGIN_MANUFACTURER_CODE Smsl
    PLUGIN_CODE Sim1
    FORMATS ${FORMATOS}
    PRODUCT_NAME "Closer"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(SimuladorSalida PRIVATE
    Source/PluginProcessor.cpp
    Source/ui/EditorSimulador.cpp
    ${NUCLEO_FUENTES})

target_include_directories(SimuladorSalida PRIVATE Source)

target_compile_definitions(SimuladorSalida PUBLIC
    ${DEFINICIONES_COMUNES}
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_compile_definitions(SimuladorSalida PRIVATE ${DEFINICIONES_APP})

target_link_libraries(SimuladorSalida
    PRIVATE
        Banco
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_cryptography
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

juce_add_console_app(PruebasNucleo PRODUCT_NAME "PruebasNucleo")

target_sources(PruebasNucleo PRIVATE
    pruebas/main.cpp
    pruebas/PruebasCurva.cpp
    pruebas/PruebasDisenoFiltro.cpp
    pruebas/PruebasPerfil.cpp
    pruebas/PruebasBiblioteca.cpp
    pruebas/PruebasEtapas.cpp
    pruebas/PruebasMotor.cpp
    pruebas/PruebasActualizador.cpp
    ${NUCLEO_FUENTES})

target_include_directories(PruebasNucleo PRIVATE Source)

target_compile_definitions(PruebasNucleo PRIVATE
    ${DEFINICIONES_COMUNES}
    RUTA_REPO="${CMAKE_SOURCE_DIR}")

target_link_libraries(PruebasNucleo
    PRIVATE
        juce::juce_dsp
        juce::juce_data_structures
        juce::juce_cryptography
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

add_test(NAME nucleo COMMAND PruebasNucleo)

foreach(objetivo SimuladorSalida PruebasNucleo)
    target_compile_options(${objetivo} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
endforeach()

foreach(herramienta CapturasInterfaz PruebasProcesador)
    if(herramienta STREQUAL "CapturasInterfaz")
        set(fuente capturas/main.cpp)
    else()
        set(fuente pruebas/PruebasProcesador.cpp)
    endif()
    add_executable(${herramienta} ${fuente})
    target_compile_definitions(${herramienta} PRIVATE $<TARGET_PROPERTY:SimuladorSalida,COMPILE_DEFINITIONS>)
    target_include_directories(${herramienta} PRIVATE $<TARGET_PROPERTY:SimuladorSalida,INCLUDE_DIRECTORIES>)
    target_link_libraries(${herramienta} PRIVATE SimuladorSalida)
    target_compile_options(${herramienta} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
endforeach()
add_test(NAME procesador COMMAND PruebasProcesador)

juce_add_console_app(PruebasVST3 PRODUCT_NAME "PruebasVST3")
target_sources(PruebasVST3 PRIVATE pruebas/PruebasVST3.cpp)
target_compile_definitions(PruebasVST3 PRIVATE ${DEFINICIONES_COMUNES} JUCE_PLUGINHOST_VST3=1)
target_link_libraries(PruebasVST3 PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
target_compile_options(PruebasVST3 PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_dependencies(PruebasVST3 SimuladorSalida_VST3)
add_test(NAME vst3 COMMAND PruebasVST3 "$<GENEX_EVAL:$<TARGET_PROPERTY:SimuladorSalida_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>")
