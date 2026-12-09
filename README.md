# Proyecto Final Informática II — Monitor Ambiental para Cava (Tema 2)

Sistema de monitoreo ambiental para cava basado en **ESP32 con display OLED integrado (`SSD1306` 128x64)** y sensor **`DHT11`**, con comunicación bidireccional e interfaz gráfica en **Processing**. Permite visualizar en el OLED local la temperatura (°C), humedad (%) y la última alarma junto con su razón, configurar límites desde Processing, activar alarmas acústicas y visuales cuando se superan los umbrales, y almacenar lecturas y alarmas en archivos (modo `append`).

> **Nota de hardware:** El módulo objetivo es un **Wemos / Lolin ESP32 OLED con porta-batería 18650** (`SDA = GPIO 5`, `SCL = GPIO 4`). El porta-batería de litio está averiado y **no se utiliza**; la placa se alimenta exclusivamente por puerto **USB**.

## Estructura del repositorio

```text
proyectocava/
├── README.md
├── Tema 2.pdf
├── clases.txt
├── instrucciones_cableado_y_subida.txt
├── ejemplos-diagramas-funcionales-del-sistema/
├── arduino/
│   └── cava/
│       ├── cava.ino                             # Sketch principal (setup / loop no bloqueante)
│       └── src/
│           └── CavaLib/                         # Librería propia en C++ (Arduino / ESP32)
│               ├── CavaTypes.h                  # Declaración de tipos, pines, enums y structs
│               ├── ListaLecturas.h / .cpp       # Lista enlazada simple acotada en RAM
│               ├── DisplayOled.h / .cpp         # Controlador OLED I2C SSD1306 (128x64)
│               ├── ProtocoloSerial.h / .cpp     # Comunicación serie bidireccional
│               └── CavaMonitor.h / .cpp         # Máquina de estados, DHT11, LEDs y EEPROM
└── processing/
    └── cava/
        ├── cava.pde                             # Sketch principal y puente Serial
        ├── CavaTypes.pde                        # Tipos, enums, interfaces y ListaEnlazada<T>
        ├── CavaStorage.pde                      # Persistencia CSV en modo append y recuperación
        ├── CavaLogic.pde                        # Máquina de estados, listas enlazadas y lógica
        └── CavaUI.pde                           # Interfaz gráfica, gráfico histórico y controles
```

## Conexión de Hardware (ESP32 OLED 18650 — Alimentación USB)

| Componente | Pin ESP32 | Notas |
| :--- | :---: | :--- |
| Display OLED `SSD1306` (`0x3C`) | `GPIO 5` (`SDA`) / `GPIO 4` (`SCL`) | Integrado en la placa |
| Sensor `DHT11` (`VCC` / `GND` / `DATA`) | `3V3` / `GND` / `GPIO 25` | Alimentar a **3.3V** (no 5V) |
| LED externo único (ánodo vía 220–330 Ω) | `GPIO 26` | Cátodo a `GND` |
| LED integrado en placa | `GPIO 16` | Pulso de muestreo e indicación de estados |
| Buzzer activo (`+` / `-`) | `GPIO 13` / `GND` | Alarma sonora intermitente (silenciable con `ACK_ALARM`) |
| Porta-batería 18650 | *(Sin uso)* | Roto / desconectado; alimentar por USB |

### Indicadores LED y Display OLED

- **OLED 128x64:** muestra el estado del sistema, límites vigentes, **temperatura en °C**, **humedad en %** y la **última alarma registrada junto con su razón** (incluyendo recuperación desde `EEPROM` tras reinicios).
- **LEDs (externo + placa):**
  - `ESTADO_INICIO`: LED de placa parpadea; LED externo apagado.
  - `ESTADO_MONITOREO`: LED externo encendido fijo; LED de placa pulsa en cada lectura del `DHT11`.
  - `ESTADO_ALARMA`: LED externo y de placa alternan rápidamente + buzzer intermitente.
  - `ESTADO_ERROR_SENSOR`: ambos LEDs parpadean en sincronía (tras 3 fallos consecutivos del `DHT11`).

> Los pines están centralizados en `arduino/cava/src/CavaLib/CavaTypes.h` (con soporte alternativo para Arduino Uno/Nano en el bloque `#else`). Ver el detalle completo en `instrucciones_cableado_y_subida.txt`.

