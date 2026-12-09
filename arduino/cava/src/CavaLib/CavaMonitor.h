#ifndef CAVA_MONITOR_H
#define CAVA_MONITOR_H

#include <DHT.h>
#include "CavaTypes.h"
#include "DisplayOled.h"
#include "ListaLecturas.h"
#include "ProtocoloSerial.h"

/**
 * @brief Clase principal de control ambiental para la cava (ESP32 + OLED).
 *
 * Coordina la lectura del sensor DHT11, la máquina de estados, el historial en
 * lista enlazada en RAM, la persistencia de límites y última alarma en EEPROM,
 * los LEDs/buzzer, el display OLED y la comunicación bidireccional con Processing.
 */
class CavaMonitor {
public:
    /**
     * @brief Constructor del controlador de monitoreo ambiental.
     */
    CavaMonitor();

    /**
     * @brief Configura pines, display OLED, sensor DHT11, EEPROM, Serial y estado inicial.
     */
    void inicializar();

    /**
     * @brief Ejecuta un ciclo no bloqueante de la máquina de estados y actualiza indicadores.
     * @param ahoraMs Marca de tiempo actual obtenida con millis().
     */
    void actualizar(uint32_t ahoraMs);

    /**
     * @brief Actualiza los límites de alarma validando rangos físicos y los guarda en EEPROM.
     * @param tempMax Nueva temperatura límite en grados Celsius.
     * @param humMax Nueva humedad límite en porcentaje relativo.
     */
    void establecerLimites(float tempMax, float humMax);

    /**
     * @brief Silencia el buzzer de alarma hasta que la condición remita o vuelva a dispararse.
     */
    void silenciarAlarma();

    /**
     * @brief Envía inmediatamente el estado y última lectura por puerto serie.
     */
    void enviarEstadoActual();

private:
    DHT _dht;
    ProtocoloSerial _protocolo;
    DisplayOled _oled;
    ListaLecturas _historialRam;

    EstadoSistema _estado;
    MotivoAlarma _motivoAlarma;
    LimitesAlarma _limites;
    UltimaAlarma _ultimaAlarma;

    LecturaAmbiental _ultimaLectura;
    bool _hayLectura;
    bool _oledSucio;

    uint32_t _ultimoMuestreoMs;
    uint32_t _ultimoParpadeoMs;
    bool _estadoParpadeo;
    bool _alarmaSilenciada;
    uint8_t _erroresConsecutivos;

    /**
     * @brief Carga límites y última alarma desde EEPROM, o inicializa valores por defecto.
     */
    void cargarConfiguracionEeprom();

    /**
     * @brief Persiste los límites configurados y la última alarma en EEPROM.
     */
    void guardarEstadoEeprom();

    /**
     * @brief Realiza la lectura del sensor DHT11 y actualiza la máquina de estados.
     * @param ahoraMs Marca de tiempo actual en milisegundos.
     */
    void ejecutarCicloSensor(uint32_t ahoraMs);

    /**
     * @brief Evalúa los umbrales de temperatura y humedad con histéresis para transicionar estados.
     * @param temp Temperatura actual en °C.
     * @param hum Humedad actual en %.
     */
    void evaluarTransiciones(float temp, float hum);

    /**
     * @brief Calcula la tasa de cambio térmica (°C/min) entre la primera y última muestra
     *        de la lista enlazada y estima los minutos restantes hasta el límite.
     */
    void evaluarTendencia();

    /**
     * @brief Actualiza los LEDs de estado y el buzzer según el estado actual de la FSM.
     * @param ahoraMs Marca de tiempo actual en milisegundos.
     */
    void actualizarIndicadores(uint32_t ahoraMs);

    /**
     * @brief Fija el estado eléctrico de los LEDs indicadores y el buzzer.
     * @param ledExterno Estado del LED externo (GPIO 26).
     * @param ledPlaca Estado del LED integrado en placa (GPIO 16).
     * @param buzzer Estado del buzzer activo (GPIO 13).
     */
    void escribirSalidas(bool ledExterno, bool ledPlaca, bool buzzer);

    // Adaptadores estáticos para callbacks de ProtocoloSerial.
    static void onLimitesCallback(float tempMax, float humMax, void* ctx);
    static void onAckAlarmaCallback(void* ctx);
    static void onGetStatusCallback(void* ctx);
};

#endif // CAVA_MONITOR_H
