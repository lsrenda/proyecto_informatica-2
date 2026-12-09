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

  private EstadoApp estadoApp;
  private EstadoArduino estadoArduino;
  private MotivoAlarma motivoActual;
  private final LimitesCava limites;
  private final LimitesCava limitesEditables;

  private float temperaturaActual;
  private float humedadActual;
  private boolean hayLectura;
  private boolean pendienteSincronizarLimites;
  private String ultimoMensajeSistema;
  private String ultimaTendencia;

  /**
   * Inicializa la lógica recuperando los historiales previos en listas enlazadas.
   * @param almacenamiento Implementación de persistencia en disco (modo append).
   * @param canalSerial Adaptador de comunicación serie hacia el ESP32.
   */
  CavaLogic(
    IAlmacenamientoCava almacenamiento,
    ICanalSerialCava canalSerial
  ) {
    this.almacenamiento = almacenamiento;
    this.canalSerial = canalSerial;
    this.lecturas = almacenamiento.cargarLecturas(MAX_LECTURAS_MEMORIA);
    this.alarmas = almacenamiento.cargarAlarmas(MAX_ALARMAS_MEMORIA);

    this.estadoApp = EstadoApp.DESCONECTADO;
    this.estadoArduino = EstadoArduino.INICIO;
    this.motivoActual = MotivoAlarma.NINGUNA;
    this.limites = new LimitesCava(35.0f, 75.0f);
    this.limitesEditables = new LimitesCava(35.0f, 75.0f);
    this.pendienteSincronizarLimites = false;
    this.ultimoMensajeSistema = "Listo. Historial recuperado (" + lecturas.tamano() + " lecturas, " + alarmas.tamano() + " alarmas).";
    this.ultimaTendencia = "Tendencia térmica: esperando >= 4 muestras";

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
   * Procesa una línea recibida desde el ESP32 por el puerto serie.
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
    float nuevaT = Math.round((limitesEditables.tempMax + deltaTemp) * 10.0f) / 10.0f;
    float nuevaH = Math.round((limitesEditables.humMax + deltaHum) * 10.0f) / 10.0f;
    limitesEditables.tempMax = constrain(nuevaT, 0.0f, 50.0f);
    limitesEditables.humMax = constrain(nuevaH, 20.0f, 99.0f);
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
   * Envía los límites editables al ESP32.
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
    } else {
      ultimoMensajeSistema = "Conectá el ESP32 para aplicar límites.";
    }
  }

  /**
   * Envía comando para silenciar el buzzer de alarma en el ESP32.
   */
  public void silenciarAlarma() {
    if (canalSerial.estaConectado()) {
      canalSerial.enviarLinea("ACK_ALARM");
      ultimoMensajeSistema = "Solicitud para silenciar alarma enviada al ESP32.";
    } else {
      ultimoMensajeSistema = "Puerto serie desconectado.";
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
      registrarMuestra(temp, hum, estArd, motivo);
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
   * Procesa un evento recibido desde el ESP32.
   */
  private void procesarTramaEvento(String payload) {
    String[] p = payload.split(",", 2);
    String codigo = p[0];
    String detalle = (p.length > 1) ? p[1] : "";

    if (codigo.equals("TREND")) {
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
   * Registra una muestra en la lista enlazada y en archivo CSV, evaluando transición de alarma.
   */
  private void registrarMuestra(
    float temp,
    float hum,
    EstadoArduino estArd,
    MotivoAlarma motivo
  ) {
    String ahora = formatoFecha.format(new Date());
    this.temperaturaActual = temp;
    this.humedadActual = hum;
    this.hayLectura = true;
    this.estadoArduino = estArd;

    boolean esNuevaAlarma = (motivo != MotivoAlarma.NINGUNA) && (motivo != this.motivoActual);
    this.motivoActual = motivo;

    if (estArd == EstadoArduino.ERROR_SENSOR) {
      estadoApp = EstadoApp.ERROR_SENSOR;
    } else if (motivo != MotivoAlarma.NINGUNA) {
      estadoApp = EstadoApp.ALARMA_ACTIVA;
    } else {
      estadoApp = EstadoApp.MONITOREANDO;
    }

    LecturaCava lectura = new LecturaCava(ahora, temp, hum, estArd, motivo);
    lecturas.agregarAcotado(lectura, MAX_LECTURAS_MEMORIA);
    almacenamiento.guardarLectura(lectura);

    if (esNuevaAlarma) {
      AlarmaCava alarma = new AlarmaCava(
        ahora, temp, hum, limites.tempMax, limites.humMax, motivo, "ESP32"
      );
      alarmas.agregarAcotado(alarma, MAX_ALARMAS_MEMORIA);
      almacenamiento.guardarAlarma(alarma);
      ultimoMensajeSistema = "ALARMA (" + motivo.getDescripcion() + ") registrada en CSV.";
    }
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