## Protocolo Serial Bidireccional (`9600 bps`)

### ESP32 / Arduino → Processing
- `DATA,<temp>,<hum>,<estado>,<motivoAlarma>,<tempMax>,<humMax>`
- `EVENT,<codigo>,<detalle>` (ej. `BOOT`, `STATE`, `ALARM_ON`, `ALARM_OFF`, `SENSOR_ERR`, `ACK`, `TREND`)
- `ACK,LIMITS,<tempMax>,<humMax>`
- `HIST,<secuencia>,<temp>,<hum>,<motivo>`
- `PONG`

### Processing → ESP32 / Arduino
- `SET_LIMITS,<tempMax>,<humMax>` — Actualiza los límites de alarma y los guarda en `EEPROM`.
- `ACK_ALARM` — Silencia el buzzer manteniendo la indicación visual en LEDs y OLED.
- `GET_STATUS` — Solicita la última lectura y límites vigentes.
- `GET_HIST` — Recupera el registro circular de alarmas guardado en `EEPROM`.
- `PING` — Verifica conectividad (`PONG`).

## Máquina de Estados (FSM)

- **ESP32 (`EstadoSistema`):** `ESTADO_INICIO` → `ESTADO_MONITOREO` ⇄ `ESTADO_ALARMA` / `ESTADO_ERROR_SENSOR`
- **Processing (`EstadoApp`):** `DESCONECTADO`, `MONITOREANDO`, `ALARMA_ACTIVA`, `ERROR_SENSOR`, `MODO_SIMULACION` (permite probar la interfaz y los archivos CSV sin placa conectada presionando `S`).

## Persistencia de Datos (Modo Append)

- **Processing:** guarda cada lectura en `processing/cava/data/lecturas_cava.csv` y cada evento de alarma en `processing/cava/data/alarmas_cava.csv` en modo `append` (UTF-8), recuperando el historial previo al iniciar la aplicación. El botón **EEPROM -> .txt** solicita las alarmas persistidas en la EEPROM del ESP32 (`GET_HIST`) y las exporta a `processing/cava/data/historial_alarmas_eeprom.txt`.
- **ESP32:** persiste los límites de alarma y un historial circular de las últimas 16 alarmas en la `EEPROM` emulada en flash (`EEPROM.begin(512)` + `EEPROM.commit()`).

## Compilación y Ejecución

### ESP32
```bash
arduino-cli compile --fqbn esp32:esp32:esp32 --output-dir build/esp32 arduino/cava
```
*(También compatible con `--fqbn esp32:esp32:WeMosBat` o `--fqbn esp32:esp32:lolin32`, o abriendo `arduino/cava/cava.ino` en Arduino IDE).*

### Processing
1. Abrir `processing/cava/cava.pde` en Processing IDE (con la librería estándar `Serial`), o ejecutar desde la raíz del proyecto:
   ```bash
   processing cli --sketch="$PWD/processing/cava" --run
   ```
2. Seleccionar el puerto serie (`/dev/ttyUSB0` o `/dev/ttyACM0`) con el botón **Puerto** y presionar **Conectar** (o presionar **Simulación (S)** para probar sin hardware).

## Requisitos de la cátedra cubiertos

- Comunicación bidireccional ESP32/Arduino ↔ PC por puerto serie.
- Interfaz gráfica en Processing con tarjetas de lectura, gráfico histórico en tiempo real, tendencia térmica, configuración de límites y panel de alarmas.
- Lectura de sensor (`DHT11`), visualización local en `OLED SSD1306`, LEDs indicadores de estado y actuador de alarma (`buzzer`).
- Máquina de estados finitos en ESP32/Arduino y en Processing.
- Clases y librerías propias separando declaración de tipos (`CavaTypes.h`, `CavaTypes.pde`) de la lógica.
- Contenedores en memoria con **listas enlazadas** propias (`ListaLecturas` en C++ / `ListaEnlazada<T>` en Processing).
- Almacenamiento persistente en archivos en modo `append` con recuperación al iniciar.
- Documentación en encabezado de cada función y versionado en Git/GitHub.
