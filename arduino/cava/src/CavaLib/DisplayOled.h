#ifndef DISPLAY_OLED_H
#define DISPLAY_OLED_H

#include "CavaTypes.h"

#ifdef ESP32
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#endif

/**
 * @brief Gestiona la pantalla OLED I2C SSD1306 (128x64) del módulo ESP32.
 *
 * Muestra el estado del sistema, la temperatura en grados Celsius, la humedad
 * porcentual y la última alarma registrada junto con su razón.
 */
class DisplayOled {
public:
    /**
     * @brief Constructor del controlador de pantalla OLED.
     */
    DisplayOled();

    /**
     * @brief Inicializa el bus I2C en los pines indicados y arranca el OLED SSD1306.
     * @param pinSda Pin GPIO utilizado para datos I2C (SDA).
     * @param pinScl Pin GPIO utilizado para reloj I2C (SCL).
     * @param direccionI2c Dirección I2C del display (por defecto 0x3C).
     * @return true si el display respondió correctamente en el bus I2C.
     */
    bool inicializar(uint8_t pinSda, uint8_t pinScl, uint8_t direccionI2c = OLED_I2C_ADDR);

    /**
     * @brief Indica si el display OLED fue inicializado y está disponible.
     * @return true si el OLED está operativo.
     */
    bool estaDisponible() const;

    /**
     * @brief Renderiza la vista principal con temperatura (°C), humedad (%) y última alarma.
     * @param estado Estado actual de la máquina de estados.
     * @param lectura Última lectura del DHT11.
     * @param hayLectura true si ya se obtuvo al menos una lectura válida.
     * @param limites Límites de alarma configurados.
     * @param ultimaAlarma Información de la última alarma (activa o histórica de EEPROM).
     * @param parpadeo Fase actual de parpadeo para resaltar alarmas activas.
     */
    void mostrarEstado(
        EstadoSistema estado,
        const LecturaAmbiental& lectura,
        bool hayLectura,
        const LimitesAlarma& limites,
        const UltimaAlarma& ultimaAlarma,
        bool parpadeo
    );

private:
    bool _disponible;

#ifdef ESP32
    Adafruit_SSD1306 _display;

    /**
     * @brief Devuelve una etiqueta corta del estado actual para la barra superior.
     */
    const char* textoEstadoCorto(EstadoSistema estado) const;

    /**
     * @brief Devuelve el texto de la razón de la alarma para la línea inferior del OLED.
     */
    const char* textoRazonAlarma(MotivoAlarma motivo) const;
#endif
};

#endif // DISPLAY_OLED_H
