/**
 * @file CavaLogic.pde
 * @brief Lógica principal de la aplicación Processing:
 *        máquina de estados, listas enlazadas en memoria, control de límites y protocolo serie.
 */

import java.text.SimpleDateFormat;
import java.util.Date;
import java.util.Locale;

/**
 * Controlador de lógica de negocio, máquina de estados y protocolo serie.
 */
class CavaLogic {

  public static final int MAX_LECTURAS_MEMORIA = 180;
  public static final int MAX_ALARMAS_MEMORIA = 50;

  private final IAlmacenamientoCava almacenamiento;
  private final ICanalSerialCava canalSerial;
  private final SimpleDateFormat formatoFecha = new SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.US);

  private final ListaEnlazada<LecturaCava> lecturas;
  private final ListaEnlazada<AlarmaCava> alarmas;
  private final ListaEnlazada<AlarmaEepromCava> bufferHistorialEeprom;

  private EstadoApp estadoApp;
  private EstadoArduino estadoArduino;
  private MotivoAlarma motivoActual;
  private final LimitesCava limites;
  private final LimitesCava limitesEditables;

  private float temperaturaActual;
  private float humedadActual;
  private boolean hayLectura;
  private boolean pendienteSincronizarLimites;
  private boolean extrayendoHistorialEeprom;
  private String ultimoMensajeSistema;
  private String ultimaTendencia;
  private long ultimoTimestampSimMs;
  private double faseSimulacion;

  /**
   * Inicializa la lógica recuperando los historiales previos en listas enlazadas.
   * @param almacenamiento Implementación de persistencia en disco (append y TXT).
   * @param canalSerial Adaptador de comunicación serie hacia el ESP32 / Arduino.
   */
  CavaLogic(
    IAlmacenamientoCava almacenamiento,
    ICanalSerialCava canalSerial
  ) {
    this.almacenamiento = almacenamiento;
    this.canalSerial = canalSerial;
    this.lecturas = almacenamiento.cargarLecturas(MAX_LECTURAS_MEMORIA);
    this.alarmas = almacenamiento.cargarAlarmas(MAX_ALARMAS_MEMORIA);
    this.bufferHistorialEeprom = new ListaEnlazada<AlarmaEepromCava>();

    this.estadoApp = EstadoApp.DESCONECTADO;
    this.estadoArduino = EstadoArduino.INICIO;
    this.motivoActual = MotivoAlarma.NINGUNA;
    this.limites = new LimitesCava(35.0f, 75.0f);
    this.limitesEditables = new LimitesCava(35.0f, 75.0f);
    this.pendienteSincronizarLimites = false;
    this.extrayendoHistorialEeprom = false;
    this.ultimoMensajeSistema = "Listo. Historial recuperado (" + lecturas.tamano() + " lecturas, " + alarmas.tamano() + " alarmas).";
    this.ultimaTendencia = "Tendencia térmica: esperando >= 4 muestras";
    this.ultimoTimestampSimMs = 0;
    this.faseSimulacion = 0.0;

    LecturaCava ultima = lecturas.obtenerUltimo();
    if (ultima != null) {
      this.temperaturaActual = ultima.temperatura;
      this.humedadActual = ultima.humedad;
      this.hayLectura = true;
    }
  }

  /**
   * Notifica a la máquina de estados el cambio de estado de conexión serie.
   * @param conectado true si se abrió el puerto serie, false al desconectar.
   * @param nombrePuerto Nombre del puerto serie utilizado.
   */
  public void onCambioConexionSerial(boolean conectado, String nombrePuerto) {
    if (conectado) {
      estadoApp = EstadoApp.MONITOREANDO;
      pendienteSincronizarLimites = true;
      ultimoMensajeSistema = "Conectado a " + nombrePuerto + ". Solicitando estado...";
      canalSerial.enviarLinea("GET_STATUS");
    } else {
      estadoApp = EstadoApp.DESCONECTADO;
      pendienteSincronizarLimites = false;
      ultimoMensajeSistema = "Puerto serie desconectado.";
    }
  }

  /**
   * Activa o desactiva el modo de simulación local cuando no hay placa conectada.
   */
  public void alternarSimulacion() {
    if (estadoApp == EstadoApp.MODO_SIMULACION) {
      estadoApp = canalSerial.estaConectado()
        ? EstadoApp.MONITOREANDO
        : EstadoApp.DESCONECTADO;
      motivoActual = MotivoAlarma.NINGUNA;
      ultimoMensajeSistema = "Modo simulación desactivado.";
    } else {
      estadoApp = EstadoApp.MODO_SIMULACION;
      ultimoTimestampSimMs = System.currentTimeMillis();
      ultimoMensajeSistema = "Modo simulación activo (generando muestras cada 2s).";
    }
  }

  /**
   * Actualiza la simulación periódica si la aplicación está en MODO_SIMULACION.
   * @param ahoraMs Tiempo actual del sistema en milisegundos.
   */
  public void actualizar(long ahoraMs) {
    if (estadoApp != EstadoApp.MODO_SIMULACION) {
      return;
    }
    if ((ahoraMs - ultimoTimestampSimMs) >= 2000L) {
      ultimoTimestampSimMs = ahoraMs;
      generarMuestraSimulada();
    }
  }

  /**
   * Procesa una línea recibida desde el ESP32 / Arduino por el puerto serie.
   * @param lineaRaw Cadena recibida terminada en salto de línea.
   */
  public void procesarTramaSerial(String lineaRaw) {
    if (lineaRaw == null) {
      return;
    }
    String linea = lineaRaw.trim();
    if (linea.isEmpty()) {
      return;
    }

    if (linea.startsWith("DATA,")) {
      procesarTramaData(linea.substring(5));
    } else if (linea.startsWith("ACK,LIMITS,")) {
      procesarAckLimites(linea.substring(11));
    } else if (linea.startsWith("EVENT,")) {
      procesarTramaEvento(linea.substring(6));
    } else if (linea.startsWith("HIST,")) {
      procesarTramaHistorialEeprom(linea.substring(5));
    } else if (linea.equals("PONG")) {
      ultimoMensajeSistema = "Comunicación bidireccional verificada (PONG).";
    }
  }

  /**
   * Ajusta los valores editables de límites en la interfaz sin enviarlos aún.
   * @param deltaTemp Incremento/decremento de temperatura límite (°C).
   * @param deltaHum Incremento/decremento de humedad límite (%).
   */
  public void ajustarLimitesEditables(float deltaTemp, float deltaHum) {
    limitesEditables.tempMax = clamp(round1(limitesEditables.tempMax + deltaTemp), 0.0f, 50.0f);
    limitesEditables.humMax = clamp(round1(limitesEditables.humMax + deltaHum), 20.0f, 99.0f);
  }

  /**
   * Establece un preset de límites editable.
   * @param tempMax Temperatura límite sugerida (°C).
   * @param humMax Humedad límite sugerida (%).
   */
  public void aplicarPresetLimites(float tempMax, float humMax) {
    limitesEditables.tempMax = tempMax;
    limitesEditables.humMax = humMax;
  }

  /**
   * Envía los límites editables al ESP32 / Arduino (o los aplica en simulación).
   */
  public void enviarLimitesAlArduino() {
    if (canalSerial.estaConectado()) {
      String cmd = String.format(
        Locale.US,
        "SET_LIMITS,%.1f,%.1f",
        limitesEditables.tempMax,
        limitesEditables.humMax
      );
      canalSerial.enviarLinea(cmd);
      ultimoMensajeSistema = "Límites enviados al ESP32: " + limitesEditables.tempMax + "°C / " + limitesEditables.humMax + "%";
    } else if (estadoApp == EstadoApp.MODO_SIMULACION) {
      limites.tempMax = limitesEditables.tempMax;
      limites.humMax = limitesEditables.humMax;
      ultimoMensajeSistema = "Límites aplicados en simulación: " + limites.tempMax + "°C / " + limites.humMax + "%";
    } else {
      ultimoMensajeSistema = "Conectá el ESP32 o activá Simulación para aplicar límites.";
    }
  }

  /**
   * Envía comando para silenciar el buzzer de alarma en el ESP32 / Arduino.
   */
  public void silenciarAlarma() {
    if (canalSerial.estaConectado()) {
      canalSerial.enviarLinea("ACK_ALARM");
      ultimoMensajeSistema = "Solicitud para silenciar alarma enviada al ESP32.";
    } else if (estadoApp == EstadoApp.MODO_SIMULACION) {
      ultimoMensajeSistema = "Alarma reconocida en modo simulación.";
    }
  }

  /**
   * Solicita al ESP32 / Arduino los eventos de alarma persistidos en su EEPROM para guardarlos en TXT.
   */
  public void solicitarHistorialEeprom() {
    if (canalSerial.estaConectado()) {
      bufferHistorialEeprom.limpiar();
      extrayendoHistorialEeprom = true;
      canalSerial.enviarLinea("GET_HIST");
      ultimoMensajeSistema = "Solicitando historial de alarmas en EEPROM al ESP32...";
    } else {
      ultimoMensajeSistema = "Requiere conexión serie con el ESP32 para extraer la EEPROM.";
    }
  }

  /**
   * Envía un PING al microcontrolador para verificar la comunicación bidireccional.
   */
  public void verificarConexion() {
    if (canalSerial.estaConectado()) {
      canalSerial.enviarLinea("PING");
      ultimoMensajeSistema = "PING enviado al ESP32...";
    } else {
      ultimoMensajeSistema = "Puerto serie desconectado.";
    }
  }

  // ========================================================================
  // Helpers internos
  // ========================================================================

  /**
   * Decodifica una trama DATA recibida desde el ESP32 y registra la muestra.
   */
  private void procesarTramaData(String payload) {
    String[] p = payload.split(",");
    if (p.length < 6) {
      return;
    }
    try {
      float temp = Float.parseFloat(p[0]);
      float hum = Float.parseFloat(p[1]);
      EstadoArduino estArd = EstadoArduino.fromCodigo(Integer.parseInt(p[2]));
      MotivoAlarma motivo = MotivoAlarma.fromCodigo(Integer.parseInt(p[3]));
      float tMax = Float.parseFloat(p[4]);
      float hMax = Float.parseFloat(p[5]);

      limites.tempMax = tMax;
      limites.humMax = hMax;
      if (pendienteSincronizarLimites) {
        limitesEditables.tempMax = tMax;
        limitesEditables.humMax = hMax;
        pendienteSincronizarLimites = false;
      }
      registrarMuestra(temp, hum, estArd, motivo, "ESP32");
    } catch (NumberFormatException ignored) {
      // Ignorar trama corrupta.
    }
  }

  /**
   * Procesa confirmación de límites recibida desde el ESP32.
   */
  private void procesarAckLimites(String payload) {
    String[] p = payload.split(",");
    if (p.length < 2) {
      return;
    }
    try {
      limites.tempMax = Float.parseFloat(p[0]);
      limites.humMax = Float.parseFloat(p[1]);
      limitesEditables.tempMax = limites.tempMax;
      limitesEditables.humMax = limites.humMax;
      ultimoMensajeSistema = "ESP32 confirmó límites: " + limites.tempMax + "°C / " + limites.humMax + "%";
    } catch (NumberFormatException ignored) {
    }
  }

  /**
   * Procesa un evento recibido desde el ESP32 y exporta el TXT al finalizar la extracción EEPROM.
   */
  private void procesarTramaEvento(String payload) {
    String[] p = payload.split(",", 2);
    String codigo = p[0];
    String detalle = (p.length > 1) ? p[1] : "";

    if (codigo.equals("HIST_END")) {
      finalizarExtraccionEepromTxt(false);
    } else if (codigo.equals("HIST_EMPTY")) {
      bufferHistorialEeprom.limpiar();
      finalizarExtraccionEepromTxt(true);
    } else if (codigo.equals("TREND")) {
      ultimaTendencia = "Tendencia: " + detalle.replace(';', ' ').replace('_', ' ');
    } else if (codigo.equals("BOOT")) {
      ultimoMensajeSistema = "ESP32 iniciado correctamente.";
    } else if (codigo.equals("STATE")) {
      ultimoMensajeSistema = "ESP32 en estado: " + detalle.replace('_', ' ');
    } else if (codigo.equals("ALARM_ON")) {
      ultimoMensajeSistema = "ESP32: alarma activada (límite superado).";
    } else if (codigo.equals("ALARM_OFF")) {
      ultimoMensajeSistema = "ESP32: alarma normalizada.";
    } else if (codigo.equals("ACK")) {
      ultimoMensajeSistema = "ESP32: alarma acústica silenciada.";
    } else if (codigo.equals("SENSOR_ERR")) {
      estadoApp = EstadoApp.ERROR_SENSOR;
      ultimoMensajeSistema = "Error de lectura en el sensor DHT11 del ESP32.";
    } else if (codigo.equals("ERR")) {
      ultimoMensajeSistema = "Error reportado por ESP32: " + detalle.replace('_', ' ');
    } else {
      ultimoMensajeSistema = "Evento ESP32 (" + codigo + "): " + detalle.replace('_', ' ');
    }
  }

  /**
   * Guarda en archivo TXT los registros extraídos desde la EEPROM del ESP32.
   */
  private void finalizarExtraccionEepromTxt(boolean vacio) {
    extrayendoHistorialEeprom = false;
    String ahora = formatoFecha.format(new Date());
    boolean ok = almacenamiento.guardarHistorialEepromTxt(bufferHistorialEeprom, ahora);
    String nombreTxt = almacenamiento.getNombreArchivoHistorialEepromTxt();

    if (ok) {
      if (vacio || bufferHistorialEeprom.estaVacia()) {
        ultimoMensajeSistema = "EEPROM sin alarmas registradas. Reporte guardado en " + nombreTxt + ".";
      } else {
        ultimoMensajeSistema = "Historial EEPROM guardado en " + nombreTxt + " (" + bufferHistorialEeprom.tamano() + " alarmas).";
      }
      println(ultimoMensajeSistema);
    } else {
      ultimoMensajeSistema = "Error al guardar el historial EEPROM en " + nombreTxt + ".";
    }
  }

  /**
   * Procesa una entrada del historial circular almacenado en EEPROM.
   */
  private void procesarTramaHistorialEeprom(String payload) {
    String[] p = payload.split(",");
    if (p.length < 4) {
      return;
    }
    try {
      int seq = Integer.parseInt(p[0]);
      float temp = Float.parseFloat(p[1]);
      float hum = Float.parseFloat(p[2]);
      MotivoAlarma motivo = MotivoAlarma.fromCodigo(Integer.parseInt(p[3]));
      if (!extrayendoHistorialEeprom) {
        bufferHistorialEeprom.limpiar();
        extrayendoHistorialEeprom = true;
      }
      bufferHistorialEeprom.agregar(new AlarmaEepromCava(seq, temp, hum, motivo));
      ultimoMensajeSistema = "EEPROM #" + seq + ": " + temp + "°C / " + hum + "% (" + motivo.getDescripcion() + ")";
      println(ultimoMensajeSistema);
    } catch (NumberFormatException ignored) {
    }
  }

  /**
   * Genera una lectura simulada cuando la aplicación está en MODO_SIMULACION.
   */
  private void generarMuestraSimulada() {
    faseSimulacion += 0.35;
    float temp = round1(24.5f + 12.0f * (float)Math.sin(faseSimulacion));
    float hum = round1(66.0f + 12.0f * (float)Math.cos(faseSimulacion * 0.7));

    boolean sobreT = temp > limites.tempMax;
    boolean sobreH = hum > limites.humMax;
    MotivoAlarma motivo = MotivoAlarma.NINGUNA;
    if (sobreT && sobreH) {
      motivo = MotivoAlarma.AMBAS;
    } else if (sobreT) {
      motivo = MotivoAlarma.TEMP_ALTA;
    } else if (sobreH) {
      motivo = MotivoAlarma.HUM_ALTA;
    }

    EstadoArduino estSim = (motivo == MotivoAlarma.NINGUNA)
      ? EstadoArduino.MONITOREO
      : EstadoArduino.ALARMA;

    registrarMuestra(temp, hum, estSim, motivo, "SIMULACION");
  }

  /**
   * Registra una muestra en la lista enlazada y en archivo CSV, evaluando transición de alarma.
   */
  private void registrarMuestra(
    float temp,
    float hum,
    EstadoArduino estArd,
    MotivoAlarma motivo,
    String origen
  ) {
    String ahora = formatoFecha.format(new Date());
    this.temperaturaActual = temp;
    this.humedadActual = hum;
    this.hayLectura = true;
    this.estadoArduino = estArd;

    boolean esNuevaAlarma = (motivo != MotivoAlarma.NINGUNA) && (motivo != this.motivoActual);
    this.motivoActual = motivo;

    if (estadoApp != EstadoApp.MODO_SIMULACION) {
      if (estArd == EstadoArduino.ERROR_SENSOR) {
        estadoApp = EstadoApp.ERROR_SENSOR;
      } else if (motivo != MotivoAlarma.NINGUNA) {
        estadoApp = EstadoApp.ALARMA_ACTIVA;
      } else {
        estadoApp = EstadoApp.MONITOREANDO;
      }
    }

    LecturaCava lectura = new LecturaCava(ahora, temp, hum, estArd, motivo);
    lecturas.agregarAcotado(lectura, MAX_LECTURAS_MEMORIA);
    almacenamiento.guardarLectura(lectura);

    if (esNuevaAlarma) {
      AlarmaCava alarma = new AlarmaCava(
        ahora, temp, hum, limites.tempMax, limites.humMax, motivo, origen
      );
      alarmas.agregarAcotado(alarma, MAX_ALARMAS_MEMORIA);
      almacenamiento.guardarAlarma(alarma);
      ultimoMensajeSistema = "ALARMA (" + motivo.getDescripcion() + ") registrada en CSV.";
    }
  }

  /**
   * Acota un valor flotante dentro del rango [min, max].
   */
  private float clamp(float v, float min, float max) {
    return Math.max(min, Math.min(max, v));
  }

  /**
   * Redondea un flotante a un decimal.
   */
  private float round1(float v) {
    return Math.round(v * 10.0f) / 10.0f;
  }

  // ========================================================================
  // Getters para la vista (CavaUI)
  // ========================================================================

  /** @return Estado actual de la aplicación en Processing. */
  public EstadoApp getEstadoApp() { return estadoApp; }
  /** @return Último estado reportado por el ESP32 / Arduino. */
  public EstadoArduino getEstadoArduino() { return estadoArduino; }
  /** @return Motivo de alarma vigente. */
  public MotivoAlarma getMotivoActual() { return motivoActual; }
  /** @return Límites de alarma aplicados actualmente. */
  public LimitesCava getLimites() { return limites; }
  /** @return Límites en edición desde la interfaz gráfica. */
  public LimitesCava getLimitesEditables() { return limitesEditables; }
  /** @return Última temperatura registrada en °C. */
  public float getTemperaturaActual() { return temperaturaActual; }
  /** @return Última humedad ambiental registrada en %. */
  public float getHumedadActual() { return humedadActual; }
  /** @return true si ya existe al menos una lectura disponible. */
  public boolean isHayLectura() { return hayLectura; }
  /** @return Último mensaje de estado para la barra inferior. */
  public String getUltimoMensajeSistema() { return ultimoMensajeSistema; }
  /** @return Último resumen de tendencia térmica calculada en el ESP32. */
  public String getUltimaTendencia() { return ultimaTendencia; }
  /** @return Colección en lista enlazada de lecturas ambientales. */
  public ListaEnlazada<LecturaCava> getLecturas() { return lecturas; }
  /** @return Colección en lista enlazada de eventos de alarma. */
  public ListaEnlazada<AlarmaCava> getAlarmas() { return alarmas; }
  /** @return Última alarma registrada o null si aún no hay ninguna. */
  public AlarmaCava getUltimaAlarma() { return alarmas.obtenerUltimo(); }
  /** @return true si hay una condición de alarma activa para mostrar alerta visual. */
  public boolean isAlarmaVisualActiva() { return motivoActual != MotivoAlarma.NINGUNA; }
}
