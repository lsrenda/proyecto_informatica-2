#ifndef CAVA_MONITOR_H
#define CAVA_MONITOR_H

#include <DHT.h>
#include "CavaTypes.h"
#include "ProtocoloSerial.h"

/**
 * @brief Clase principal de control de la cava: sensores, actuadores, FSM y persistencia.
 */
class CavaMonitor {
public:
    /**
     * @brief Constructor del controlador de monitoreo ambiental.
     */
    CavaMonitor();

    /**
     * @brief Configura pines, sensor DHT, EEPROM, comunicación serie y estado inicial.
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

    /**
     * @brief Recupera y envía por Serial los eventos de alarma guardados en EEPROM.
     */
    void enviarHistorialEeprom();

private:
    DHT _dht;
    ProtocoloSerial _protocolo;

    EstadoSistema _estado;
    MotivoAlarma _motivoAlarma;
    LimitesAlarma _limites;

    // Contenedor en memoria RAM (arreglo circular de lecturas).
    LecturaAmbiental _historialRam[MAX_HISTORIAL_RAM];
    uint8_t _indiceRam;
    uint8_t _cantidadRam;
    LecturaAmbiental _ultimaLectura;

    uint32_t _ultimoMuestreoMs;
    uint32_t _ultimoParpadeoMs;
    bool _estadoParpadeo;
    bool _alarmaSilenciada;
    uint8_t _erroresConsecutivos;

    /**
     * @brief Carga límites y contadores desde EEPROM, o inicializa valores por defecto.
     */
    void cargarConfiguracionEeprom();

    /**
     * @brief Persiste la estructura de configuración y contadores en EEPROM.
     */
    void guardarConfiguracionEeprom();

    /**
     * @brief Agrega una alarma al registro circular en EEPROM sin borrar las anteriores.
     * @param temperatura Temperatura medida al momento de la alarma.
     * @param humedad Humedad medida al momento de la alarma.
     * @param motivo Código del motivo de alarma.
     */
    void registrarAlarmaEeprom(float temperatura, float humedad, MotivoAlarma motivo);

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
     * @brief Almacena una lectura en el arreglo circular de memoria RAM.
     * @param lectura Estructura con la medición a guardar.
     */
    void agregarLecturaRam(const LecturaAmbiental& lectura);

    /**
     * @brief Actualiza los LEDs de estado y el buzzer según el estado actual de la FSM.
     * @param ahoraMs Marca de tiempo actual en milisegundos.
     */
    void actualizarIndicadores(uint32_t ahoraMs);

    /**
     * @brief Fija el estado eléctrico de los tres LEDs indicadores y el buzzer.
     */
    void escribirSalidas(bool verde, bool amarillo, bool rojo, bool buzzer);

    // Adaptadores estáticos para callbacks de ProtocoloSerial.
    static void onLimitesCallback(float tempMax, float humMax, void* ctx);
    static void onAckAlarmaCallback(void* ctx);
    static void onGetStatusCallback(void* ctx);
    static void onGetHistCallback(void* ctx);
};

#endif // CAVA_MONITOR_H
