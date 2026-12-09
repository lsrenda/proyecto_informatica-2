/**
 * @file cava.ino
 * @brief Sketch principal del sistema de monitoreo ambiental para cava (ESP32 OLED / Arduino).
 *
 * Delega la lógica del sensor DHT11, pantalla OLED SSD1306, lista enlazada en RAM,
 * máquina de estados, LEDs/buzzer, persistencia en EEPROM y protocolo serie
 * bidireccional a la librería propia CavaLib.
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
