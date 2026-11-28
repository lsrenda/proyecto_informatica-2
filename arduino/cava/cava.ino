/**
 * @file cava.ino
 * @brief Sketch principal del sistema de monitoreo ambiental para cava (Arduino).
 *
 * Delega la lógica de sensores, máquina de estados, actuadores, persistencia
 * en EEPROM y protocolo serie bidireccional a la librería propia CavaLib.
 */

#include "src/CavaLib/CavaMonitor.h"

CavaMonitor cavaMonitor;

/**
 * @brief Inicializa el sistema al energizar o reiniciar la placa Arduino.
 */
void setup() {
    cavaMonitor.inicializar();
}

/**
 * @brief Bucle principal no bloqueante que actualiza la máquina de estados.
 */
void loop() {
    cavaMonitor.actualizar(millis());
}
