/**
 * @file CavaUI.pde
 * @brief Renderizado de paneles, gráfico histórico, controles de límites y lista de alarmas.
 */

/**
 * Representa un botón rectangular interactivo en la interfaz Processing.
 */
class BotonUI {
  float x, y, w, h;
  String texto;
  color fondo;

  /**
   * Crea un botón rectangular con posición, dimensiones, etiqueta y color base.
   * @param x Coordenada horizontal superior izquierda.
   * @param y Coordenada vertical superior izquierda.
   * @param w Ancho del botón en píxeles.
   * @param h Alto del botón en píxeles.
   * @param texto Etiqueta mostrada en el botón.
   * @param fondo Color de relleno base.
   */
  BotonUI(float x, float y, float w, float h, String texto, color fondo) {
    this.x = x;
    this.y = y;
    this.w = w;
    this.h = h;
    this.texto = texto;
    this.fondo = fondo;
  }

  /**
   * Evalúa si el puntero se encuentra dentro del área del botón.
   * @param mx Coordenada X del mouse.
   * @param my Coordenada Y del mouse.
   * @return true si el punto (mx, my) está dentro del botón.
   */
  boolean contiene(float mx, float my) {
    return mx >= x && mx <= (x + w) && my >= y && my <= (y + h);
  }

  /**
   * Dibuja el botón con efecto hover.
   */
  void dibujar() {
    boolean hover = contiene(mouseX, mouseY);
    fill(hover ? lerpColor(fondo, color(255), 0.15f) : fondo);
    stroke(255, 45);
    strokeWeight(1);
    rect(x, y, w, h, 8);

    fill(245);
    textAlign(CENTER, CENTER);
    textSize(12);
    text(texto, x + w / 2.0f, y + h / 2.0f);
  }
}

/**
 * Controlador visual de la aplicación de monitoreo de cava.
 */
class CavaUI {
  private final CavaLogic logica;

  // Botones de la barra superior y controles
  private final BotonUI btnPuerto;
  private final BotonUI btnConectar;
  private final BotonUI btnSimulacion;
  private final BotonUI btnHistEeprom;

  private final BotonUI btnTempMenos;
  private final BotonUI btnTempMas;
  private final BotonUI btnHumMenos;
  private final BotonUI btnHumMas;
  private final BotonUI btnPresetCava;
  private final BotonUI btnPresetPrueba;
  private final BotonUI btnEnviarLimites;
  private final BotonUI btnSilenciar;

  /**
   * Inicializa la interfaz y posiciona los controles interactivos.
   * @param logica Referencia a la lógica de negocio y máquina de estados.
   */
  CavaUI(CavaLogic logica) {
    this.logica = logica;

    btnPuerto = new BotonUI(520, 18, 170, 34, "Puerto: ...", color(48, 54, 70));
    btnConectar = new BotonUI(700, 18, 115, 34, "Conectar", color(46, 125, 91));
    btnSimulacion = new BotonUI(825, 18, 130, 34, "Simulación (S)", color(92, 74, 145));
    btnHistEeprom = new BotonUI(965, 18, 135, 34, "EEPROM -> .txt", color(64, 72, 92));

    btnTempMenos = new BotonUI(52, 412, 42, 32, "-0.5", color(60, 66, 84));
    btnTempMas = new BotonUI(205, 412, 42, 32, "+0.5", color(60, 66, 84));
    btnHumMenos = new BotonUI(52, 462, 42, 32, "-1.0", color(60, 66, 84));
    btnHumMas = new BotonUI(205, 462, 42, 32, "+1.0", color(60, 66, 84));

    btnPresetCava = new BotonUI(36, 512, 118, 30, "Cava 16°C/70%", color(55, 65, 85));
    btnPresetPrueba = new BotonUI(164, 512, 118, 30, "Prueba 35°C/75%", color(55, 65, 85));
    btnEnviarLimites = new BotonUI(36, 554, 246, 38, "Enviar Límites al ESP32", color(142, 44, 78));
    btnSilenciar = new BotonUI(36, 604, 246, 36, "Silenciar Alarma (ACK)", color(178, 92, 32));
  }

  /**
   * Renderiza toda la pantalla en cada frame.
   * @param puertoActual Nombre del puerto serie seleccionado actualmente.
   * @param conectado true si la conexión serie está abierta.
   */
  void dibujar(String puertoActual, boolean conectado) {
    background(18, 20, 28);

    dibujarBarraSuperior(puertoActual, conectado);
    dibujarTarjetasMedicion();
    dibujarPanelLimites();
    dibujarGraficoHistorico();
    dibujarPanelAlarmas();
    dibujarBarraEstadoInferior();
  }

