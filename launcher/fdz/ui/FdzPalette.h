// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - paleta de colores compartida (morado y negro)
 *
 *  Una sola fuente de verdad para el tema global (FdzTheme) y para la
 *  ventana principal (FdzMainWindow), de modo que toda la interfaz tenga
 *  la misma tonalidad.
 */

#pragma once

#include <QColor>
#include <QString>

namespace Fdz {

// Fondos, de más oscuro a más claro
inline const QColor kBlack("#0b0910");     // fondo de ventanas
inline const QColor kBase("#100d17");      // campos de texto, listas
inline const QColor kSurface("#181422");   // tarjetas, botones
inline const QColor kSurface2("#221c30");  // hover, filas alternas
inline const QColor kBorder("#322a47");    // bordes

// Morado
inline const QColor kAccentDeep("#4a2fa8");
inline const QColor kAccent("#7c5cff");
inline const QColor kAccentHover("#9378ff");
inline const QColor kAccentSoft("#b9a6ff");

// Texto
inline const QColor kText("#ece9f5");
inline const QColor kMuted("#9b95b0");

// Estados
inline const QColor kGood("#5fd38a");
inline const QColor kBad("#ef5b66");

/** Sustituye los marcadores @nombre@ de una hoja de estilo por los colores de arriba. */
inline QString applyTokens(QString css)
{
    const struct {
        const char* token;
        const QColor* color;
    } map[] = {
        { "@black@", &kBlack },        { "@base@", &kBase },           { "@surface@", &kSurface },
        { "@surface2@", &kSurface2 },  { "@border@", &kBorder },       { "@accentDeep@", &kAccentDeep },
        { "@accent@", &kAccent },      { "@accentHover@", &kAccentHover }, { "@accentSoft@", &kAccentSoft },
        { "@text@", &kText },          { "@muted@", &kMuted },         { "@good@", &kGood },
        { "@bad@", &kBad },
    };
    for (const auto& entry : map)
        css.replace(QLatin1String(entry.token), entry.color->name());
    return css;
}

}  // namespace Fdz
