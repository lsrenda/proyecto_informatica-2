/*
 * ============================================================================
 * TRABAJO PRÁCTICO N.º 9 - CÁLCULO NUMÉRICO APLICADO AL PROYECTO FINAL
 * ============================================================================
 * 1. PROBLEMA A RESOLVER:
 *    El sistema original de la cava evalúa únicamente la lectura instantánea
 *    del sensor DHT11 cada 2 segundos contra los umbrales máximos. Esto lo
 *    hace vulnerable a saltos puntuales de cuantización del sensor e impide
 *    saber con qué velocidad aumenta la temperatura ante una falla térmica o
 *    apertura de puerta antes de que el límite sea superado.
 *
 * 2. MÉTODO SELECCIONADO Y FUNDAMENTO TEÓRICO:
 *    Se aplica Regresión Lineal por Mínimos Cuadrados Ordinarios (OLS) sobre
 *    las últimas N muestras (4 <= N <= 20) almacenadas en la lista enlazada
 *    _historialRam. Se ajusta la recta T(t) = m*t + b minimizando la suma de
 *    los residuos al cuadrado. La pendiente m representa la tasa de variación
 *    térmica en °C/min y, cuando m > 0.1 °C/min, se extrapola linealmente
 *    t_crit = (T_max - T_filtrada) / m para estimar los minutos restantes
 *    hasta una condición de alarma.
 *
 * 3. CONCLUSIONES:
 *    El algoritmo tiene complejidad O(N) con N <= 20, utiliza memoria
 *    acotada recorriendo la lista enlazada existente en CavaMonitor. De este
 *    modo, el microcontrolador incorpora capacidad predictiva y filtrado de
 *    tendencia en tiempo real sin hardware adicional.
 * ============================================================================
 */

#include "CavaMonitor.h"
#include <EEPROM.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

namespace {
/**
 * @brief Calcula la dirección base en EEPROM para un índice del log de alarmas.
 */
int direccionRegistroEeprom(uint8_t indice) {
    return (int)sizeof(LimitesAlarma) + ((int)indice * (int)sizeof(RegistroAlarmaEeprom));
}

/**
 * @brief Confirma escritura en EEPROM en arquitecturas que lo requieran (ej. ESP32).
 */
void confirmarEeprom() {
#ifdef ESP32
    EEPROM.commit();
#endif
}

/**
 * @brief Configura los pines de LEDs según la placa (ESP32 OLED o Arduino AVR).
 */
void configurarPinesIndicadores() {
#ifdef ESP32
    pinMode(PIN_LED_EXTERNO, OUTPUT);
    pinMode(PIN_LED_PLACA, OUTPUT);
    pinMode(PIN_BUZZER, OUTPUT);
#else
    pinMode(PIN_LED_VERDE, OUTPUT);
    pinMode(PIN_LED_AMARILLO, OUTPUT);
    pinMode(PIN_LED_ROJO, OUTPUT);
    pinMode(PIN_BUZZER, OUTPUT);
#ifdef LED_BUILTIN
    if (LED_BUILTIN != PIN_DHT) {
        pinMode(LED_BUILTIN, OUTPUT);
    }
#endif
#endif
}

/**
 * @brief Enciende o apaga el LED de actividad de muestreo sin interferir con el bus I2C del OLED.
 */
void escribirLedActividad(bool encendido) {
#ifdef ESP32
    digitalWrite(PIN_LED_PLACA, encendido ? HIGH : LOW);
#elif defined(LED_BUILTIN)
    if (LED_BUILTIN != PIN_DHT) {
        digitalWrite(LED_BUILTIN, encendido ? HIGH : LOW);
    }
#else
    (void)encendido;
#endif
}
} // namespace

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
 * @brief Inicializa hardware, OLED I2C, EEPROM, sensor DHT y protocolo de comunicación.
 */
