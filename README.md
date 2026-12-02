# Proyecto Final Informática II — Monitor Ambiental para Cava (Tema 2)

Sistema de monitoreo ambiental para cava con lectura de **temperatura** y **humedad** mediante Arduino (`DHT11`) y visualización/configuración bidireccional en **Processing**. Permite definir límites de temperatura y humedad desde la interfaz gráfica, activar alarmas locales y visuales cuando se superan los umbrales, y almacenar tanto las lecturas como las alarmas en archivos (modo `append`).

## Estructura del repositorio

```text
proyectocava/
├── README.md
├── Tema 2.pdf
├── ejemplos-diagramas-funcionales-del-sistema/
├── arduino/
│   └── cava/
│       ├── cava.ino                         # Sketch principal (setup / loop no bloqueante)
│       └── src/
│           └── CavaLib/                     # Librería propia en Arduino
│               ├── CavaTypes.h              # Declaración de tipos, pines, enums y structs
│               ├── ProtocoloSerial.h / .cpp # Comunicación serie bidireccional
│               └── CavaMonitor.h / .cpp     # Máquina de estados, DHT11, LEDs, RAM y EEPROM
└── processing/
    └── cava/
        ├── cava.pde                         # Sketch principal y puente Serial
        ├── CavaUI.pde                       # Interfaz gráfica, gráfico histórico y controles
        ├── CavaTypes.pde                    # Declaración de tipos, enums e interfaces
        ├── CavaStorage.pde                  # Persistencia CSV en modo append y recuperación
        └── CavaLogic.pde                    # Máquina de estados, contenedores y lógica
```

## Conexión de Hardware (Arduino)

| Componente | Pin Arduino | Función |
| :--- | :---: | :--- |
| Sensor `DHT11` (DATA) | `D2` | Lectura de temperatura y humedad ambiental |
| LED Verde | `D8` | Estado `MONITOREO` (valores dentro de rango) |
| LED Amarillo | `D9` | Estado `INICIO` / alterna en `ERROR_SENSOR` |
| LED Rojo | `D10` | Parpadea en `ALARMA` / alterna en `ERROR_SENSOR` |
| Buzzer (actuador) | `D11` | Alarma sonora intermitente (silenciable con `ACK_ALARM`) |
| LED integrado | `LED_BUILTIN` (`D13`) | Pulso de actividad durante el muestreo |

> **Nota:** Los pines y valores por defecto están centralizados en `arduino/cava/src/CavaLib/CavaTypes.h` (incluye reasignación automática de GPIOs seguros para `ESP32`). Ver el detalle completo de cableado y subida con `arduino-cli` en `instrucciones_cableado_y_subida.txt`.

## Protocolo Serial Bidireccional (`9600 bps`)

### Arduino → Processing
- `DATA,<temp>,<hum>,<estado>,<motivoAlarma>,<tempMax>,<humMax>`
- `EVENT,<codigo>,<detalle>` (ej. `BOOT`, `STATE`, `ALARM_ON`, `ALARM_OFF`, `SENSOR_ERR`, `ACK`)
- `ACK,LIMITS,<tempMax>,<humMax>`
- `HIST,<secuencia>,<temp>,<hum>,<motivo>`
- `PONG`

### Processing → Arduino
- `SET_LIMITS,<tempMax>,<humMax>` — Actualiza los límites de alarma y los guarda en EEPROM.
- `ACK_ALARM` — Silencia el buzzer manteniendo la indicación visual de alarma.
- `GET_STATUS` — Solicita la última lectura y límites vigentes.
- `GET_HIST` — Recupera el registro circular de alarmas guardado en EEPROM.
- `PING` — Verifica conectividad (`PONG`).

## Máquina de Estados (FSM)

- **Arduino (`EstadoSistema`):** `ESTADO_INICIO` → `ESTADO_MONITOREO` ⇄ `ESTADO_ALARMA` / `ESTADO_ERROR_SENSOR`
- **Processing (`EstadoApp`):** `DESCONECTADO`, `MONITOREANDO`, `ALARMA_ACTIVA`, `ERROR_SENSOR`, `MODO_SIMULACION` (permite probar la interfaz y los archivos CSV sin placa conectada presionando `S`).

## Persistencia de Datos (Modo Append)

- **Processing:** guarda cada lectura en `processing/cava/data/lecturas_cava.csv` y cada evento de alarma en `processing/cava/data/alarmas_cava.csv` en modo `append`, recuperando el historial previo al iniciar la aplicación. Además, el botón **EEPROM -> .txt** solicita las alarmas persistidas en la EEPROM del Arduino (`GET_HIST`) y las exporta a `processing/cava/data/historial_alarmas_eeprom.txt`.
- **Arduino:** persiste los límites de alarma y un historial circular de las últimas 16 alarmas en la `EEPROM` interna.

## Compilación y Ejecución

### Arduino
```bash
arduino-cli compile --fqbn arduino:avr:uno arduino/cava
```
*(También puede abrirse `arduino/cava/cava.ino` directamente desde Arduino IDE).*

### Processing
1. Abrir `processing/cava/cava.pde` en Processing IDE (con la librería estándar `Serial`), o ejecutar desde la raíz del proyecto:
   ```bash
   processing cli --sketch="$PWD/processing/cava" --run
   ```
2. Seleccionar el puerto serie con el botón **Puerto** y presionar **Conectar** (o presionar **Simulación (S)** para probar sin hardware).

## Requisitos de la cátedra cubiertos

- Comunicación bidireccional Arduino ↔ PC por puerto serie.
- Interfaz gráfica en Processing con gráfico en tiempo real, configuración de límites y alertas.
- Lectura de sensor (`DHT11`), LEDs indicadores de estado y actuador de alarma (`buzzer`).
- Máquina de estados finitos en Arduino y en Processing.
- Clases y librerías propias separando declaración de tipos (`CavaTypes.h`, `CavaTypes.pde`) de la lógica.
- Almacenamiento persistente en modo `append` y recuperación de datos previos.
- Contenedores en memoria (`LecturaAmbiental[]` circular en Arduino; `ArrayList` en Processing).
- Documentación en encabezado de funciones y versionado en Git/GitHub.
