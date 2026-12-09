/*
 * ============================================================================
 * CÁLCULO NUMÉRICO DE TENDENCIA TÉRMICA (TASA DE VARIACIÓN MEDIA)
 * ============================================================================
 * Usando la lista enlazada _historialRam (cabeza = muestra más antigua,
 * cola = muestra más reciente), se calcula la velocidad de cambio térmica:
 *     m = (T_actual - T_inicial) / dt_min   [°C/min]
 * Si m > 0.1 °C/min y aún no se alcanzó T_max, se estima el tiempo restante:
 *     t_alarma = (T_max - T_actual) / m     [min]
 * ============================================================================
 */

#include "CavaMonitor.h"
#include <EEPROM.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/**
 * @brief Constructor que inicializa atributos, lista enlazada, OLED y el objeto DHT11.
 */
CavaMonitor::CavaMonitor()
    : _dht(PIN_DHT, DHT11),
      _historialRam(MAX_HISTORIAL_RAM),
      _estado(ESTADO_INICIO),
      _motivoAlarma(ALARMA_NINGUNA),
      _hayLectura(false),
      _oledSucio(true),
      _ultimoMuestreoMs(0),
      _ultimoParpadeoMs(0),
      _estadoParpadeo(false),
      _alarmaSilenciada(false),
      _erroresConsecutivos(0) {
    _ultimaLectura = {0.0f, 0.0f, 0UL, (uint8_t)ESTADO_INICIO, (uint8_t)ALARMA_NINGUNA};
    _ultimaAlarma = {false, 0UL, 0.0f, 0.0f, ALARMA_NINGUNA};
}

/**
 * @brief Inicializa pines del ESP32, OLED I2C, EEPROM, sensor DHT11 y Serial.
 */
void CavaMonitor::inicializar() {
    pinMode(PIN_LED_EXTERNO, OUTPUT);
    pinMode(PIN_LED_PLACA, OUTPUT);
    pinMode(PIN_BUZZER, OUTPUT);
    escribirSalidas(false, true, false);

    EEPROM.begin(128);
    cargarConfiguracionEeprom();

    _oled.inicializar(PIN_OLED_SDA, PIN_OLED_SCL, OLED_I2C_ADDR);
    _dht.begin();
    _protocolo.inicializar(9600);
    _protocolo.configurarCallbacks(this, onLimitesCallback, onAckAlarmaCallback, onGetStatusCallback);

    _ultimoMuestreoMs = millis();
    _ultimoParpadeoMs = _ultimoMuestreoMs;
    _oledSucio = true;

    _protocolo.enviarEvento("BOOT", "CAVA_INICIADA");
    if (!_oled.estaDisponible()) {
        _protocolo.enviarEvento("ERR", "OLED_NO_DETECTADO");
    }
}

/**
 * @brief Ciclo principal no bloqueante llamado desde loop().
 */
void CavaMonitor::actualizar(uint32_t ahoraMs) {
    _protocolo.procesarEntrada();

    if ((uint32_t)(ahoraMs - _ultimoMuestreoMs) >= INTERVALO_LECTURA_MS) {
        _ultimoMuestreoMs = ahoraMs;
        ejecutarCicloSensor(ahoraMs);
    }

    actualizarIndicadores(ahoraMs);

    if (_oledSucio) {
        _oled.mostrarEstado(_estado, _ultimaLectura, _hayLectura, _limites, _ultimaAlarma, _estadoParpadeo);
        _oledSucio = false;
    }
}

/**
 * @brief Actualiza los umbrales de temperatura y humedad y los persiste en EEPROM.
 */
void CavaMonitor::establecerLimites(float tempMax, float humMax) {
    if (tempMax < -10.0f || tempMax > 60.0f || humMax < 10.0f || humMax > 100.0f) {
        _protocolo.enviarEvento("ERR", "LIMITES_FUERA_DE_RANGO");
        return;
    }

    _limites.tempMax = tempMax;
    _limites.humMax = humMax;
    guardarEstadoEeprom();
    _protocolo.enviarAckLimites(_limites.tempMax, _limites.humMax);
    _oledSucio = true;

    if (_estado == ESTADO_MONITOREO || _estado == ESTADO_ALARMA) {
        evaluarTransiciones(_ultimaLectura.temperatura, _ultimaLectura.humedad);
    }
}

/**
 * @brief Silencia la alarma acústica actual manteniendo la indicación visual.
 */
void CavaMonitor::silenciarAlarma() {
    _alarmaSilenciada = true;
    digitalWrite(PIN_BUZZER, LOW);
    _protocolo.enviarEvento("ACK", "ALARMA_SILENCIADA");
}