  /**
   * Procesa los clics del usuario sobre los botones.
   * @param mx Coordenada X del clic.
   * @param my Coordenada Y del clic.
   */
  void manejarClick(float mx, float my) {
    if (btnPuerto.contiene(mx, my)) {
      siguientePuerto();
    } else if (btnConectar.contiene(mx, my)) {
      alternarConexionSerial();
    } else if (btnSimulacion.contiene(mx, my)) {
      logica.alternarSimulacion();
    } else if (btnHistEeprom.contiene(mx, my)) {
      logica.solicitarHistorialEeprom();
    } else if (btnTempMenos.contiene(mx, my)) {
      logica.ajustarLimitesEditables(-0.5f, 0.0f);
    } else if (btnTempMas.contiene(mx, my)) {
      logica.ajustarLimitesEditables(0.5f, 0.0f);
    } else if (btnHumMenos.contiene(mx, my)) {
      logica.ajustarLimitesEditables(0.0f, -1.0f);
    } else if (btnHumMas.contiene(mx, my)) {
      logica.ajustarLimitesEditables(0.0f, 1.0f);
    } else if (btnPresetCava.contiene(mx, my)) {
      logica.aplicarPresetLimites(16.0f, 70.0f);
    } else if (btnPresetPrueba.contiene(mx, my)) {
      logica.aplicarPresetLimites(35.0f, 75.0f);
    } else if (btnEnviarLimites.contiene(mx, my)) {
      logica.enviarLimitesAlArduino();
    } else if (btnSilenciar.contiene(mx, my)) {
      logica.silenciarAlarma();
    }
  }

  /**
   * Dibuja la barra superior con título, estados de FSM y botones de conexión.
   */
  private void dibujarBarraSuperior(String puertoActual, boolean conectado) {
    fill(28, 31, 43);
    noStroke();
    rect(0, 0, width, 70);

    fill(240);
    textAlign(LEFT, CENTER);
    textSize(20);
    text("CAVA MONITOR  (ESP32 + OLED)", 24, 24);

    fill(165, 175, 195);
    textSize(12);
    text("FSM App: " + logica.getEstadoApp().getEtiqueta() + "  |  ESP32: " + logica.getEstadoArduino().getNombre(), 24, 48);

    btnPuerto.texto = "Puerto: " + acortarTexto(puertoActual, 14);
    btnConectar.texto = conectado ? "Desconectar" : "Conectar";
    btnConectar.fondo = conectado ? color(168, 56, 66) : color(46, 125, 91);

    btnPuerto.dibujar();
    btnConectar.dibujar();
    btnSimulacion.dibujar();
    btnHistEeprom.dibujar();
  }

  /**
   * Dibuja las tarjetas de temperatura/humedad actuales y el banner de alarma activa.
   */
  private void dibujarTarjetasMedicion() {
    LimitesCava lim = logica.getLimites();
    boolean alarma = logica.isAlarmaVisualActiva();

    // Tarjeta Temperatura
    dibujarTarjetaSensor(
      24, 90, 270, 128,
      "TEMPERATURA",
      logica.isHayLectura() ? nf(logica.getTemperaturaActual(), 1, 1) + " °C" : "--.- °C",
      "Límite alarma: " + nf(lim.tempMax, 1, 1) + " °C",
      logica.getTemperaturaActual() > lim.tempMax,
      color(235, 118, 72)
    );

    // Tarjeta Humedad
    dibujarTarjetaSensor(
      24, 230, 270, 128,
      "HUMEDAD AMBIENTAL",
      logica.isHayLectura() ? nf(logica.getHumedadActual(), 1, 1) + " %" : "--.- %",
      "Límite alarma: " + nf(lim.humMax, 1, 1) + " %",
      logica.getHumedadActual() > lim.humMax,
      color(78, 172, 232)
    );

    // Banner de alerta sobre el gráfico si hay alarma activa
    if (alarma) {
      boolean pulso = (millis() / 400) % 2 == 0;
      fill(pulso ? color(175, 36, 48) : color(132, 28, 38));
      stroke(255, 120, 120);
      rect(314, 90, width - 338, 42, 10);
      fill(255);
      textAlign(CENTER, CENTER);
      textSize(15);
      text("ALARMA ACTIVA: " + logica.getMotivoActual().getDescripcion().toUpperCase(), 314 + (width - 338) / 2.0f, 111);
    }
  }

