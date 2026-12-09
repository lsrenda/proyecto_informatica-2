#ifndef CAVA_TYPES_H
#define CAVA_TYPES_H

#include <Arduino.h>

// ============================================================================
// Configuración de hardware y temporización (Wemos / Lolin ESP32 OLED)
// ============================================================================

/** Dimensiones y dirección I2C del display OLED SSD1306 integrado. */
static const uint8_t OLED_ANCHO = 128;
static const uint8_t OLED_ALTO = 64;
static const uint8_t OLED_I2C_ADDR = 0x3C;
static const int8_t OLED_RESET_PIN = -1;

/** Pines del módulo Wemos / Lolin ESP32 OLED (alimentado por USB, sin batería 18650). */
static const uint8_t PIN_OLED_SDA = 5;
static const uint8_t PIN_OLED_SCL = 4;
static const uint8_t PIN_DHT = 25;
static const uint8_t PIN_LED_EXTERNO = 26;
static const uint8_t PIN_LED_PLACA = 16;
static const uint8_t PIN_BUZZER = 13;
static const uint8_t TIPO_DHT = 11; // DHT11

/** Límites por defecto para conservación en cava. */
static const float TEMP_MAX_DEFAULT = 35.0f;
static const float HUM_MAX_DEFAULT = 75.0f;
static const float HISTERESIS_ALARMA = 0.5f;

/** Intervalos de tiempo (ms) y tolerancia a fallos de sensor. */
static const uint32_t INTERVALO_LECTURA_MS = 2000UL;
static const uint32_t INTERVALO_PARPADEO_MS = 350UL;
static const uint8_t MAX_ERRORES_SENSOR = 3;

/** Capacidad máxima de la lista enlazada en memoria RAM. */
static const uint8_t MAX_HISTORIAL_RAM = 20;

/** Firma de validación para datos guardados en EEPROM. */
static const uint32_t EEPROM_MAGIC = 0x43415641UL; // "CAVA"

// ============================================================================
// Tipos enumerados (Máquina de estados y alarmas)
// ============================================================================

/**
 * @brief Estados principales de la máquina de estados del sistema en el ESP32.
 */
enum EstadoSistema {
    ESTADO_INICIO = 0,
    ESTADO_MONITOREO = 1,
    ESTADO_ALARMA = 2,
    ESTADO_ERROR_SENSOR = 3
};

/**
 * @brief Códigos de motivo de alarma ambiental.
 */
enum MotivoAlarma {
    ALARMA_NINGUNA = 0,
    ALARMA_TEMP_ALTA = 1,
    ALARMA_HUM_ALTA = 2,
    ALARMA_AMBAS = 3
};

// ============================================================================
// Estructuras de datos
// ============================================================================

/**
 * @brief Parámetros configurables de límites de alarma almacenados en EEPROM.
 */
struct LimitesAlarma {
    uint32_t magic;
    float tempMax;
    float humMax;
    uint32_t totalAlarmas;
};

/**
 * @brief Muestra ambiental almacenada en la lista enlazada de memoria RAM.
 */
struct LecturaAmbiental {
    float temperatura;
    float humedad;
    uint32_t timestampMs;
    uint8_t estado;
    uint8_t motivoAlarma;
};

/**
 * @brief Nodo de la lista enlazada simple para almacenar lecturas ambientales en RAM.
 */
struct NodoLectura {
    LecturaAmbiental dato;
    NodoLectura* siguiente;
};

/**
 * @brief Resumen de la última alarma ocurrida (activa o recuperada de EEPROM) para mostrar en OLED.
 */
struct UltimaAlarma {
    bool existe;
    uint32_t secuencia;
    float temperatura;
    float humedad;
    MotivoAlarma motivo;
};

#endif // CAVA_TYPES_H