void CavaMonitor::inicializar() {
    configurarPinesIndicadores();
    escribirSalidas(false, true, false, false);

#ifdef ESP32
    EEPROM.begin(512);
    _oled.inicializar(PIN_OLED_SDA, PIN_OLED_SCL, OLED_I2C_ADDR);
#endif
    cargarConfiguracionEeprom();

    _dht.begin();
    _protocolo.inicializar(9600);
    _protocolo.configurarCallbacks(
        this,
        onLimitesCallback,
        onAckAlarmaCallback,
        onGetStatusCallback,
        onGetHistCallback
    );

    _ultimoMuestreoMs = millis();
    _ultimoParpadeoMs = _ultimoMuestreoMs;
    _oledSucio = true;

    _protocolo.enviarEvento("BOOT", "CAVA_INICIADA");
#ifdef ESP32
    if (!_oled.estaDisponible()) {
        _protocolo.enviarEvento("ERR", "OLED_NO_DETECTADO");
    }
#endif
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
        _oled.mostrarEstado(
            _estado,
            _ultimaLectura,
            _hayLectura,
            _limites,
            _ultimaAlarma,
            _estadoParpadeo
        );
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
    guardarConfiguracionEeprom();
    _protocolo.enviarAckLimites(_limites.tempMax, _limites.humMax);
    _oledSucio = true;

    // Reevaluar inmediatamente si hay una lectura válida reciente.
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
 * @brief Lee el buffer circular de alarmas en EEPROM y lo envía ordenado por secuencia.
 */
void CavaMonitor::enviarHistorialEeprom() {
    uint8_t totalGuardados = (_limites.totalAlarmas < MAX_REGISTROS_EEPROM)
                                 ? (uint8_t)_limites.totalAlarmas
                                 : MAX_REGISTROS_EEPROM;

    if (totalGuardados == 0) {
        _protocolo.enviarEvento("HIST_EMPTY", "SIN_REGISTROS");
        return;
    }

    uint8_t inicio = (_limites.totalAlarmas >= MAX_REGISTROS_EEPROM)
                         ? _limites.indiceSiguienteLog
                         : 0;

    for (uint8_t i = 0; i < totalGuardados; i++) {
        uint8_t idx = (inicio + i) % MAX_REGISTROS_EEPROM;
        RegistroAlarmaEeprom reg;
        EEPROM.get(direccionRegistroEeprom(idx), reg);
        _protocolo.enviarRegistroHistorico(reg);
    }
    _protocolo.enviarEvento("HIST_END", "FIN_HISTORIAL");
}

/**
 * @brief Carga configuración previa y última alarma desde EEPROM o inicializa valores de fábrica.
 */
void CavaMonitor::cargarConfiguracionEeprom() {
    EEPROM.get(0, _limites);
    if (_limites.magic != EEPROM_MAGIC ||
        isnan(_limites.tempMax) ||
        isnan(_limites.humMax) ||
        _limites.indiceSiguienteLog >= MAX_REGISTROS_EEPROM) {
        _limites.magic = EEPROM_MAGIC;
        _limites.tempMax = TEMP_MAX_DEFAULT;
        _limites.humMax = HUM_MAX_DEFAULT;
        _limites.totalAlarmas = 0;
        _limites.indiceSiguienteLog = 0;
        guardarConfiguracionEeprom();
        _ultimaAlarma = {false, 0UL, 0.0f, 0.0f, ALARMA_NINGUNA};
        return;
    }

    if (_limites.totalAlarmas > 0) {
        uint8_t ultimoIdx = (_limites.indiceSiguienteLog + MAX_REGISTROS_EEPROM - 1) % MAX_REGISTROS_EEPROM;
        RegistroAlarmaEeprom reg;
        EEPROM.get(direccionRegistroEeprom(ultimoIdx), reg);
        if (reg.secuencia > 0 && reg.motivo >= (uint8_t)ALARMA_TEMP_ALTA && reg.motivo <= (uint8_t)ALARMA_AMBAS) {
            _ultimaAlarma.existe = true;
            _ultimaAlarma.secuencia = reg.secuencia;
            _ultimaAlarma.temperatura = reg.tempDecimas / 10.0f;
            _ultimaAlarma.humedad = reg.humDecimas / 10.0f;
            _ultimaAlarma.motivo = (MotivoAlarma)reg.motivo;
        }
    }
}

/**
 * @brief Escribe la estructura de configuración en la dirección 0 de EEPROM.
 */
void CavaMonitor::guardarConfiguracionEeprom() {
    EEPROM.put(0, _limites);
    confirmarEeprom();
}

/**
 * @brief Guarda un nuevo evento de alarma en EEPROM en modo append circular y actualiza _ultimaAlarma.
 */
void CavaMonitor::registrarAlarmaEeprom(float temperatura, float humedad, MotivoAlarma motivo) {
    _limites.totalAlarmas++;

    RegistroAlarmaEeprom reg;
    reg.secuencia = _limites.totalAlarmas;
    reg.tempDecimas = (int16_t)round(temperatura * 10.0f);
    reg.humDecimas = (int16_t)round(humedad * 10.0f);
    reg.motivo = (uint8_t)motivo;

    EEPROM.put(direccionRegistroEeprom(_limites.indiceSiguienteLog), reg);
    _limites.indiceSiguienteLog = (_limites.indiceSiguienteLog + 1) % MAX_REGISTROS_EEPROM;
    guardarConfiguracionEeprom();

    _ultimaAlarma.existe = true;
    _ultimaAlarma.secuencia = reg.secuencia;
    _ultimaAlarma.temperatura = temperatura;
    _ultimaAlarma.humedad = humedad;
    _ultimaAlarma.motivo = motivo;
    _oledSucio = true;
}

/**
 * @brief Lee el sensor DHT11, actualiza lista enlazada/FSM/OLED y envía telemetría por Serial.
 */
void CavaMonitor::ejecutarCicloSensor(uint32_t ahoraMs) {
    escribirLedActividad(true);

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
        escribirLedActividad(false);
        return;
    }

    _erroresConsecutivos = 0;
    if (_estado == ESTADO_INICIO || _estado == ESTADO_ERROR_SENSOR) {
        _estado = ESTADO_MONITOREO;
        _protocolo.enviarEvento("STATE", "MONITOREO_ACTIVO");
    }

    evaluarTransiciones(temperatura, humedad);

    _ultimaLectura.temperatura = temperatura;
    _ultimaLectura.humedad = humedad;
    _ultimaLectura.timestampMs = ahoraMs;
    _ultimaLectura.estado = (uint8_t)_estado;
    _ultimaLectura.motivoAlarma = (uint8_t)_motivoAlarma;
    _hayLectura = true;
    _oledSucio = true;

    agregarLecturaRam(_ultimaLectura);
    evaluarTendenciaLineal();
    _protocolo.enviarTelemetria(_ultimaLectura, _limites);

    escribirLedActividad(false);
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
            registrarAlarmaEeprom(temp, hum, nuevoMotivo);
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
 * @brief Inserta una lectura en la lista enlazada de memoria RAM.
 */
void CavaMonitor::agregarLecturaRam(const LecturaAmbiental& lectura) {
    _historialRam.agregar(lectura);
}

/**
 * @brief Regresión lineal por mínimos cuadrados (OLS) recorriendo la lista enlazada _historialRam.
 */
void CavaMonitor::evaluarTendenciaLineal() {
    uint8_t nMuestras = _historialRam.cantidad();
    // Se requieren al menos 4 muestras para estimar una tendencia confiable
    if (nMuestras < 4) {
        return;
    }

    const NodoLectura* cabeza = _historialRam.obtenerCabeza();
    if (cabeza == nullptr) {
        return;
    }

    uint32_t t0Ms = cabeza->dato.timestampMs;

    float sumT = 0.0f;
    float sumT2 = 0.0f;
    float sumY = 0.0f;
    float sumTY = 0.0f;
    float ultimoT = 0.0f;

    // Recorrer la lista enlazada desde el nodo más antiguo hasta el más reciente
    for (const NodoLectura* actual = cabeza; actual != nullptr; actual = actual->siguiente) {
        float t = (float)(actual->dato.timestampMs - t0Ms) / 60000.0f;
        float y = actual->dato.temperatura;

        sumT += t;
        sumT2 += t * t;
        sumY += y;
        sumTY += t * y;
        ultimoT = t;
    }

    float n = (float)nMuestras;
    float denom = (n * sumT2) - (sumT * sumT);
    if (denom <= 1e-6f) {
        return;
    }

    // Pendiente m (°C/min) y ordenada al origen b (°C)
    float m = ((n * sumTY) - (sumT * sumY)) / denom;
    float b = (sumY - (m * sumT)) / n;
    float tempFiltrada = (m * ultimoT) + b;

    // Formatear resultados para comprobar funcionamiento por Monitor Serie
    char detalle[48];
    char strPend[12];
    char strMin[12];
    dtostrf(m, 1, 2, strPend);

    if (m > 0.1f && tempFiltrada < _limites.tempMax) {
        float minRestantes = (_limites.tempMax - tempFiltrada) / m;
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

#ifdef ESP32
    // Con 1 LED externo + LED integrado de la placa se distinguen los 4 estados de la FSM:
    // INICIO: placa parpadea | MONITOREO: externo fijo | ALARMA: alternan rápido + buzzer | ERROR: ambos parpadean
    switch (_estado) {
        case ESTADO_INICIO:
            escribirSalidas(false, _estadoParpadeo, false, false);
            break;
        case ESTADO_MONITOREO:
            escribirSalidas(true, false, false, false);
            break;
        case ESTADO_ALARMA:
            escribirSalidas(_estadoParpadeo, !_estadoParpadeo, false, _estadoParpadeo && !_alarmaSilenciada);
            break;
        case ESTADO_ERROR_SENSOR:
            escribirSalidas(_estadoParpadeo, _estadoParpadeo, false, false);
            break;
    }
#else
    switch (_estado) {
        case ESTADO_INICIO:
            escribirSalidas(false, true, false, false);
            break;
        case ESTADO_MONITOREO:
            escribirSalidas(true, false, false, false);
            break;
        case ESTADO_ALARMA:
            escribirSalidas(false, false, _estadoParpadeo, _estadoParpadeo && !_alarmaSilenciada);
            break;
        case ESTADO_ERROR_SENSOR:
            escribirSalidas(false, _estadoParpadeo, !_estadoParpadeo, false);
            break;
    }
#endif
}

/**
 * @brief Aplica los niveles lógicos a los LEDs y al buzzer.
 */
void CavaMonitor::escribirSalidas(bool ledExterno, bool ledPlaca, bool ledAlarma, bool buzzer) {
#ifdef ESP32
    (void)ledAlarma;
    digitalWrite(PIN_LED_EXTERNO, ledExterno ? HIGH : LOW);
    digitalWrite(PIN_LED_PLACA, ledPlaca ? HIGH : LOW);
    digitalWrite(PIN_BUZZER, buzzer ? HIGH : LOW);
#else
    digitalWrite(PIN_LED_VERDE, ledExterno ? HIGH : LOW);
    digitalWrite(PIN_LED_AMARILLO, ledPlaca ? HIGH : LOW);
    digitalWrite(PIN_LED_ROJO, ledAlarma ? HIGH : LOW);
    digitalWrite(PIN_BUZZER, buzzer ? HIGH : LOW);
#endif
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

/**
 * @brief Adaptador estático para enviar el historial almacenado en EEPROM.
 */
void CavaMonitor::onGetHistCallback(void* ctx) {
    static_cast<CavaMonitor*>(ctx)->enviarHistorialEeprom();
}
