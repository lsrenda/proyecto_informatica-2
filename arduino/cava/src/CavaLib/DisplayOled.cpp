#include "DisplayOled.h"
#include <stdio.h>
#include <stdlib.h>

/**
 * @brief Constructor que prepara la instancia SSD1306 en 128x64 sin reset externo.
 */
DisplayOled::DisplayOled()
    : _disponible(false)
#ifdef ESP32
      ,
      _display(OLED_ANCHO, OLED_ALTO, &Wire, OLED_RESET_PIN)
#endif
{
}

/**
 * @brief Configura Wire con los pines del OLED integrado y dibuja pantalla de arranque.
 */
bool DisplayOled::inicializar(uint8_t pinSda, uint8_t pinScl, uint8_t direccionI2c) {
#ifdef ESP32
    Wire.begin(pinSda, pinScl);
    if (!_display.begin(SSD1306_SWITCHCAPVCC, direccionI2c, false, false)) {
        _disponible = false;
        return false;
    }

    _disponible = true;
    _display.setRotation(2);  // Invierte la pantalla 180° respecto a la orientación base
    _display.cp437(true);
    _display.clearDisplay();
    _display.setTextWrap(false);
    _display.setTextColor(SSD1306_WHITE);

    _display.setTextSize(1);
    _display.setCursor(16, 12);
    _display.println(F("CAVA MONITOR ESP32"));
    _display.drawFastHLine(10, 24, 108, SSD1306_WHITE);
    _display.setCursor(18, 34);
    _display.println(F("Iniciando DHT11..."));
    _display.setCursor(18, 48);
    _display.println(F("Alimentacion: USB"));
    _display.display();
    return true;
#else
    (void)pinSda;
    (void)pinScl;
    (void)direccionI2c;
    _disponible = false;
    return false;
#endif
}

/**
 * @brief Indica si la pantalla OLED respondió correctamente en la inicialización.
 */
bool DisplayOled::estaDisponible() const {
    return _disponible;
}

/**
 * @brief Actualiza los 128x64 píxeles con temperatura (°C), humedad (%) y última alarma.
 */
void DisplayOled::mostrarEstado(
    EstadoSistema estado,
    const LecturaAmbiental& lectura,
    bool hayLectura,
    const LimitesAlarma& limites,
    const UltimaAlarma& ultimaAlarma,
    bool parpadeo
) {
#ifdef ESP32
    if (!_disponible) {
        return;
    }

    _display.clearDisplay();

    // 1. Barra superior: Estado del sistema y límites configurados
    bool invertirHeader = (estado == ESTADO_ALARMA) && parpadeo;
    if (invertirHeader) {
        _display.fillRect(0, 0, OLED_ANCHO, 11, SSD1306_WHITE);
        _display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
    } else {
        _display.setTextColor(SSD1306_WHITE);
    }

    char bufLim[20];
    snprintf(bufLim, sizeof(bufLim), "Max:%dC/%d%%", (int)(limites.tempMax + 0.5f), (int)(limites.humMax + 0.5f));

    _display.setTextSize(1);
    _display.setCursor(2, 2);
    _display.print(textoEstadoCorto(estado));
    _display.setCursor(62, 2);
    _display.print(bufLim);

    _display.setTextColor(SSD1306_WHITE);
    _display.drawFastHLine(0, 12, OLED_ANCHO, SSD1306_WHITE);

    // 2. Bloque central: Temperatura (°C) a la izquierda y Humedad (%) a la derecha
    _display.setTextSize(1);
    _display.setCursor(2, 15);
    _display.print(F("TEMP (C)"));
    _display.setCursor(70, 15);
    _display.print(F("HUM (%)"));

    char strTemp[10];
    char strHum[10];
    if (hayLectura && estado != ESTADO_ERROR_SENSOR) {
        dtostrf(lectura.temperatura, 1, 1, strTemp);
        dtostrf(lectura.humedad, 1, 1, strHum);
    } else {
        snprintf(strTemp, sizeof(strTemp), "--.-");
        snprintf(strHum, sizeof(strHum), "--.-");
    }

    // Temperatura en fuente grande + símbolo °C
    _display.setTextSize(2);
    _display.setCursor(2, 24);
    _display.print(strTemp);
    _display.setTextSize(1);
    _display.write((uint8_t)248); // Carácter CP437 para '°'
    _display.print('C');

    // Separador vertical entre Temp y Hum
    _display.drawFastVLine(65, 14, 26, SSD1306_WHITE);

    // Humedad en fuente grande + símbolo %
    _display.setTextSize(2);
    _display.setCursor(70, 24);
    _display.print(strHum);
    _display.setTextSize(1);
    _display.print('%');

    _display.drawFastHLine(0, 41, OLED_ANCHO, SSD1306_WHITE);

    // 3. Bloque inferior: Última alarma registrada y su razón
    _display.setTextSize(1);
    if (!ultimaAlarma.existe) {
        _display.setCursor(2, 44);
        _display.print(F("Ult.alarma: Ninguna"));
        _display.setCursor(2, 54);
        _display.print(F("Razon: Sin eventos"));
    } else {
        char strAlTemp[10];
        char strAlHum[10];
        char lineaAlarma[24];
        dtostrf(ultimaAlarma.temperatura, 1, 1, strAlTemp);
        dtostrf(ultimaAlarma.humedad, 1, 1, strAlHum);

        const char* prefijo = (estado == ESTADO_ALARMA) ? "ACT#" : "ULT#";
        snprintf(
            lineaAlarma,
            sizeof(lineaAlarma),
            "%s%lu:%sC %s%%",
            prefijo,
            (unsigned long)ultimaAlarma.secuencia,
            strAlTemp,
            strAlHum
        );

        _display.setCursor(2, 44);
        _display.print(lineaAlarma);
        _display.setCursor(2, 54);
        _display.print(F("Razon:"));
        _display.print(textoRazonAlarma(ultimaAlarma.motivo));
    }

    _display.display();
#else
    (void)estado;
    (void)lectura;
    (void)hayLectura;
    (void)limites;
    (void)ultimaAlarma;
    (void)parpadeo;
#endif
}

#ifdef ESP32
/**
 * @brief Convierte el enum EstadoSistema en una etiqueta compacta para el OLED.
 */
const char* DisplayOled::textoEstadoCorto(EstadoSistema estado) const {
    switch (estado) {
        case ESTADO_INICIO:
            return "INICIO";
        case ESTADO_MONITOREO:
            return "MONITOREO";
        case ESTADO_ALARMA:
            return "!ALARMA!";
        case ESTADO_ERROR_SENSOR:
            return "ERR DHT11";
        default:
            return "CAVA";
    }
}

/**
 * @brief Convierte MotivoAlarma en una descripción breve que quepa en 128px.
 */
const char* DisplayOled::textoRazonAlarma(MotivoAlarma motivo) const {
    switch (motivo) {
        case ALARMA_TEMP_ALTA:
            return "Temp. alta";
        case ALARMA_HUM_ALTA:
            return "Hum. alta";
        case ALARMA_AMBAS:
            return "Temp y Hum";
        case ALARMA_NINGUNA:
        default:
            return "Sin alarma";
    }
}
#endif