  /**
   * Renderiza una tarjeta individual de medición ambiental con indicador visual de alarma.
   */
  private void dibujarTarjetaSensor(
    float x, float y, float w, float h,
    String titulo, String valor, String subtitulo,
    boolean enAlarma, color acento
  ) {
    fill(enAlarma ? color(68, 28, 36) : color(30, 34, 46));
    stroke(enAlarma ? color(235, 75, 85) : color(55, 62, 82));
    strokeWeight(enAlarma ? 2 : 1);
    rect(x, y, w, h, 12);

    fill(acento);
    noStroke();
    rect(x, y + 14, 5, h - 28, 3);

    fill(175, 185, 205);
    textAlign(LEFT, TOP);
    textSize(12);
    text(titulo, x + 18, y + 14);

    fill(250);
    textSize(34);
    text(valor, x + 18, y + 40);

    fill(enAlarma ? color(255, 165, 165) : color(145, 155, 175));
    textSize(12);
    text(subtitulo, x + 18, y + 94);
  }

  /**
   * Dibuja el panel izquierdo para ajustar y enviar límites de alarma al ESP32.
   */
  private void dibujarPanelLimites() {
    fill(30, 34, 46);
    stroke(55, 62, 82);
    strokeWeight(1);
    rect(24, 372, 270, 286, 12);

    fill(230);
    textAlign(LEFT, TOP);
    textSize(14);
    text("Límites de Alarma", 38, 386);

    LimitesCava edit = logica.getLimitesEditables();
    fill(245);
    textAlign(CENTER, CENTER);
    textSize(15);
    text(nf(edit.tempMax, 1, 1) + " °C", 150, 428);
    text(nf(edit.humMax, 1, 1) + " %", 150, 478);

    btnTempMenos.dibujar();
    btnTempMas.dibujar();
    btnHumMenos.dibujar();
    btnHumMas.dibujar();
    btnPresetCava.dibujar();
    btnPresetPrueba.dibujar();
    btnEnviarLimites.dibujar();
    btnSilenciar.dibujar();
  }

  /**
   * Grafica la evolución histórica en lista enlazada de temperatura, humedad y sus umbrales.
   */
  private void dibujarGraficoHistorico() {
    float gx = 314;
    float gy = logica.isAlarmaVisualActiva() ? 144 : 90;
    float gw = width - 338;
    float gh = logica.isAlarmaVisualActiva() ? 276 : 330;

    fill(26, 30, 42);
    stroke(55, 62, 82);
    strokeWeight(1);
    rect(gx, gy, gw, gh, 12);

    fill(220);
    textAlign(LEFT, TOP);
    textSize(14);
    text("Histórico en Lista Enlazada (Temp °C / Hum %)", gx + 16, gy + 12);

    fill(145, 160, 185);
    textSize(11);
    text(logica.getUltimaTendencia(), gx + 16, gy + 30);

    // Leyenda
    fill(235, 118, 72);
    textAlign(RIGHT, TOP);
    textSize(12);
    text("■ Temp (°C)   ", gx + gw - 110, gy + 14);
    fill(78, 172, 232);
    text("■ Humedad (%)", gx + gw - 16, gy + 14);

    float px = gx + 48;
    float py = gy + 50;
    float pw = gw - 68;
    float ph = gh - 72;

    // Grilla 0..100
    stroke(255, 22);
    for (int v = 0; v <= 100; v += 20) {
      float yy = map(v, 0, 100, py + ph, py);
      line(px, yy, px + pw, yy);
      fill(130, 140, 160);
      textAlign(RIGHT, CENTER);
      textSize(10);
      text(v, px - 8, yy);
    }

    // Líneas de umbral
    LimitesCava lim = logica.getLimites();
    float yLimT = map(constrain(lim.tempMax, 0, 100), 0, 100, py + ph, py);
    float yLimH = map(constrain(lim.humMax, 0, 100), 0, 100, py + ph, py);
    stroke(235, 118, 72, 130);
    dibujarLineaPunteada(px, yLimT, px + pw, yLimT);
    stroke(78, 172, 232, 130);
    dibujarLineaPunteada(px, yLimH, px + pw, yLimH);

    ListaEnlazada<LecturaCava> lecturas = logica.getLecturas();
    int total = lecturas.tamano();
    if (total < 2) {
      fill(140, 150, 170);
      textAlign(CENTER, CENTER);
      textSize(13);
      text("Esperando lecturas (conectá el ESP32 o presioná 'S' para simular)...", px + pw / 2.0f, py + ph / 2.0f);
      return;
    }

    noFill();
    strokeWeight(2);

    // Serie Temperatura recorriendo la lista enlazada
    stroke(235, 118, 72);
    beginShape();
    int idx = 0;
    for (LecturaCava l : lecturas) {
      float xx = map(idx, 0, total - 1, px, px + pw);
      float yy = map(constrain(l.temperatura, 0, 100), 0, 100, py + ph, py);
      vertex(xx, yy);
      idx++;
    }
    endShape();

    // Serie Humedad recorriendo la lista enlazada
    stroke(78, 172, 232);
    beginShape();
    idx = 0;
    for (LecturaCava l : lecturas) {
      float xx = map(idx, 0, total - 1, px, px + pw);
      float yy = map(constrain(l.humedad, 0, 100), 0, 100, py + ph, py);
      vertex(xx, yy);
      idx++;
    }
    endShape();
  }

