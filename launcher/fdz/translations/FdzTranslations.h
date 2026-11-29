// SPDX-License-Identifier: GPL-3.0-only
/*
 *  FDZ Launcher - español incluido en el ejecutable
 *
 *  Fjord/Prism descargan las traducciones de internet. Aquí se instalan las del español que ya
 *  vienen dentro del programa, para que funcionen desde el primer inicio y sin conexión:
 *    - qtbase_es.qm: textos estándar de Qt (botones Aceptar/Cancelar, menús de copiar y pegar...)
 *    - mmc_es.qm:    traducción oficial de Prism Launcher (la clave "es" de i18n.prismlauncher.org)
 *    - fdz_es.qm:    textos que Prism no traduce (agentes Yggdrasil de Fjord, etc.); fuente en fdz_es.ts
 *  Si hay internet, la traducción descargada por TranslationsModel se instala encima y tiene prioridad.
 */

#pragma once

namespace FdzTranslations {

/** Instala las traducciones incluidas. Con setLocale también pone el español como formato de fechas y números. */
void install(bool setLocale);

}  // namespace FdzTranslations
