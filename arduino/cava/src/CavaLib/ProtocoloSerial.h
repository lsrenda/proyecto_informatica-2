#ifndef PROTOCOLO_SERIAL_H
#define PROTOCOLO_SERIAL_H

#include "CavaTypes.h"

/** Tamaño máximo de línea recibida por puerto serie. */
static const uint8_t SERIAL_BUFFER_SIZE = 64;

/**
 * @brief Callback invocado al recibir nuevos límites desde Processing.
 */
typedef void (*CallbackLimites)(float tempMax, float humMax, void* contexto);

/**
 * @brief Callback invocado para comandos simples sin parámetros (ACK, STATUS, HIST, PING).
 */
typedef void (*CallbackComandoSimple)(void* contexto);

/**
 * @brief Gestiona la comunicación serie bidireccional entre Arduino y Processing.
 */
class ProtocoloSerial {
public:
    /**
     * @brief Constructor del gestor de protocolo serie.
     */
    ProtocoloSerial();

    /**
     * @brief Inicializa el puerto serie a la velocidad indicada.
     * @param baudrate Velocidad en baudios (ej. 9600).
     */
    void inicializar(uint32_t baudrate);

    /**
     * @brief Registra los callbacks para procesar comandos entrantes desde Processing.
     * @param contexto Puntero al objeto controlador (CavaMonitor).
     * @param onLimites Función para comando SET_LIMITS.
     * @param onAckAlarma Función para comando ACK_ALARM.
     * @param onGetStatus Función para comando GET_STATUS.
     * @param onGetHist Función para comando GET_HIST.
     */
    void configurarCallbacks(
        void* contexto,
        CallbackLimites onLimites,
        CallbackComandoSimple onAckAlarma,
        CallbackComandoSimple onGetStatus,
        CallbackComandoSimple onGetHist
    );

    /**
     * @brief Lee bytes disponibles del puerto serie sin bloquear y procesa líneas completas.
     */
    void procesarEntrada();

    /**
     * @brief Envía una trama de telemetría con lectura actual, estado y límites.
     * @param lectura Estructura con la medición ambiental actual.
     * @param limites Límites configurados actualmente.
     */
    void enviarTelemetria(const LecturaAmbiental& lectura, const LimitesAlarma& limites);

    /**
     * @brief Envía una notificación de evento (inicio, cambio de estado, alarma).
     * @param codigo Identificador corto del evento.
     * @param detalle Texto descriptivo del evento.
     */
    void enviarEvento(const char* codigo, const char* detalle);

    /**
     * @brief Envía un registro histórico recuperado desde la EEPROM.
     * @param reg Registro almacenado en EEPROM.
     */
    void enviarRegistroHistorico(const RegistroAlarmaEeprom& reg);

    /**
     * @brief Envía confirmación de límites actualizados.
     * @param tempMax Límite de temperatura vigente.
     * @param humMax Límite de humedad vigente.
     */
    void enviarAckLimites(float tempMax, float humMax);

private:
    char _buffer[SERIAL_BUFFER_SIZE];
    uint8_t _indice;
    void* _contexto;
    CallbackLimites _onLimites;
    CallbackComandoSimple _onAckAlarma;
    CallbackComandoSimple _onGetStatus;
    CallbackComandoSimple _onGetHist;

    /**
     * @brief Interpreta y ejecuta un comando completo recibido por Serial.
     * @param linea Cadena terminada en null con el comando recibido.
     */
    void interpretarLinea(char* linea);
};

#endif // PROTOCOLO_SERIAL_H
