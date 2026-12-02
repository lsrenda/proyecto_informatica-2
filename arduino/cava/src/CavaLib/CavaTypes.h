#ifndef CAVA_TYPES_H
#define CAVA_TYPES_H

#include <Arduino.h>

// ============================================================================
// Configuración de hardware y temporización
// ============================================================================

/** Pin de datos del sensor DHT11 y pines de LEDs/actuador según arquitectura. */
#ifdef ESP32
static const uint8_t PIN_DHT = 4;
static const uint8_t PIN_LED_VERDE = 18;
static const uint8_t PIN_LED_AMARILLO = 19;
static const uint8_t PIN_LED_ROJO = 21;
static const uint8_t PIN_BUZZER = 22;
#else
static const uint8_t PIN_DHT = 2;
static const uint8_t PIN_LED_VERDE = 8;
static const uint8_t PIN_LED_AMARILLO = 9;
static const uint8_t PIN_LED_ROJO = 10;
static const uint8_t PIN_BUZZER = 11;
#endif
static const uint8_t TIPO_DHT = 11; // DHT11

/** Límites por defecto para conservación en cava. */
static const float TEMP_MAX_DEFAULT = 24.0f;
static const float HUM_MAX_DEFAULT = 75.0f;
static const float HISTERESIS_ALARMA = 0.5f;

/** Intervalos de tiempo (ms). */
static const uint32_t INTERVALO_LECTURA_MS = 2000UL;
static const uint32_t INTERVALO_PARPADEO_MS = 350UL;
static const uint8_t MAX_ERRORES_SENSOR = 3;

/** Capacidad del contenedor en memoria (arreglo circular). */
static const uint8_t MAX_HISTORIAL_RAM = 20;

/** Configuración de persistencia en EEPROM. */
static const uint32_t EEPROM_MAGIC = 0x43415641UL; // "CAVA"
static const uint8_t MAX_REGISTROS_EEPROM = 16;

// ============================================================================
// Tipos enumerados (Máquina de estados y alarmas)
// ============================================================================

/**
 * @brief Estados principales de la máquina de estados del sistema en Arduino.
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
    uint8_t indiceSiguienteLog;
};

/**
 * @brief Muestra ambiental almacenada en el arreglo en memoria RAM.
 */
struct LecturaAmbiental {
    float temperatura;
    float humedad;
    uint32_t timestampMs;
    uint8_t estado;
    uint8_t motivoAlarma;
};

/**
 * @brief Registro compacto de evento de alarma persistido en EEPROM (modo append circular).
 */
struct RegistroAlarmaEeprom {
    uint32_t secuencia;
    int16_t tempDecimas;
    int16_t humDecimas;
    uint8_t motivo;
};

#endif // CAVA_TYPES_H