  /**
   * Muestra la última alarma destacada y los eventos recientes almacenados en CSV.
   */
  private void dibujarPanelAlarmas() {
    float ax = 314;
    float ay = 434;
    float aw = width - 338;
    float ah = 224;

    fill(30, 34, 46);
    stroke(55, 62, 82);
    strokeWeight(1);
    rect(ax, ay, aw, ah, 12);

    fill(230);
    textAlign(LEFT, TOP);
    textSize(14);
    text("Registro de Alarmas (Lista Enlazada + CSV en modo append)", ax + 16, ay + 12);

    AlarmaCava ultima = logica.getUltimaAlarma();
    fill(170, 180, 200);
    textSize(11);
    if (ultima == null) {
      text("Última alarma: Ninguna registrada todavía.", ax + 16, ay + 32);
    } else {
      fill(255, 180, 120);
      text(
        "Última alarma: " + ultima.fechaHora + " | " + nf(ultima.temperatura, 1, 1) + "°C / "
          + nf(ultima.humedad, 1, 1) + "% | Razón: " + ultima.motivo.getDescripcion(),
        ax + 16, ay + 32
      );
    }

    ListaEnlazada<AlarmaCava> alarmas = logica.getAlarmas();
    if (alarmas.estaVacia()) {
      fill(140, 150, 170);
      textSize(12);
      text("No hay alarmas registradas todavía.", ax + 16, ay + 64);
      return;
    }

    int total = alarmas.tamano();
    int maxFilas = 6;
    int inicio = max(0, total - maxFilas);
    float yFila = ay + 54;
    for (int i = total - 1; i >= inicio; i--) {
      AlarmaCava al = alarmas.obtener(i);
      fill(40, 44, 58);
      noStroke();
      rect(ax + 14, yFila, aw - 28, 24, 5);

      fill(240, 140, 140);
      textSize(11);
      textAlign(LEFT, CENTER);
      String textoAlarma = al.fechaHora + "  |  " + nf(al.temperatura, 1, 1) + "°C (lím " + nf(al.tempLimite, 1, 1) + ")  |  "
        + nf(al.humedad, 1, 1) + "% (lím " + nf(al.humLimite, 1, 1) + ")  |  " + al.motivo.getDescripcion() + " [" + al.origen + "]";
      text(textoAlarma, ax + 22, yFila + 12);
      yFila += 26;
    }
  }

  /**
   * Dibuja la barra inferior con el último mensaje del sistema y la ruta de los CSV.
   */
  private void dibujarBarraEstadoInferior() {
    fill(22, 24, 34);
    noStroke();
    rect(0, height - 40, width, 40);

    fill(170, 180, 200);
    textAlign(LEFT, CENTER);
    textSize(12);
    text("Estado: " + logica.getUltimoMensajeSistema(), 24, height - 20);

    fill(120, 130, 150);
    textAlign(RIGHT, CENTER);
    text("Archivos data/: *.csv y historial_alarmas_eeprom.txt", width - 24, height - 20);
  }

  /**
   * Traza una línea horizontal punteada entre (x1, y1) y (x2, y2).
   */
  private void dibujarLineaPunteada(float x1, float y1, float x2, float y2) {
    for (float x = x1; x < x2; x += 10) {
      line(x, y1, min(x + 5, x2), y2);
    }
  }

  /**
   * Recorta una cadena si supera maxLen caracteres para ajustarla al botón.
   */
  private String acortarTexto(String s, int maxLen) {
    if (s == null) return "";
    return (s.length() <= maxLen) ? s : s.substring(0, maxLen - 2) + "..";
  }
}