/**
 * @brief Transmite la última lectura y límites vigentes a Processing.
 */
void CavaMonitor::enviarEstadoActual() {
    _protocolo.enviarTelemetria(_ultimaLectura, _limites);
}

/**
 * @brief Carga límites y última alarma desde EEPROM o inicializa valores de fábrica.
 */
void CavaMonitor::cargarConfiguracionEeprom() {
    EEPROM.get(0, _limites);
    EEPROM.get((int)sizeof(LimitesAlarma), _ultimaAlarma);

    if (_limites.magic != EEPROM_MAGIC || isnan(_limites.tempMax) || isnan(_limites.humMax)) {
        _limites = {EEPROM_MAGIC, TEMP_MAX_DEFAULT, HUM_MAX_DEFAULT, 0UL};
        _ultimaAlarma = {false, 0UL, 0.0f, 0.0f, ALARMA_NINGUNA};
        guardarEstadoEeprom();
        return;
    }

    if (!_ultimaAlarma.existe ||
        _ultimaAlarma.motivo < ALARMA_TEMP_ALTA ||
        _ultimaAlarma.motivo > ALARMA_AMBAS) {
        _ultimaAlarma = {false, 0UL, 0.0f, 0.0f, ALARMA_NINGUNA};
    }
}

/**
 * @brief Escribe límites y última alarma en EEPROM y confirma en flash.
 */
void CavaMonitor::guardarEstadoEeprom() {
    EEPROM.put(0, _limites);
    EEPROM.put((int)sizeof(LimitesAlarma), _ultimaAlarma);
    EEPROM.commit();
}

/**
 * @brief Lee el sensor DHT11, actualiza lista enlazada/FSM/OLED y envía telemetría por Serial.
 */
void CavaMonitor::ejecutarCicloSensor(uint32_t ahoraMs) {
    digitalWrite(PIN_LED_PLACA, HIGH);

    float humedad = _dht.readHumidity();
    float temperatura = _dht.readTemperature();

    if (isnan(humedad) || isnan(temperatura)) {
        _erroresConsecutivos++;
        if (_erroresConsecutivos >= MAX_ERRORES_SENSOR && _estado != ESTADO_ERROR_SENSOR) {
            _estado = ESTADO_ERROR_SENSOR;
            _motivoAlarma = ALARMA_NINGUNA;
            _oledSucio = true;
            _protocolo.enviarEvento("SENSOR_ERR", "FALLO_LECTURA_DHT11");
        }
        digitalWrite(PIN_LED_PLACA, LOW);
        return;
    }

    _erroresConsecutivos = 0;
    if (_estado == ESTADO_INICIO || _estado == ESTADO_ERROR_SENSOR) {
        _estado = ESTADO_MONITOREO;
        _protocolo.enviarEvento("STATE", "MONITOREO_ACTIVO");
    }

    evaluarTransiciones(temperatura, humedad);

    _ultimaLectura = {temperatura, humedad, ahoraMs, (uint8_t)_estado, (uint8_t)_motivoAlarma};
    _hayLectura = true;
    _oledSucio = true;

    _historialRam.agregar(_ultimaLectura);
    evaluarTendencia();
    _protocolo.enviarTelemetria(_ultimaLectura, _limites);

    digitalWrite(PIN_LED_PLACA, LOW);
}

/**
 * @brief Determina el estado del sistema comparando mediciones contra los límites.
 */
void CavaMonitor::evaluarTransiciones(float temp, float hum) {
    bool sobreTemp = temp > _limites.tempMax;
    bool sobreHum = hum > _limites.humMax;

    if (sobreTemp || sobreHum) {
        MotivoAlarma nuevoMotivo = ALARMA_NINGUNA;
        if (sobreTemp && sobreHum) {
            nuevoMotivo = ALARMA_AMBAS;
        } else if (sobreTemp) {
            nuevoMotivo = ALARMA_TEMP_ALTA;
        } else {
            nuevoMotivo = ALARMA_HUM_ALTA;
        }

        if (_estado != ESTADO_ALARMA || _motivoAlarma != nuevoMotivo) {
            _estado = ESTADO_ALARMA;
            _motivoAlarma = nuevoMotivo;
            _alarmaSilenciada = false;
            _limites.totalAlarmas++;
            _ultimaAlarma = {true, _limites.totalAlarmas, temp, hum, nuevoMotivo};
            guardarEstadoEeprom();
            _protocolo.enviarEvento("ALARM_ON", "LIMITE_SUPERADO");
            _oledSucio = true;
        }
    } else if (_estado == ESTADO_ALARMA) {
        bool bajoHisteresis = (temp <= (_limites.tempMax - HISTERESIS_ALARMA)) &&
                              (hum <= (_limites.humMax - HISTERESIS_ALARMA));
        if (bajoHisteresis) {
            _estado = ESTADO_MONITOREO;
            _motivoAlarma = ALARMA_NINGUNA;
            _alarmaSilenciada = false;
            _protocolo.enviarEvento("ALARM_OFF", "VALORES_NORMALIZADOS");
            _oledSucio = true;
        }
    }
}

