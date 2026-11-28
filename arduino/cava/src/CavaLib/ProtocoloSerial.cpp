#include "ProtocoloSerial.h"
#include <stdlib.h>
#include <string.h>

/**
 * @brief Constructor por defecto de ProtocoloSerial.
 */
ProtocoloSerial::ProtocoloSerial()
    : _indice(0),
      _contexto(nullptr),
      _onLimites(nullptr),
      _onAckAlarma(nullptr),
      _onGetStatus(nullptr),
      _onGetHist(nullptr) {
    _buffer[0] = '\0';
}

/**
 * @brief Inicializa el puerto serie hardware.
 * @param baudrate Velocidad de transmisión en baudios.
 */
void ProtocoloSerial::inicializar(uint32_t baudrate) {
    Serial.begin(baudrate);
}

/**
 * @brief Asocia los punteros a función que responden a los comandos recibidos.
 */
void ProtocoloSerial::configurarCallbacks(
    void* contexto,
    CallbackLimites onLimites,
    CallbackComandoSimple onAckAlarma,
    CallbackComandoSimple onGetStatus,
    CallbackComandoSimple onGetHist
) {
    _contexto = contexto;
    _onLimites = onLimites;
    _onAckAlarma = onAckAlarma;
    _onGetStatus = onGetStatus;
    _onGetHist = onGetHist;
}

/**
 * @brief Procesa los caracteres disponibles en el buffer RX serie sin bloquear.
 */
void ProtocoloSerial::procesarEntrada() {
    while (Serial.available() > 0) {
        char c = (char)Serial.read();
        if (c == '\r') {
            continue;
        }
        if (c == '\n') {
            _buffer[_indice] = '\0';
            if (_indice > 0) {
                interpretarLinea(_buffer);
            }
            _indice = 0;
        } else if (_indice < (SERIAL_BUFFER_SIZE - 1)) {
            _buffer[_indice++] = c;
        } else {
            // Desborde de línea: reiniciar acumulador para evitar tramas corruptas.
            _indice = 0;
            enviarEvento("ERR", "LINEA_EXCEDIDA");
        }
    }
}

/**
 * @brief Decodifica una línea recibida y dispara el callback correspondiente.
 * @param linea Línea de comando terminada en '\0'.
 */
void ProtocoloSerial::interpretarLinea(char* linea) {
    if (strncmp(linea, "SET_LIMITS,", 11) == 0) {
        char* pTemp = linea + 11;
        char* coma = strchr(pTemp, ',');
        if (coma == nullptr) {
            enviarEvento("ERR", "FORMATO_LIMITES");
            return;
        }
        *coma = '\0';
        char* pHum = coma + 1;
        float tempMax = (float)atof(pTemp);
        float humMax = (float)atof(pHum);
        if (_onLimites != nullptr) {
            _onLimites(tempMax, humMax, _contexto);
        }
    } else if (strcmp(linea, "ACK_ALARM") == 0) {
        if (_onAckAlarma != nullptr) {
            _onAckAlarma(_contexto);
        }
    } else if (strcmp(linea, "GET_STATUS") == 0) {
        if (_onGetStatus != nullptr) {
            _onGetStatus(_contexto);
        }
    } else if (strcmp(linea, "GET_HIST") == 0) {
        if (_onGetHist != nullptr) {
            _onGetHist(_contexto);
        }
    } else if (strcmp(linea, "PING") == 0) {
        Serial.println(F("PONG"));
    } else {
        enviarEvento("ERR", "COMANDO_DESCONOCIDO");
    }
}

/**
 * @brief Envía la trama CSV de telemetría hacia Processing.
 */
void ProtocoloSerial::enviarTelemetria(const LecturaAmbiental& lectura, const LimitesAlarma& limites) {
    Serial.print(F("DATA,"));
    Serial.print(lectura.temperatura, 1);
    Serial.print(',');
    Serial.print(lectura.humedad, 1);
    Serial.print(',');
    Serial.print(lectura.estado);
    Serial.print(',');
    Serial.print(lectura.motivoAlarma);
    Serial.print(',');
    Serial.print(limites.tempMax, 1);
    Serial.print(',');
    Serial.println(limites.humMax, 1);
}

/**
 * @brief Envía un evento textual estructurado hacia Processing.
 */
void ProtocoloSerial::enviarEvento(const char* codigo, const char* detalle) {
    Serial.print(F("EVENT,"));
    Serial.print(codigo);
    Serial.print(',');
    Serial.println(detalle);
}

/**
 * @brief Envía un registro histórico recuperado de la memoria no volátil.
 */
void ProtocoloSerial::enviarRegistroHistorico(const RegistroAlarmaEeprom& reg) {
    Serial.print(F("HIST,"));
    Serial.print(reg.secuencia);
    Serial.print(',');
    Serial.print(reg.tempDecimas / 10.0f, 1);
    Serial.print(',');
    Serial.print(reg.humDecimas / 10.0f, 1);
    Serial.print(',');
    Serial.println(reg.motivo);
}

/**
 * @brief Confirma al host los límites vigentes tras una actualización.
 */
void ProtocoloSerial::enviarAckLimites(float tempMax, float humMax) {
    Serial.print(F("ACK,LIMITS,"));
    Serial.print(tempMax, 1);
    Serial.print(',');
    Serial.println(humMax, 1);
}
