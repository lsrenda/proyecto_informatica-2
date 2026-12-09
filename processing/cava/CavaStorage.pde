/**
 * @file CavaStorage.pde
 * @brief Implementación de persistencia en archivos CSV en modo append.
 *
 * Recupera lecturas y alarmas previas al iniciar en listas enlazadas
 * sin sobrescribir datos históricos.
 */

import java.io.BufferedReader;
import java.io.BufferedWriter;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.io.PrintWriter;
import java.nio.charset.StandardCharsets;
import java.util.Locale;

/**
 * Gestor de persistencia CSV en modo append para la cava.
 */
class CavaStorage implements IAlmacenamientoCava {

  private static final String CABECERA_LECTURAS = "fecha_hora,temperatura_c,humedad_pct,estado_arduino,motivo_alarma";
  private static final String CABECERA_ALARMAS = "fecha_hora,temperatura_c,humedad_pct,temp_limite_c,hum_limite_pct,motivo,origen";

  private final File archivoLecturas;
  private final File archivoAlarmas;

  /**
   * Crea el gestor de archivos en la carpeta de datos indicada.
   * @param carpetaDatos Directorio donde se guardarán los CSV.
   */
  CavaStorage(File carpetaDatos) {
    if (!carpetaDatos.exists()) {
      carpetaDatos.mkdirs();
    }
    this.archivoLecturas = new File(carpetaDatos, "lecturas_cava.csv");
    this.archivoAlarmas = new File(carpetaDatos, "alarmas_cava.csv");
  }

  /**
   * Recupera hasta maxRegistros últimas lecturas almacenadas previamente en una lista enlazada.
   * @param maxRegistros Cantidad máxima de registros recientes a mantener en memoria.
   * @return Lista enlazada de lecturas recuperadas desde disco.
   */
  public ListaEnlazada<LecturaCava> cargarLecturas(int maxRegistros) {
    ListaEnlazada<LecturaCava> lista = new ListaEnlazada<LecturaCava>();
    if (!archivoLecturas.exists()) {
      return lista;
    }

    try (BufferedReader br = new BufferedReader(
      new InputStreamReader(new FileInputStream(archivoLecturas), StandardCharsets.UTF_8)
    )) {
      String linea;
      boolean primera = true;
      while ((linea = br.readLine()) != null) {
        if (primera) {
          primera = false;
          if (linea.startsWith("fecha_hora")) {
            continue;
          }
        }
        String[] partes = linea.split(",");
        if (partes.length < 5) {
          continue;
        }
        try {
          LecturaCava lectura = new LecturaCava(
            partes[0],
            Float.parseFloat(partes[1]),
            Float.parseFloat(partes[2]),
            EstadoArduino.fromCodigo(Integer.parseInt(partes[3])),
            MotivoAlarma.fromCodigo(Integer.parseInt(partes[4]))
          );
          lista.agregarAcotado(lectura, maxRegistros);
        } catch (NumberFormatException ignored) {
          // Omitir líneas malformadas sin interrumpir la recuperación.
        }
      }
    } catch (IOException e) {
      System.err.println("Error al leer lecturas previas: " + e.getMessage());
    }
    return lista;
  }

  /**
   * Recupera hasta maxRegistros últimas alarmas almacenadas previamente en una lista enlazada.
   * @param maxRegistros Cantidad máxima de alarmas recientes a mantener en memoria.
   * @return Lista enlazada de alarmas recuperadas desde disco.
   */
  public ListaEnlazada<AlarmaCava> cargarAlarmas(int maxRegistros) {
    ListaEnlazada<AlarmaCava> lista = new ListaEnlazada<AlarmaCava>();
    if (!archivoAlarmas.exists()) {
      return lista;
    }

    try (BufferedReader br = new BufferedReader(
      new InputStreamReader(new FileInputStream(archivoAlarmas), StandardCharsets.UTF_8)
    )) {
      String linea;
      boolean primera = true;
      while ((linea = br.readLine()) != null) {
        if (primera) {
          primera = false;
          if (linea.startsWith("fecha_hora")) {
            continue;
          }
        }
        String[] partes = linea.split(",");
        if (partes.length < 7) {
          continue;
        }
        try {
          AlarmaCava alarma = new AlarmaCava(
            partes[0],
            Float.parseFloat(partes[1]),
            Float.parseFloat(partes[2]),
            Float.parseFloat(partes[3]),
            Float.parseFloat(partes[4]),
            MotivoAlarma.fromCodigo(Integer.parseInt(partes[5])),
            partes[6]
          );
          lista.agregarAcotado(alarma, maxRegistros);
        } catch (NumberFormatException ignored) {
          // Omitir líneas malformadas.
        }
      }
    } catch (IOException e) {
      System.err.println("Error al leer alarmas previas: " + e.getMessage());
    }
    return lista;
  }

  /**
   * Agrega una nueva lectura al final del archivo CSV sin borrar las anteriores.
   * @param lectura Muestra ambiental a persistir.
   */
  public void guardarLectura(LecturaCava lectura) {
    String fila = String.format(
      Locale.US,
      "%s,%.1f,%.1f,%d,%d",
      lectura.fechaHora,
      lectura.temperatura,
      lectura.humedad,
      lectura.estadoArduino.getCodigo(),
      lectura.motivoAlarma.getCodigo()
    );
    appendLineaCsv(archivoLecturas, CABECERA_LECTURAS, fila);
  }

  /**
   * Agrega una nueva alarma al final del archivo CSV sin borrar las anteriores.
   * @param alarma Evento de alarma a persistir.
   */
  public void guardarAlarma(AlarmaCava alarma) {
    String fila = String.format(
      Locale.US,
      "%s,%.1f,%.1f,%.1f,%.1f,%d,%s",
      alarma.fechaHora,
      alarma.temperatura,
      alarma.humedad,
      alarma.tempLimite,
      alarma.humLimite,
      alarma.motivo.getCodigo(),
      alarma.origen
    );
    appendLineaCsv(archivoAlarmas, CABECERA_ALARMAS, fila);
  }

  /**
   * Escribe una fila en modo append creando el archivo y su cabecera si aún no existen.
   */
  private void appendLineaCsv(File archivo, String cabecera, String fila) {
    boolean escribirCabecera = !archivo.exists() || archivo.length() == 0;
    try (PrintWriter out = new PrintWriter(
      new BufferedWriter(
        new OutputStreamWriter(new FileOutputStream(archivo, true), StandardCharsets.UTF_8)
      )
    )) {
      if (escribirCabecera) {
        out.println(cabecera);
      }
      out.println(fila);
    } catch (IOException e) {
      System.err.println("Error al escribir archivo CSV (" + archivo.getName() + "): " + e.getMessage());
    }
  }
}