/**
 * @brief Calcula m = (T_actual - T_inicial) / dt_min usando cabeza y cola de la lista enlazada.
 */
void CavaMonitor::evaluarTendencia() {
    if (_historialRam.cantidad() < 4) {
        return;
    }

    const NodoLectura* primera = _historialRam.obtenerCabeza();
    const LecturaAmbiental* ultima = _historialRam.obtenerUltima();
    if (primera == nullptr || ultima == nullptr) {
        return;
    }

    float dtMin = (float)(ultima->timestampMs - primera->dato.timestampMs) / 60000.0f;
    if (dtMin <= 0.01f) {
        return;
    }

    float pendiente = (ultima->temperatura - primera->dato.temperatura) / dtMin;

    char detalle[48];
    char strPend[12];
    char strMin[12];
    dtostrf(pendiente, 1, 2, strPend);

    if (pendiente > 0.1f && ultima->temperatura < _limites.tempMax) {
        float minRestantes = (_limites.tempMax - ultima->temperatura) / pendiente;
        dtostrf(minRestantes, 1, 1, strMin);
        snprintf(detalle, sizeof(detalle), "PEND=%sC/min;T_ALARMA=%smin", strPend, strMin);
    } else {
        snprintf(detalle, sizeof(detalle), "PEND=%sC/min;ESTABLE", strPend);
    }

    _protocolo.enviarEvento("TREND", detalle);
}

/**
 * @brief Controla los LEDs indicadores de estado, el buzzer y el parpadeo en OLED.
 */
void CavaMonitor::actualizarIndicadores(uint32_t ahoraMs) {
    if ((uint32_t)(ahoraMs - _ultimoParpadeoMs) >= INTERVALO_PARPADEO_MS) {
        _ultimoParpadeoMs = ahoraMs;
        _estadoParpadeo = !_estadoParpadeo;
        if (_estado == ESTADO_ALARMA) {
            _oledSucio = true;
        }
    }

    // INICIO: placa parpadea | MONITOREO: externo fijo | ALARMA: alternan + buzzer | ERROR: ambos parpadean
    switch (_estado) {
        case ESTADO_INICIO:
            escribirSalidas(false, _estadoParpadeo, false);
            break;
        case ESTADO_MONITOREO:
            escribirSalidas(true, false, false);
            break;
        case ESTADO_ALARMA:
            escribirSalidas(_estadoParpadeo, !_estadoParpadeo, _estadoParpadeo && !_alarmaSilenciada);
            break;
        case ESTADO_ERROR_SENSOR:
            escribirSalidas(_estadoParpadeo, _estadoParpadeo, false);
            break;
    }
}

/**
 * @brief Aplica los niveles lógicos a los LEDs del ESP32 y al buzzer.
 */
void CavaMonitor::escribirSalidas(bool ledExterno, bool ledPlaca, bool buzzer) {
    digitalWrite(PIN_LED_EXTERNO, ledExterno ? HIGH : LOW);
    digitalWrite(PIN_LED_PLACA, ledPlaca ? HIGH : LOW);
    digitalWrite(PIN_BUZZER, buzzer ? HIGH : LOW);
}

/**
 * @brief Adaptador estático para actualizar límites desde ProtocoloSerial.
 */
void CavaMonitor::onLimitesCallback(float tempMax, float humMax, void* ctx) {
    static_cast<CavaMonitor*>(ctx)->establecerLimites(tempMax, humMax);
}

/**
 * @brief Adaptador estático para silenciar la alarma desde ProtocoloSerial.
 */
void CavaMonitor::onAckAlarmaCallback(void* ctx) {
    static_cast<CavaMonitor*>(ctx)->silenciarAlarma();
}

/**
 * @brief Adaptador estático para responder el estado actual por Serial.
 */
void CavaMonitor::onGetStatusCallback(void* ctx) {
    static_cast<CavaMonitor*>(ctx)->enviarEstadoActual();
}
