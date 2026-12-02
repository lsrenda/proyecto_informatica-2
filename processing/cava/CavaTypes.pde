/**
 * @file CavaTypes.pde
 * @brief Tipos de datos, enumeraciones e interfaces de la librería CavaLib para Processing.
 *
 * Separa la declaración de tipos del comportamiento, persistencia e interfaz gráfica.
 */

import java.util.ArrayList;

/**
 * Estados principales de la máquina de estados en Processing.
 */
enum EstadoApp {
  DESCONECTADO("DESCONECTADO"),
  MONITOREANDO("MONITOREANDO"),
  ALARMA_ACTIVA("ALARMA ACTIVA"),
  ERROR_SENSOR("ERROR SENSOR"),
  MODO_SIMULACION("SIMULACIÓN");

  private final String etiqueta;

  /**
   * Construye el estado de la aplicación con su etiqueta visible.
   */
  EstadoApp(String etiqueta) {
    this.etiqueta = etiqueta;
  }

  /**
   * @return Etiqueta legible del estado para mostrar en la interfaz.
   */
  public String getEtiqueta() {
    return etiqueta;
  }
}

/**
 * Estados reportados por la máquina de estados del Arduino.
 */
enum EstadoArduino {
  INICIO(0, "INICIO"),
  MONITOREO(1, "MONITOREO"),
  ALARMA(2, "ALARMA"),
  ERROR_SENSOR(3, "ERROR_SENSOR");

  private final int codigo;
  private final String nombre;

  /**
   * Construye un estado de Arduino asociado a su código serie y nombre.
   */
  EstadoArduino(int codigo, String nombre) {
    this.codigo = codigo;
    this.nombre = nombre;
  }

  /**
   * @return Código numérico del estado en el protocolo serie.
   */
  public int getCodigo() {
    return codigo;
  }

  /**
   * @return Nombre legible del estado del Arduino.
   */
  public String getNombre() {
    return nombre;
  }

  /**
   * Convierte un código numérico recibido por Serial en EstadoArduino.
   * @param codigo Valor entero recibido en la trama DATA.
   * @return Enumeración correspondiente o INICIO por defecto.
   */
  public static EstadoArduino fromCodigo(int codigo) {
    for (EstadoArduino e : values()) {
      if (e.codigo == codigo) {
        return e;
      }
    }
    return INICIO;
  }
}

/**
 * Motivo de activación de alarma ambiental.
 */
enum MotivoAlarma {
  NINGUNA(0, "Sin alarma"),
  TEMP_ALTA(1, "Temperatura superior al límite"),
  HUM_ALTA(2, "Humedad superior al límite"),
  AMBAS(3, "Temperatura y humedad sobre el límite");

  private final int codigo;
  private final String descripcion;

  /**
   * Construye un motivo de alarma con código y descripción legible.
   */
  MotivoAlarma(int codigo, String descripcion) {
    this.codigo = codigo;
    this.descripcion = descripcion;
  }

  /**
   * @return Código numérico del motivo de alarma.
   */
  public int getCodigo() {
    return codigo;
  }

  /**
   * @return Descripción legible del motivo de alarma.
   */
  public String getDescripcion() {
    return descripcion;
  }

  /**
   * Convierte un código entero de motivo en MotivoAlarma.
   * @param codigo Código numérico recibido por Serial.
   * @return Motivo correspondiente o NINGUNA.
   */
  public static MotivoAlarma fromCodigo(int codigo) {
    for (MotivoAlarma m : values()) {
      if (m.codigo == codigo) {
        return m;
      }
    }
    return NINGUNA;
  }
}

/**
 * Límites configurables de temperatura y humedad.
 */
class LimitesCava {
  public float tempMax;
  public float humMax;

  /**
   * Inicializa los umbrales máximos de temperatura y humedad.
   * @param tempMax Temperatura máxima permitida (°C).
   * @param humMax Humedad máxima permitida (%).
   */
  LimitesCava(float tempMax, float humMax) {
    this.tempMax = tempMax;
    this.humMax = humMax;
  }
}

/**
 * Registro individual de una lectura ambiental recibida o simulada.
 */
class LecturaCava {
  public final String fechaHora;
  public final float temperatura;
  public final float humedad;
  public final EstadoArduino estadoArduino;
  public final MotivoAlarma motivoAlarma;

  /**
   * Construye un registro inmutable de muestra ambiental.
   */
  LecturaCava(
    String fechaHora,
    float temperatura,
    float humedad,
    EstadoArduino estadoArduino,
    MotivoAlarma motivoAlarma
  ) {
    this.fechaHora = fechaHora;
    this.temperatura = temperatura;
    this.humedad = humedad;
    this.estadoArduino = estadoArduino;
    this.motivoAlarma = motivoAlarma;
  }
}

/**
 * Registro de un evento de alarma disparado por superación de umbral.
 */
class AlarmaCava {
  public final String fechaHora;
  public final float temperatura;
  public final float humedad;
  public final float tempLimite;
  public final float humLimite;
  public final MotivoAlarma motivo;
  public final String origen;

  /**
   * Construye un registro inmutable de evento de alarma.
   */
  AlarmaCava(
    String fechaHora,
    float temperatura,
    float humedad,
    float tempLimite,
    float humLimite,
    MotivoAlarma motivo,
    String origen
  ) {
    this.fechaHora = fechaHora;
    this.temperatura = temperatura;
    this.humedad = humedad;
    this.tempLimite = tempLimite;
    this.humLimite = humLimite;
    this.motivo = motivo;
    this.origen = origen;
  }
}

/**
 * Registro de un evento de alarma recuperado desde la memoria EEPROM del Arduino.
 */
class AlarmaEepromCava {
  public final int secuencia;
  public final float temperatura;
  public final float humedad;
  public final MotivoAlarma motivo;

  /**
   * Construye un registro inmutable de alarma almacenada en EEPROM.
   */
  AlarmaEepromCava(
    int secuencia,
    float temperatura,
    float humedad,
    MotivoAlarma motivo
  ) {
    this.secuencia = secuencia;
    this.temperatura = temperatura;
    this.humedad = humedad;
    this.motivo = motivo;
  }
}

/**
 * Contrato de almacenamiento persistente en archivos (recuperación + append + exportación TXT).
 */
interface IAlmacenamientoCava {
  ArrayList<LecturaCava> cargarLecturas(int maxRegistros);
  ArrayList<AlarmaCava> cargarAlarmas(int maxRegistros);
  void guardarLectura(LecturaCava lectura);
  void guardarAlarma(AlarmaCava alarma);
  boolean guardarHistorialEepromTxt(ArrayList<AlarmaEepromCava> registros, String fechaExtraccion);
  String getNombreArchivoHistorialEepromTxt();
}

/**
 * Contrato de envío de comandos bidireccionales hacia el Arduino.
 */
interface ICanalSerialCava {
  boolean estaConectado();
  void enviarLinea(String linea);
}
