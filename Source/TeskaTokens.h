// Generado por identidad/build.mjs (tokens v1.2.0). No editar a mano.
#pragma once

#include <juce_graphics/juce_graphics.h>

namespace teska
{
namespace color
{
inline const juce::Colour base { 0xff0a0a0b };
inline const juce::Colour surface { 0xff111113 };
inline const juce::Colour elevated { 0xff1a1a1e };
inline const juce::Colour inset { 0xff060607 };
inline const juce::Colour line { 0xff232328 };
inline const juce::Colour lineHi { 0xff3a3a42 };
inline const juce::Colour tx { 0xfff2f1ec };
inline const juce::Colour tx2 { 0xff9a9aa3 };
inline const juce::Colour tx3 { 0xff8b8b95 };
inline const juce::Colour paper { 0xffede8dc };
inline const juce::Colour sheet { 0xfff6f3ea };
inline const juce::Colour ink { 0xff111113 };
inline const juce::Colour ink2 { 0xff55534d };
inline const juce::Colour inkLine { 0xffc9c4b6 };
inline const juce::Colour green { 0xff00ff41 };
inline const juce::Colour amber { 0xffffb000 };
inline const juce::Colour red { 0xffff2a1f };
inline const juce::Colour cobalt { 0xff2b3bff };
inline const juce::Colour greenInk { 0xff0e5a4b };
inline const juce::Colour amberInk { 0xff7a4f00 };
inline const juce::Colour redInk { 0xffb3150c };
}

namespace product
{
inline const juce::Colour maketador { 0xff2b3bff };
inline const juce::Colour maketadorInk { 0xffffffff };
inline const juce::Colour barras { 0xffe9dfc7 };
inline const juce::Colour barrasInk { 0xff111113 };
inline const juce::Colour doctorju { 0xffe4ff3a };
inline const juce::Colour doctorjuInk { 0xff111113 };
inline const juce::Colour limpiaguarda { 0xff4fd2e0 };
inline const juce::Colour limpiaguardaInk { 0xff111113 };
inline const juce::Colour conversor { 0xff0e5a4b };
inline const juce::Colour conversorInk { 0xffffffff };
inline const juce::Colour teskadl { 0xff16c60c };
inline const juce::Colour teskadlInk { 0xff111113 };
inline const juce::Colour flash { 0xffff5a36 };
inline const juce::Colour flashInk { 0xff111113 };
inline const juce::Colour retina { 0xffb388ff };
inline const juce::Colour retinaInk { 0xff111113 };
inline const juce::Colour mix { 0xffff2bd6 };
inline const juce::Colour mixInk { 0xff111113 };
}

// Second voice (UTF-8; use with juce::String::fromUTF8). Always next to the Spanish text, never instead of it.
namespace jp
{
inline constexpr const char* espera = "待機"; // en espera
inline constexpr const char* busqueda = "検索"; // buscando
inline constexpr const char* obtener = "取得"; // descargando
inline constexpr const char* analisis = "解析"; // analizando
inline constexpr const char* reproduccion = "再生"; // reproduciendo
inline constexpr const char* grabacion = "録音"; // grabando
inline constexpr const char* listo = "完了"; // terminado
inline constexpr const char* aviso = "警告"; // aviso
inline constexpr const char* error = "異常"; // anomalía, en máquinas
inline constexpr const char* beta = "試作"; // prototipo
inline constexpr const char* maketador = "仮歌"; // voz guía, la que se graba en la maqueta
inline constexpr const char* barras = "韻"; // rima
inline constexpr const char* doctorju = "歪み"; // distorsión, el término de audio
inline constexpr const char* limpiaguarda = "整理"; // ordenar y descartar
inline constexpr const char* conversor = "変換"; // conversión
inline constexpr const char* teskadl = "取得"; // obtener
inline constexpr const char* flash = "閃光"; // destello
inline constexpr const char* retina = "網膜"; // retina
inline constexpr const char* mix = "調整"; // ajuste
}

namespace size
{
inline constexpr int unit = 8;
inline constexpr int radius = 4;
inline constexpr int led = 6;
inline constexpr int label = 11;
inline constexpr int body = 14;
inline constexpr int control = 32;
inline constexpr int plate = 40;
inline constexpr int foot = 24;
inline constexpr int segGap = 2;
}
}
