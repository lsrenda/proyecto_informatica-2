/**
 * @file cava.pde
 * @brief Sketch principal de Processing para el monitoreo ambiental de la cava.
 *
 * Integra el puerto serie bidireccional (processing.serial.*), la librería propia
 * (CavaTypes, CavaStorage, CavaLogic) y el módulo de interfaz gráfica (CavaUI).
 */

import processing.serial.*;
import java.io.File;

Serial puertoSerie = null;
String[] puertosDisponibles = new String[0];
int indicePuerto = 0;

CavaStorage almacenamiento;
CavaLogic logica;
CavaUI ui;

/**
 * Adaptador entre processing.serial.Serial y la interfaz ICanalSerialCava.
 */
class AdaptadorSerialProcessing implements ICanalSerialCava {
  /**
   * @return true si el puerto serie se encuentra abierto.
   */
  public boolean estaConectado() {
    return puertoSerie != null;
  }

  /**
   * Envía una línea de comando hacia Arduino terminada en '\n'.
   * @param linea Comando a transmitir.
   */
  public void enviarLinea(String linea) {
    if (puertoSerie != null) {
      puertoSerie.write(linea + "\n");
    }
  }
}

/**
 * Configura un tamaño inicial compacto adaptado a la pantalla del sistema.
 */
void settings() {
  int anchoInicial = min(920, max(640, int(displayWidth * 0.80f)));
  int altoInicial = min(590, max(420, int(displayHeight * 0.80f)));
  size(anchoInicial, altoInicial);
}

/**
 * Inicializa almacenamiento append, máquina de estados lógica, UI y lista de puertos.
 */
void setup() {
  surface.setTitle("Proyecto Cava - Monitor de Temperatura y Humedad");
  surface.setResizable(true);
  textFont(createFont("SansSerif", 14));

  almacenamiento = new CavaStorage(new File(sketchPath("data")));
  logica = new CavaLogic(almacenamiento, new AdaptadorSerialProcessing());
  ui = new CavaUI(logica);

  refrescarPuertos();
}

/**
 * Bucle de actualización y renderizado de la interfaz gráfica.
 */
void draw() {
  logica.actualizar(millis());
  String puertoActual = (puertosDisponibles.length > 0) ? puertosDisponibles[indicePuerto] : "Sin puertos";
  ui.dibujar(puertoActual, puertoSerie != null);
}

/**
 * Evento automático de Processing cuando llegan datos por el puerto serie.
 * @param p Instancia Serial que recibió datos.
 */
void serialEvent(Serial p) {
  String linea = p.readStringUntil('\n');
  if (linea != null) {
    logica.procesarTramaSerial(linea);
  }
}

/**
 * Delega los clics del mouse a los controles de la interfaz gráfica.
 */
void mousePressed() {
  ui.manejarClick(mouseX, mouseY);
}

/**
 * Atajos de teclado útiles para pruebas rápidas ('S' simulación, 'R' refrescar puertos, 'P' ping).
 */
void keyPressed() {
  if (key == 's' || key == 'S') {
    logica.alternarSimulacion();
  } else if (key == 'r' || key == 'R') {
    refrescarPuertos();
  } else if (key == 'p' || key == 'P') {
    logica.verificarConexion();
  }
}

/**
 * Actualiza la lista de puertos serie detectados en el sistema operativo.
 */
void refrescarPuertos() {
  puertosDisponibles = Serial.list();
  if (indicePuerto >= puertosDisponibles.length) {
    indicePuerto = 0;
  }
}

/**
 * Avanza al siguiente puerto serie disponible en la lista.
 */
void siguientePuerto() {
  refrescarPuertos();
  if (puertosDisponibles.length > 0) {
    indicePuerto = (indicePuerto + 1) % puertosDisponibles.length;
  }
}

/**
 * Abre o cierra la conexión serie con el puerto seleccionado.
 */
void alternarConexionSerial() {
  if (puertoSerie != null) {
    puertoSerie.stop();
    puertoSerie = null;
    logica.onCambioConexionSerial(false, "");
    return;
  }

  refrescarPuertos();
  if (puertosDisponibles.length == 0) {
    return;
  }

  String nombre = puertosDisponibles[indicePuerto];
  try {
    puertoSerie = new Serial(this, nombre, 9600);
    puertoSerie.bufferUntil('\n');
    logica.onCambioConexionSerial(true, nombre);
  } catch (Exception e) {
    puertoSerie = null;
    println("No se pudo abrir el puerto " + nombre + ": " + e.getMessage());
  }
}
