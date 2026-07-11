*
 * SINA-V — interface.c
 * Implementación de la interfaz gráfica en raylib.
 *
 * Organización del archivo:
 *   1. Paleta de colores y constantes de layout
 *   2. Widgets reutilizables (botón, campo de texto, barra de
 *      progreso, gráfico de error)
 *   3. Utilidades de la app (mensajes transitorios, historial de
 *      validación, motor de decisión agronómico)
 *   4. Acciones (cargar dataset, entrenar, predecir, reportes)
 *   5. Una función de dibujo por pantalla
 *   6. API pública (interface_inicializar / actualizar / liberar)
 */

#include "interface.h"
#include "metricas.h"
#include "raylib.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>

/* =========================================================
 * 1) PALETA DE COLORES Y LAYOUT
 * Paleta inspirada en agricultura/tierra: verdes sobre fondo oscuro,
 * con un acento cálido para advertencias y anomalías.
 * ========================================================= */

static const Color COLOR_FONDO        = (Co/lor){ 17, 24, 21, 255 };
static const Color COLOR_PANEL        = (Color){ 28, 38, 33, 255 };
static const Color COLOR_PANEL_ACTIVO = (Color){ 36, 50, 42, 255 };
static const Color COLOR_BORDE        = (Color){ 58, 74, 64, 255 };
static const Color COLOR_TEXTO        = (Color){ 235, 240, 235, 255 };
static const Color COLOR_TEXTO_TENUE  = (Color){ 150, 162, 152, 255 };
static const Color COLOR_ACENTO       = (Color){ 99, 179, 105, 255 };  /* verde */
static const Color COLOR_ACENTO_2     = (Color){ 99, 160, 199, 255 };  /* azul (validación) */
static const Color COLOR_ALERTA       = (Color){ 214, 95, 80, 255 };   /* rojo  */
static const Color COLOR_AMBAR        = (Color){ 214, 165, 80, 255 };  /* ámbar */
static const Color COLOR_BOTON        = (Color){ 40, 64, 48, 255 };
static const Color COLOR_BOTON_HOVER  = (Color){ 56, 92, 68, 255 };
static const Color COLOR_BOTON_DESHAB = (Color){ 32, 36, 34, 255 };

#define MARGEN 24

static const char *ETIQUETAS_ENTRADA[DS_NUM_INPUTS] = {
    "Humedad del suelo (%)",
    "Temperatura (C)",
    "pH del suelo",
    "Hora del dia (0 - 23.99)",
    "Tono de color promedio (0 - 255)",
    "Textura (0 - 1)",
    "Encharcamiento (%)"
};

/* =========================================================
 * 2) WIDGETS REUTILIZABLES
 * ========================================================= */

static bool boton(Rectangle r, const char *texto, bool habilitado) {
    Vector2 mouse = GetMousePosition();
    bool sobre = habilitado && CheckCollisionPointRec(mouse, r);

    Color color = !habilitado ? COLOR_BOTON_DESHAB : (sobre ? COLOR_BOTON_HOVER : COLOR_BOTON);
    DrawRectangleRec(r, color);
    DrawRectangleLinesEx(r, 1, COLOR_BORDE);

    int tam = 18;
    int ancho_txt = MeasureText(texto, tam);
    Color color_txt = habilitado ? COLOR_TEXTO : COLOR_TEXTO_TENUE;
    DrawText(texto, (int)(r.x + (r.width - ancho_txt) / 2),
             (int)(r.y + (r.height - tam) / 2), tam, color_txt);

    return sobre && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static void dibujar_campo_texto(Rectangle r, const char *etiqueta, const char *valor, bool activo) {
    DrawText(etiqueta, (int)r.x, (int)r.y - 20, 14, COLOR_TEXTO_TENUE);
    DrawRectangleRec(r, activo ? COLOR_PANEL_ACTIVO : COLOR_PANEL);
    DrawRectangleLinesEx(r, activo ? 2 : 1, activo ? COLOR_ACENTO : COLOR_BORDE);
    DrawText(valor, (int)r.x + 8, (int)(r.y + (r.height - 18) / 2), 18, COLOR_TEXTO);
    if (activo) {
        int ancho_txt = MeasureText(valor, 18);
        /* cursor parpadeante simple, basado en el tiempo total */
        if (fmod(GetTime(), 1.0) < 0.5) {
            DrawText("|", (int)r.x + 10 + ancho_txt, (int)(r.y + (r.height - 18) / 2), 18, COLOR_ACENTO);
        }
    }
}

static void campo_texto_manejar_teclado(char *buf, int max_len) {
    int tecla = GetCharPressed();
    while (tecla > 0) {
        bool es_digito = (tecla >= '0' && tecla <= '9');
        bool es_punto  = (tecla == '.');
        size_t len = strlen(buf);
        /* solo un punto decimal por campo */
        bool ya_tiene_punto = (strchr(buf, '.') != NULL);
        if ((es_digito || (es_punto && !ya_tiene_punto)) && (int)len < max_len - 1) {
            buf[len] = (char)tecla;
            buf[len + 1] = '\0';
        }
        tecla = GetCharPressed();
    }
    if (IsKeyPressed(KEY_BACKSPACE)) {
        size_t len = strlen(buf);
        if (len > 0) buf[len - 1] = '\0';
    }
}

static void dibujar_barra_progreso(Rectangle r, float fraccion, const char *texto_centro) {
    if (fraccion < 0.0f) fraccion = 0.0f;
    if (fraccion > 1.0f) fraccion = 1.0f;

    DrawRectangleRec(r, COLOR_PANEL);
    DrawRectangleLinesEx(r, 1, COLOR_BORDE);

    Rectangle relleno = r;
    relleno.width = r.width * fraccion;
    if (relleno.width > 0) DrawRectangleRec(relleno, COLOR_ACENTO);

    int tam = 16;
    int ancho_txt = MeasureText(texto_centro, tam);
    DrawText(texto_centro, (int)(r.x + (r.width - ancho_txt) / 2),
             (int)(r.y + (r.height - tam) / 2), tam, COLOR_TEXTO);
}

/* Gráfico de líneas de hasta 2 series (train / validación). Es el
 * equivalente gráfico, en raylib, del "gráfico ASCII del error" que
 * pide el enunciado: aquí se dibuja con líneas en vez de caracteres,
 * pero cumple el mismo propósito pedagógico (ver evolución del error). */
static void dibujar_grafico_error(Rectangle area,
                                   const double *serie_a, int n_a, const char *etq_a, Color color_a,
                                   const double *serie_b, int n_b, const char *etq_b, Color color_b) {
    DrawRectangleRec(area, COLOR_PANEL);
    DrawRectangleLinesEx(area, 1, COLOR_BORDE);

    if (n_a <= 1 && n_b <= 1) {
        const char *txt = "Aun no hay suficientes datos de entrenamiento para graficar.";
        DrawText(txt, (int)area.x + 12, (int)(area.y + area.height / 2 - 8), 16, COLOR_TEXTO_TENUE);
        return;
    }

    double max_val = 1e-9;
    for (int i = 0; i < n_a; i++) if (serie_a[i] > max_val) max_val = serie_a[i];
    for (int i = 0; i < n_b; i++) if (serie_b[i] > max_val) max_val = serie_b[i];

    int n_max = (n_a > n_b) ? n_a : n_b;
    float paso_x = (n_max > 1) ? (area.width - 24) / (float)(n_max - 1) : 0.0f;
    float alto_util = area.height - 36;

    for (int i = 1; i < n_a; i++) {
        Vector2 p0 = { area.x + 12 + paso_x * (i - 1),
                       area.y + 28 + alto_util - (float)(serie_a[i - 1] / max_val) * alto_util };
        Vector2 p1 = { area.x + 12 + paso_x * i,
                       area.y + 28 + alto_util - (float)(serie_a[i] / max_val) * alto_util };
        DrawLineEx(p0, p1, 2.0f, color_a);
    }
    for (int i = 1; i < n_b; i++) {
        Vector2 p0 = { area.x + 12 + paso_x * (i - 1),
                       area.y + 28 + alto_util - (float)(serie_b[i - 1] / max_val) * alto_util };
        Vector2 p1 = { area.x + 12 + paso_x * i,
                       area.y + 28 + alto_util - (float)(serie_b[i] / max_val) * alto_util };
        DrawLineEx(p0, p1, 2.0f, color_b);
    }

    DrawText(etq_a, (int)area.x + 12, (int)area.y + 8, 14, color_a);
    int x_etq_b = (int)area.x + 12 + MeasureText(etq_a, 14) + 24;
    if (etq_b) DrawText(etq_b, x_etq_b, (int)area.y + 8, 14, color_b);

    char buf_max[48];
    snprintf(buf_max, sizeof(buf_max), "max ~ %.4f", max_val);
    int ancho_max = MeasureText(buf_max, 14);
    DrawText(buf_max, (int)(area.x + area.width - ancho_max - 12), (int)area.y + 8, 14, COLOR_TEXTO_TENUE);
}

/* =========================================================
 * 3) UTILIDADES DE LA APP
 * ========================================================= */

static void mostrar_mensaje(EstadoApp *app, const char *texto, bool es_error) {
    snprintf(app->mensaje, sizeof(app->mensaje), "%s", texto);
    app->mensaje_es_error = es_error;
    app->mensaje_segundos_restantes = 3.0;
}

static void dibujar_mensaje(EstadoApp *app) {
    if (app->mensaje_segundos_restantes <= 0.0) return;
    app->mensaje_segundos_restantes -= GetFrameTime();

    Color color = app->mensaje_es_error ? COLOR_ALERTA : COLOR_ACENTO;
    int ancho = MeasureText(app->mensaje, 16) + 24;
    Rectangle r = { (SINA_ANCHO_VENTANA - ancho) / 2.0f, SINA_ALTO_VENTANA - 56.0f, (float)ancho, 36.0f };
    DrawRectangleRec(r, COLOR_PANEL_ACTIVO);
    DrawRectangleLinesEx(r, 1, color);
    DrawText(app->mensaje, (int)r.x + 12, (int)r.y + 9, 16, color);
}

static void historial_val_push(CultivoApp *c, double valor) {
    if (c->historial_val_n >= c->historial_val_cap) {
        int nueva_cap = (c->historial_val_cap == 0) ? 64 : c->historial_val_cap * 2;
        double *tmp = (double *)realloc(c->historial_val, (size_t)nueva_cap * sizeof(double));
        if (!tmp) return; /* si falla, esta época simplemente no se grafica */
        c->historial_val = tmp;
        c->historial_val_cap = nueva_cap;
    }
    c->historial_val[c->historial_val_n++] = valor;
}

/* =========================================================
 * MOTOR DE DECISIÓN AGRONÓMICO
 *
 * Umbrales de ejemplo para un proyecto académico. NO son una
 * calibración validada con datos de campo real (ver limitación
 * declarada en data/README_DATASET.md). Ajustar con el equipo
 * docente contra las fuentes FAO / IRRI / INIA antes de usar fuera
 * del aula.
 * ========================================================= */

#define SINA_UMBRAL_ANOMALIA     0.50f
#define SINA_UMBRAL_ESTRES_ALTO  0.65f
#define SINA_UMBRAL_DEMANDA_ALTA 0.50f

/* --- Gestión de riesgo ---
 * MARGEN_CONSERVADOR: banda alrededor de cada umbral donde el caso se
 * considera "fronterizo". En esa banda el sistema no confía en la
 * etiqueta dura y se ABSTIENE (pide revisión humana), porque un error
 * cerca del umbral es el más costoso (falso "apto" -> semilla perdida).
 * Asimetría: para el estrés, la banda de duda se aplica sobre todo por
 * DEBAJO del umbral (empujar a "no apto" ante la duda, no al revés).
 * CONFIANZA_MINIMA: por debajo de esto, abstención. */
#define SINA_MARGEN_CONSERVADOR  0.08f
#define SINA_CONFIANZA_MINIMA    0.55f

/* Convierte una distancia a un umbral en una confianza 0..1.
 * dist 0 (justo en el umbral) -> 0.5 ; dist grande -> ~1.0. */
static float sina_conf_desde_dist(float dist) {
    float c = 0.5f + dist * 2.5f;   /* pendiente suave */
    if (c < 0.0f) c = 0.0f;
    if (c > 1.0f) c = 1.0f;
    return c;
}

DecisionSina sina_decidir_accion(float indice_estres, float demanda_hidrica, float prob_anomalia) {
    DecisionSina d;
    memset(&d, 0, sizeof(d));
    d.salidas[OUT_ESTRES]   = indice_estres;
    d.salidas[OUT_DEMANDA]  = demanda_hidrica;
    d.salidas[OUT_ANOMALIA] = prob_anomalia;

    /* Aptitud global (0..1): apto = poco estrés y poca anomalía. Es una
     * lectura continua para el usuario, independiente de la etiqueta. */
    d.aptitud = 1.0f - fmaxf(indice_estres, prob_anomalia);
    if (d.aptitud < 0.0f) d.aptitud = 0.0f;

    /* ---- 1) Anomalía: dato no confiable ---- */
    if (prob_anomalia >= SINA_UMBRAL_ANOMALIA) {
        d.confianza = sina_conf_desde_dist(prob_anomalia - SINA_UMBRAL_ANOMALIA);
        snprintf(d.accion, sizeof(d.accion), "intervencion humana");
        snprintf(d.motivo, sizeof(d.motivo),
            "Anomalia %.0f%% (>=%.0f%%): dato no confiable, aptitud %.0f%%. "
            "Verificacion humana requerida.",
            (double)(prob_anomalia * 100.0f), (double)(SINA_UMBRAL_ANOMALIA * 100.0f),
            (double)(d.aptitud * 100.0f));
        return d;
    }

    /* ---- 2) Zona de ABSTENCIÓN por baja confianza (gestión de riesgo) ----
     * Si estamos cerca de CUALQUIER umbral de decisión, el caso es
     * fronterizo: no decidir en automático. Esto convierte justo los
     * casos donde la matriz de confusion mostraba errores (no_apto vs
     * plantar cerca de 0.65) en una abstención honesta. */
    float dist_estres  = fabsf(indice_estres - SINA_UMBRAL_ESTRES_ALTO);
    float dist_demanda = fabsf(demanda_hidrica - SINA_UMBRAL_DEMANDA_ALTA);
    float dist_anom    = fabsf(prob_anomalia - SINA_UMBRAL_ANOMALIA);
    float dist_min = fminf(dist_estres, fminf(dist_demanda, dist_anom));
    d.confianza = sina_conf_desde_dist(dist_min);

    if (dist_min < SINA_MARGEN_CONSERVADOR || d.confianza < SINA_CONFIANZA_MINIMA) {
        d.abstiene = true;
        snprintf(d.accion, sizeof(d.accion), "intervencion humana");
        snprintf(d.motivo, sizeof(d.motivo),
            "Caso fronterizo (confianza %.0f%%): estres %.2f y demanda %.2f "
            "cerca de umbral. Ante la duda NO se decide en automatico.",
            (double)(d.confianza * 100.0f), (double)indice_estres, (double)demanda_hidrica);
        return d;
    }

    /* ---- 3) Estrés alto: no apto ---- */
    if (indice_estres >= SINA_UMBRAL_ESTRES_ALTO) {
        snprintf(d.accion, sizeof(d.accion), "no apto");
        snprintf(d.motivo, sizeof(d.motivo),
            "Estres %.2f (>=%.2f), confianza %.0f%%, aptitud %.0f%%: "
            "no apto para sembrar ahora.",
            (double)indice_estres, (double)SINA_UMBRAL_ESTRES_ALTO,
            (double)(d.confianza * 100.0f), (double)(d.aptitud * 100.0f));
        return d;
    }

    /* ---- 4) Margen conservador extra: si el estres esta apenas por
     * DEBAJO del umbral (banda de duda inferior), preferir "no apto"
     * antes que arriesgar una siembra. Asimetria de costos. ---- */
    if (indice_estres >= SINA_UMBRAL_ESTRES_ALTO - SINA_MARGEN_CONSERVADOR) {
        snprintf(d.accion, sizeof(d.accion), "no apto");
        snprintf(d.motivo, sizeof(d.motivo),
            "Estres %.2f apenas bajo el umbral (%.2f): por prudencia se marca "
            "no apto (un falso 'apto' cuesta la siembra).",
            (double)indice_estres, (double)SINA_UMBRAL_ESTRES_ALTO);
        return d;
    }

    /* ---- 5) Riego / esperar ---- */
    if (demanda_hidrica >= SINA_UMBRAL_DEMANDA_ALTA) {
        snprintf(d.accion, sizeof(d.accion), "regar y plantar");
        snprintf(d.motivo, sizeof(d.motivo),
            "Estres bajo (%.2f), demanda alta (%.2f), confianza %.0f%%: "
            "apto si se riega antes o durante la siembra.",
            (double)indice_estres, (double)demanda_hidrica, (double)(d.confianza * 100.0f));
    } else {
        snprintf(d.accion, sizeof(d.accion), "plantar y esperar");
        snprintf(d.motivo, sizeof(d.motivo),
            "Estres bajo (%.2f), demanda baja (%.2f), confianza %.0f%%: "
            "condiciones favorables, sin riego inmediato.",
            (double)indice_estres, (double)demanda_hidrica, (double)(d.confianza * 100.0f));
    }
    return d;
}

/* Adaptador con la firma FnDecision (metricas.h): envuelve
 * sina_decidir_accion() para que el módulo de métricas pueda usar el
 * motor de decisión sin depender de la struct DecisionSina. */
static void sina_decision_callback(float estres, float demanda, float anomalia,
                                   char *accion_out, int accion_out_size) {
    DecisionSina d = sina_decidir_accion(estres, demanda, anomalia);
    snprintf(accion_out, (size_t)accion_out_size, "%s", d.accion);
}

void config_cargar(const char *filepath, ConfigEntrenamiento *cfg) {
    cfg->tasa_aprendizaje = 0.30;
    cfg->epocas = 500;
    cfg->cargada_desde_archivo = false;

    FILE *f = fopen(filepath, "r");
    if (!f) {
        fprintf(stderr, "[interface] AVISO: no se encontro '%s', usando valores por defecto\n", filepath);
        return;
    }

    char linea[128];
    while (fgets(linea, sizeof(linea), f)) {
        if (linea[0] == '#' || linea[0] == '\n' || linea[0] == '\r') continue;
        if (strncmp(linea, "TASA_APRENDIZAJE=", 17) == 0) {
            cfg->tasa_aprendizaje = atof(linea + 17);
        } else if (strncmp(linea, "EPOCAS=", 7) == 0) {
            cfg->epocas = atoi(linea + 7);
        }
    }
    fclose(f);

    if (cfg->tasa_aprendizaje <= 0.0) cfg->tasa_aprendizaje = 0.30;
    if (cfg->epocas <= 0) cfg->epocas = 500;
    cfg->cargada_desde_archivo = true;
}

/* =========================================================
 * 4) ACCIONES
 * ========================================================= */

static void accion_reiniciar_red(EstadoApp *app, int idx) {
    CultivoApp *c = &app->cultivos[idx];

    if (c->red) {
        liberar_red(c->red);
        c->red = NULL;
    }

    int neuronas_por_capa[NN_NUM_CAPAS]      = { NN_NUM_OCULTAS, NN_NUM_SALIDAS };
    TipoActivacion activaciones[NN_NUM_CAPAS] = { ACT_SIGMOID, ACT_SIGMOID };

    c->red = inicializar_red(NN_NUM_ENTRADAS, NN_NUM_CAPAS, neuronas_por_capa,
                              activaciones, app->cfg.tasa_aprendizaje,
                              (unsigned int)(42 + idx));
    c->red_lista = (c->red != NULL);
    c->epoca_actual = 0;
    c->epocas_totales = app->cfg.epocas;
    c->entrenando = false;
    c->evaluado_en_test = false;
    c->ultimo_mse_train = 0.0;
    c->ultimo_mse_val = 0.0;
    c->ultimo_mse_test = 0.0;

    /* Métricas en vivo */
    c->exactitud_anom_val = 0.0f;
    c->exactitud_dec_val = 0.0f;
    c->metricas_listas = false;

    /* Entrenamiento acelerado: conservar la elección del usuario si ya
     * la había fijado; si es 0 (primera vez), arrancar en 1 época/frame. */
    if (c->epocas_por_frame <= 0) c->epocas_por_frame = 1;

    /* Early stopping: reset de contadores (se conserva el on/off que
     * haya elegido el usuario). */
    c->mejor_mse_val = 1e30;
    c->epocas_sin_mejora = 0;
    if (c->paciencia <= 0) c->paciencia = 20; /* default razonable */
    c->detenido_temprano = false;
    c->epoca_mejor = 0;

    free(c->historial_val);
    c->historial_val = NULL;
    c->historial_val_n = 0;
    c->historial_val_cap = 0;

    if (!c->red_lista) {
        mostrar_mensaje(app, "Error inicializando la red (ver consola)", true);
    }
}

static void accion_cargar_dataset(EstadoApp *app, int idx) {
    CultivoApp *c = &app->cultivos[idx];

    if (c->ds_cargado) {
        if (c->split_listo) dataset_split_free(&c->split);
        dataset_free(&c->ds);
        c->ds_cargado = false;
        c->split_listo = false;
    }

    if (dataset_load(c->ruta_csv, &c->ds) != 0) {
        mostrar_mensaje(app, "Error cargando el dataset (ver consola)", true);
        return;
    }
    c->ds_cargado = true;

    if (dataset_split(&c->ds, &c->split, 0.70f, 0.15f, 42u) != 0) {
        mostrar_mensaje(app, "Error particionando el dataset (ver consola)", true);
        return;
    }
    c->split_listo = true;

    accion_reiniciar_red(app, idx);

    char buf[128];
    snprintf(buf, sizeof(buf), "Dataset de %s cargado: %d muestras", c->nombre, c->ds.n);
    mostrar_mensaje(app, buf, false);
}

static int generar_reporte_entrenamiento(EstadoApp *app, char *ruta_out, size_t len) {
    snprintf(ruta_out, len, "%straining_log.txt", SINA_RUTA_REPORTES_DIR);

    FILE *f = fopen(ruta_out, "w");
    if (!f) return -1;

    time_t ahora = time(NULL);
    fprintf(f, "=== SINA-V - Reporte de entrenamiento ===\n");
    fprintf(f, "Generado: %s", ctime(&ahora));
    fprintf(f, "Topologia (las 3 redes): %d -> %d -> %d (sigmoid / sigmoid)\n\n",
            NN_NUM_ENTRADAS, NN_NUM_OCULTAS, NN_NUM_SALIDAS);

    for (int i = 0; i < SINA_NUM_CULTIVOS; i++) {
        CultivoApp *c = &app->cultivos[i];
        fprintf(f, "--- %s ---\n", c->nombre);
        if (!c->ds_cargado) {
            fprintf(f, "  Dataset no cargado.\n\n");
            continue;
        }
        fprintf(f, "  Dataset       : %d muestras (A=%d B=%d C=%d D=%d)\n",
                c->ds.n, c->ds.n_cat[0], c->ds.n_cat[1], c->ds.n_cat[2], c->ds.n_cat[3]);
        if (c->split_listo) {
            fprintf(f, "  Particion     : train=%d val=%d test=%d\n",
                    c->split.n_train, c->split.n_val, c->split.n_test);
        }
        fprintf(f, "  Tasa aprendiz.: %.4f\n", app->cfg.tasa_aprendizaje);
        fprintf(f, "  Epocas        : %d / %d\n", c->epoca_actual, c->epocas_totales);
        if (c->detenido_temprano) {
            fprintf(f, "  Early stopping: SI (mejor MSE val en epoca %d = %.6f)\n",
                    c->epoca_mejor, c->mejor_mse_val);
        }
        fprintf(f, "  MSE train     : %.6f\n", c->ultimo_mse_train);
        fprintf(f, "  MSE val       : %.6f\n", c->ultimo_mse_val);
        if (c->evaluado_en_test) {
            fprintf(f, "  MSE test      : %.6f\n", c->ultimo_mse_test);
        } else {
            fprintf(f, "  MSE test      : no evaluado todavia\n");
        }

        /* Métricas de clasificación + matriz de confusión sobre el
         * conjunto disponible (test si fue evaluado, si no validación). */
        if (c->red_lista && c->split_listo) {
            Muestra * const *conj = c->evaluado_en_test ? c->split.test : c->split.val;
            int n_conj = c->evaluado_en_test ? c->split.n_test : c->split.n_val;
            const char *etiq = c->evaluado_en_test ? "TEST" : "VALIDACION";
            if (n_conj > 0) {
                Metricas mt = metricas_evaluar(c->red, conj, n_conj, sina_decision_callback);
                fprintf(f, "  --- Metricas (%s, n=%d) ---\n", etiq, mt.n);
                fprintf(f, "  Acierto anomalia (0/1): %.1f%%\n", mt.anom_exactitud * 100.0f);
                fprintf(f, "  Acierto decision (4)  : %.1f%%\n", mt.dec_exactitud * 100.0f);
                fprintf(f, "  Matriz de confusion (filas=esperado, col=predicho):\n");
                fprintf(f, "    %-9s %-7s %-7s %-7s %-7s\n", "esp\\pred",
                        "regar", "plant", "noapto", "interv");
                const char *corta[] = { "regar", "plant", "noapto", "interv" };
                for (int a = 0; a < MET_NUM_ACCIONES; a++) {
                    fprintf(f, "    %-9s", corta[a]);
                    for (int b = 0; b < MET_NUM_ACCIONES; b++)
                        fprintf(f, " %-7d", mt.confusion[a][b]);
                    fprintf(f, "\n");
                }
            }
        }
        fprintf(f, "\n");
    }

    fprintf(f, "NOTA DE RIGOR: las metricas se miden contra etiquetas generadas\n");
    fprintf(f, "por REGLA determinista (ver data/README_DATASET.md, seccion 6),\n");
    fprintf(f, "no contra mediciones de campo. Las ENTRADAS documentales estan\n");
    fprintf(f, "ancladas a datos reales (pH: FONAIAP 1992 por estado; temp/hum:\n");
    fprintf(f, "rangos FAO/INIA), pero las SALIDAS no se midieron en campo. Por\n");
    fprintf(f, "tanto, un acierto alto valida que la red aprende las reglas, no\n");
    fprintf(f, "que acierta en un terreno real. Ninguna fila es 'campo_real'.\n");

    fclose(f);
    return 0;
}

static int generar_reporte_prediccion(EstadoApp *app, char *ruta_out, size_t len) {
    snprintf(ruta_out, len, "%spredictions.txt", SINA_RUTA_REPORTES_DIR);

    if (!app->prediccion_hecha) return -1;

    FILE *f = fopen(ruta_out, "a");
    if (!f) return -1;

    time_t ahora = time(NULL);
    CultivoApp *c = &app->cultivos[app->cultivo_prediccion];
    DecisionSina *d = &app->ultima_decision;

    fprintf(f, "=== SINA-V - Registro de prediccion ===\n");
    fprintf(f, "Fecha: %s", ctime(&ahora));
    fprintf(f, "Cultivo: %s\n", c->nombre);
    fprintf(f, "Entradas: humedad=%s temperatura=%s pH=%s hora=%s tono=%s textura=%s encharcamiento=%s\n",
            app->campos_texto[IN_HUMEDAD], app->campos_texto[IN_TEMPERATURA],
            app->campos_texto[IN_PH], app->campos_texto[IN_HORA_DIA],
            app->campos_texto[IN_TONO_COLOR], app->campos_texto[IN_TEXTURA],
            app->campos_texto[IN_ENCHARCAM]);
    fprintf(f, "Salidas red: indice_estres=%.4f demanda_hidrica=%.4f prob_anomalia=%.4f\n",
            d->salidas[OUT_ESTRES], d->salidas[OUT_DEMANDA], d->salidas[OUT_ANOMALIA]);
    fprintf(f, "Decision: %s\n", d->accion);
    fprintf(f, "Motivo: %s\n", d->motivo);
    fprintf(f, "------------------------------------------------------------\n\n");

    fclose(f);
    return 0;
}

static void accion_predecir(EstadoApp *app) {
    CultivoApp *c = &app->cultivos[app->cultivo_sel];

    if (!c->red_lista) {
        mostrar_mensaje(app, "Cargue primero el dataset de este cultivo (crea la red)", true);
        return;
    }

    Muestra m;
    memset(&m, 0, sizeof(m));
    for (int i = 0; i < DS_NUM_INPUTS; i++) {
        m.inputs_raw[i] = (float)atof(app->campos_texto[i]);
    }
    dataset_normalize_muestra(&m);

    float salidas[NN_NUM_SALIDAS];
    predecir(c->red, m.inputs, salidas);

    app->ultima_decision = sina_decidir_accion(salidas[OUT_ESTRES], salidas[OUT_DEMANDA], salidas[OUT_ANOMALIA]);
    app->prediccion_hecha = true;
    app->cultivo_prediccion = app->cultivo_sel;
}

/* =========================================================
 * MODO IMAGEN
 * Calcula 2 de las 7 entradas a partir de una imagen del terreno:
 *   - tono_color_promedio: media del canal VERDE (0..255). Un terreno
 *     más verde/saludable tiende a un valor más alto.
 *   - textura: índice de UNIFORMIDAD (0..1). Se define como
 *         textura = 1 - (desv_std_luminancia / 128)
 *     acotado a [0,1]. Suelo homogéneo -> desv. baja -> textura alta;
 *     suelo heterogéneo (grumos, piedras, sombras) -> desv. alta ->
 *     textura baja. La constante 128 normaliza la desviación estándar
 *     de una imagen de 8 bits a un rango manejable.
 *
 * Las otras 5 entradas (humedad, temperatura, pH, hora, encharcamiento)
 * NO salen de la imagen: en un despliegue real vendrían de sensores.
 * Aquí se completan a mano.
 * ========================================================= */

/* Libera la textura de la miniatura, si existe. */
static void img_liberar(EstadoApp *app) {
    if (app->img_textura) {
        Texture2D *t = (Texture2D *)app->img_textura;
        UnloadTexture(*t);
        free(t);
        app->img_textura = NULL;
    }
    app->img_cargada = false;
    app->img_nombre[0] = '\0';
}

/* Procesa un archivo de imagen: calcula tono y textura, genera la
 * miniatura y rellena los campos IN_TONO_COLOR e IN_TEXTURA. */
static void img_procesar_archivo(EstadoApp *app, const char *ruta) {
    Image img = LoadImage(ruta);
    if (img.data == NULL) {
        mostrar_mensaje(app, "No se pudo cargar la imagen", true);
        return;
    }

    /* Acumular media del canal verde y de la luminancia; y suma de
     * cuadrados de la luminancia para la desviación estándar. */
    double suma_verde = 0.0;
    double suma_lum = 0.0, suma_lum2 = 0.0;
    long   n = 0;

    /* Sub-muestreo: en imágenes grandes, 1 de cada 'paso' píxeles basta
     * para una media/desviación estables y mantiene el cálculo rápido. */
    int paso = 1;
    long total_px = (long)img.width * (long)img.height;
    if (total_px > 200000) paso = (int)(total_px / 200000) + 1;

    for (int y = 0; y < img.height; y += paso) {
        for (int x = 0; x < img.width; x += paso) {
            Color c = GetImageColor(img, x, y);
            double lum = 0.299 * c.r + 0.587 * c.g + 0.114 * c.b;
            suma_verde += c.g;
            suma_lum   += lum;
            suma_lum2  += lum * lum;
            n++;
        }
    }

    if (n <= 0) {
        UnloadImage(img);
        mostrar_mensaje(app, "Imagen vacia o ilegible", true);
        return;
    }

    double media_verde = suma_verde / (double)n;
    double media_lum = suma_lum / (double)n;
    double var_lum = (suma_lum2 / (double)n) - (media_lum * media_lum);
    if (var_lum < 0.0) var_lum = 0.0; /* por errores de redondeo */
    double desv = sqrt(var_lum);

    float tono = (float)media_verde;                      /* 0..255 */
    float textura = 1.0f - (float)(desv / 128.0);         /* 0..1   */
    if (textura < 0.0f) textura = 0.0f;
    if (textura > 1.0f) textura = 1.0f;

    /* Miniatura para mostrar en pantalla (se redimensiona una copia). */
    Image mini = ImageCopy(img);
    ImageResize(&mini, 72, 72);
    Texture2D *tex = (Texture2D *)malloc(sizeof(Texture2D));
    if (tex) {
        *tex = LoadTextureFromImage(mini);
        img_liberar(app);          /* soltar textura anterior si la había */
        app->img_textura = tex;
    }
    UnloadImage(mini);
    UnloadImage(img);

    /* Guardar valores y rellenar los 2 campos correspondientes. */
    app->img_tono = tono;
    app->img_textura_idx = textura;
    app->img_cargada = true;
    snprintf(app->campos_texto[IN_TONO_COLOR], 32, "%.1f", (double)tono);
    snprintf(app->campos_texto[IN_TEXTURA], 32, "%.3f", (double)textura);

    /* Nombre de archivo (solo el final de la ruta). */
    const char *base = ruta;
    for (const char *p = ruta; *p; p++) {
        if (*p == '/' || *p == '\\') base = p + 1;
    }
    snprintf(app->img_nombre, sizeof(app->img_nombre), "%s", base);

    mostrar_mensaje(app, TextFormat("Imagen procesada: tono=%.0f textura=%.2f",
                                     (double)tono, (double)textura), false);
}

/* =========================================================
 * 5) PANTALLAS
 * ========================================================= */

static const char *NOMBRE_PANTALLA[] = {
    "Menu principal", "Configuracion", "Cargar dataset", "Entrenamiento",
    "Grafico de error", "Prediccion", "Reporte final"
};

static void dibujar_encabezado(const char *titulo) {
    DrawRectangle(0, 0, SINA_ANCHO_VENTANA, 64, COLOR_PANEL);
    DrawRectangleLines(0, 0, SINA_ANCHO_VENTANA, 64, COLOR_BORDE);
    DrawText("SINA-V", MARGEN, 12, 28, COLOR_ACENTO);
    DrawText(titulo, MARGEN, 42, 16, COLOR_TEXTO_TENUE);
    DrawText("Sistema de Inteligencia Neuronal Autonoma - Venezuela",
             SINA_ANCHO_VENTANA - MARGEN - MeasureText("Sistema de Inteligencia Neuronal Autonoma - Venezuela", 12),
             24, 12, COLOR_TEXTO_TENUE);
}

static void pantalla_menu(EstadoApp *app) {
    dibujar_encabezado("Menu principal");

    /* Selector de cultivo activo */
    const char *nombres[SINA_NUM_CULTIVOS] = { "Maiz", "Arroz", "Sorgo" };
    int y_sel = 84;
    DrawText("Cultivo activo:", MARGEN, y_sel, 16, COLOR_TEXTO_TENUE);
    for (int i = 0; i < SINA_NUM_CULTIVOS; i++) {
        Rectangle r = { (float)(MARGEN + 150 + i * 130), (float)y_sel - 6, 120, 30 };
        bool sel = (app->cultivo_sel == i);
        DrawRectangleRec(r, sel ? COLOR_BOTON_HOVER : COLOR_BOTON);
        DrawRectangleLinesEx(r, sel ? 2 : 1, sel ? COLOR_ACENTO : COLOR_BORDE);
        int tw = MeasureText(nombres[i], 16);
        DrawText(nombres[i], (int)(r.x + (r.width - tw) / 2), (int)r.y + 7, 16, COLOR_TEXTO);

        CultivoApp *c = &app->cultivos[i];
        const char *estado = c->red_lista ? (c->epoca_actual > 0 ? "entrenando/listo" : "cargado") : "sin cargar";
        DrawText(estado, (int)r.x, (int)r.y + 32, 11, COLOR_TEXTO_TENUE);

        if (CheckCollisionPointRec(GetMousePosition(), r) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            app->cultivo_sel = i;
        }
    }

    struct { const char *texto; PantallaSina destino; } opciones[] = {
        { "1. Cargar configuracion",   PANTALLA_CONFIG },
        { "2. Cargar dataset",         PANTALLA_DATASET },
        { "3. Entrenar red neuronal",  PANTALLA_ENTRENAMIENTO },
        { "4. Ver grafico de error",   PANTALLA_GRAFICO_ERROR },
        { "5. Realizar prediccion",    PANTALLA_PREDICCION },
        { "6. Generar reporte final",  PANTALLA_REPORTE },
    };

    int y = 170;
    for (size_t i = 0; i < sizeof(opciones) / sizeof(opciones[0]); i++) {
        Rectangle r = { (float)MARGEN, (float)y, 420, 44 };
        if (boton(r, opciones[i].texto, true)) {
            app->pantalla = opciones[i].destino;
        }
        y += 54;
    }

    DrawText("Presione ESC para salir.", MARGEN, y + 10, 14, COLOR_TEXTO_TENUE);

    /* Atajos de teclado 1-6 */
    if (IsKeyPressed(KEY_ONE))   app->pantalla = PANTALLA_CONFIG;
    if (IsKeyPressed(KEY_TWO))   app->pantalla = PANTALLA_DATASET;
    if (IsKeyPressed(KEY_THREE)) app->pantalla = PANTALLA_ENTRENAMIENTO;
    if (IsKeyPressed(KEY_FOUR))  app->pantalla = PANTALLA_GRAFICO_ERROR;
    if (IsKeyPressed(KEY_FIVE))  app->pantalla = PANTALLA_PREDICCION;
    if (IsKeyPressed(KEY_SIX))   app->pantalla = PANTALLA_REPORTE;
}

static bool boton_volver(void) {
    Rectangle r = { (float)MARGEN, (float)(SINA_ALTO_VENTANA - 64), 160, 40 };
    return boton(r, "<< Volver al menu", true);
}

static void pantalla_config(EstadoApp *app) {
    dibujar_encabezado("Configuracion de entrenamiento");

    int y = 96;
    DrawText(TextFormat("Archivo: %s", SINA_RUTA_CONFIG), MARGEN, y, 16, COLOR_TEXTO_TENUE);
    y += 30;
    DrawText(TextFormat("Origen actual: %s", app->cfg.cargada_desde_archivo
                         ? "leido desde archivo" : "valores por defecto"),
              MARGEN, y, 16, COLOR_TEXTO);
    y += 34;
    DrawText(TextFormat("Tasa de aprendizaje: %.4f", app->cfg.tasa_aprendizaje), MARGEN, y, 18, COLOR_TEXTO);
    y += 28;
    DrawText(TextFormat("Epocas configuradas : %d", app->cfg.epocas), MARGEN, y, 18, COLOR_TEXTO);
    y += 40;

    DrawText("Nota: la topologia de red (7 -> 5 -> 3) es fija para SINA-V", MARGEN, y, 14, COLOR_TEXTO_TENUE);
    y += 20;
    DrawText("y no se modifica desde este archivo.", MARGEN, y, 14, COLOR_TEXTO_TENUE);
    y += 40;

    Rectangle r_recargar = { (float)MARGEN, (float)y, 280, 40 };
    if (boton(r_recargar, "Recargar data/config.txt", true)) {
        config_cargar(SINA_RUTA_CONFIG, &app->cfg);
        mostrar_mensaje(app, "Configuracion recargada", false);
    }

    if (boton_volver()) app->pantalla = PANTALLA_MENU;
}

static void pantalla_dataset(EstadoApp *app) {
    dibujar_encabezado("Cargar dataset");

    int y = 90;
    for (int i = 0; i < SINA_NUM_CULTIVOS; i++) {
        CultivoApp *c = &app->cultivos[i];
        Rectangle panel = { (float)MARGEN, (float)y, SINA_ANCHO_VENTANA - 2.0f * MARGEN, 110 };
        DrawRectangleRec(panel, COLOR_PANEL);
        DrawRectangleLinesEx(panel, 1, COLOR_BORDE);

        char titulo[32];
        snprintf(titulo, sizeof(titulo), "%s  (%s)", c->nombre, c->ruta_csv);
        DrawText(titulo, (int)panel.x + 12, (int)panel.y + 10, 16, COLOR_TEXTO);

        if (c->ds_cargado) {
            DrawText(TextFormat("Muestras: %d   A=%d B=%d C=%d D=%d",
                                 c->ds.n, c->ds.n_cat[0], c->ds.n_cat[1], c->ds.n_cat[2], c->ds.n_cat[3]),
                      (int)panel.x + 12, (int)panel.y + 36, 14, COLOR_TEXTO_TENUE);
            if (c->split_listo) {
                DrawText(TextFormat("Particion -> train=%d  val=%d  test=%d",
                                     c->split.n_train, c->split.n_val, c->split.n_test),
                          (int)panel.x + 12, (int)panel.y + 56, 14, COLOR_TEXTO_TENUE);
            }
            DrawText(c->red_lista ? "Red inicializada y lista." : "Red NO inicializada.",
                      (int)panel.x + 12, (int)panel.y + 76, 14,
                      c->red_lista ? COLOR_ACENTO : COLOR_AMBAR);
        } else {
            DrawText("Dataset no cargado todavia.", (int)panel.x + 12, (int)panel.y + 40, 14, COLOR_TEXTO_TENUE);
        }

        Rectangle r_btn = { panel.x + panel.width - 190, panel.y + 35, 170, 40 };
        if (boton(r_btn, c->ds_cargado ? "Recargar" : "Cargar", true)) {
            accion_cargar_dataset(app, i);
        }

        y += 122;
    }

    if (boton_volver()) app->pantalla = PANTALLA_MENU;
}

static void pantalla_entrenamiento(EstadoApp *app) {
    dibujar_encabezado("Entrenamiento");
    CultivoApp *c = &app->cultivos[app->cultivo_sel];

    DrawText(TextFormat("Cultivo: %s", c->nombre), MARGEN, 84, 18, COLOR_TEXTO);

    if (!c->red_lista) {
        DrawText("Este cultivo no tiene dataset/red cargados.", MARGEN, 130, 16, COLOR_AMBAR);
        DrawText("Vaya a 'Cargar dataset' primero.", MARGEN, 154, 16, COLOR_TEXTO_TENUE);
        if (boton_volver()) app->pantalla = PANTALLA_MENU;
        return;
    }

    /* Avanzar entrenamiento mientras esté activo. En modo acelerado se
     * corren varias épocas por frame; el gráfico y las métricas se
     * refrescan al final del frame (no en cada época interna, para no
     * frenar la UI). */
    if (c->entrenando && c->epoca_actual < c->epocas_totales) {
        int pasos = (c->epocas_por_frame > 0) ? c->epocas_por_frame : 1;

        for (int p = 0; p < pasos && c->epoca_actual < c->epocas_totales; p++) {
            double mse_train = entrenar_una_epoca(c->red, c->split.train, c->split.n_train);
            double mse_val = evaluar_red(c->red, c->split.val, c->split.n_val);
            historial_val_push(c, mse_val);
            c->ultimo_mse_train = mse_train;
            c->ultimo_mse_val = mse_val;
            c->epoca_actual++;

            /* --- Early stopping: ¿mejoró la validación? --- */
            if (mse_val < c->mejor_mse_val - 1e-6) {
                c->mejor_mse_val = mse_val;
                c->epoca_mejor = c->epoca_actual;
                c->epocas_sin_mejora = 0;
            } else {
                c->epocas_sin_mejora++;
            }

            if (c->early_stopping_on && c->epocas_sin_mejora >= c->paciencia) {
                c->entrenando = false;
                c->detenido_temprano = true;
                mostrar_mensaje(app, TextFormat(
                    "Early stopping: sin mejora en %d epocas (mejor en epoca %d, MSE val %.6f)",
                    c->paciencia, c->epoca_mejor, c->mejor_mse_val), false);
                break;
            }

            if (c->epoca_actual >= c->epocas_totales) {
                c->entrenando = false;
                mostrar_mensaje(app, "Entrenamiento completado", false);
            }
        }

        /* Recalcular métricas en vivo sobre validación (1 vez por frame). */
        Metricas mv = metricas_evaluar(c->red, c->split.val, c->split.n_val,
                                       sina_decision_callback);
        c->exactitud_anom_val = mv.anom_exactitud;
        c->exactitud_dec_val = mv.dec_exactitud;
        c->metricas_listas = true;
    }

    int y = 116;
    DrawText(TextFormat("Epoca: %d / %d", c->epoca_actual, c->epocas_totales), MARGEN, y, 18, COLOR_TEXTO);
    y += 26;
    DrawText(TextFormat("MSE entrenamiento: %.6f      MSE validacion: %.6f",
                         c->ultimo_mse_train, c->ultimo_mse_val), MARGEN, y, 16, COLOR_TEXTO_TENUE);
    y += 22;

    /* Métricas en vivo: exactitud de anomalía y de decisión (sobre val) */
    if (c->metricas_listas) {
        DrawText(TextFormat("Acierto anomalia (val): %.1f%%      Acierto decision (val): %.1f%%",
                            c->exactitud_anom_val * 100.0f,
                            c->exactitud_dec_val * 100.0f),
                 MARGEN, y, 16, COLOR_ACENTO);
    } else {
        DrawText("Acierto (val): se calcula al entrenar", MARGEN, y, 16, COLOR_TEXTO_TENUE);
    }
    y += 12;

    /* Estado de early stopping / modo acelerado */
    DrawText(TextFormat("Modo: %s   |   Early stopping: %s (paciencia %d)%s",
                        (c->epocas_por_frame > 1)
                            ? TextFormat("acelerado x%d", c->epocas_por_frame) : "normal x1",
                        c->early_stopping_on ? "ON" : "off",
                        c->paciencia,
                        c->detenido_temprano ? "  [DETENIDO]" : ""),
             MARGEN, y + 10, 14, COLOR_TEXTO_TENUE);
    y += 34;

    Rectangle barra = { (float)MARGEN, (float)y, SINA_ANCHO_VENTANA - 2.0f * MARGEN, 36 };
    float fraccion = (c->epocas_totales > 0) ? (float)c->epoca_actual / (float)c->epocas_totales : 0.0f;
    dibujar_barra_progreso(barra, fraccion, TextFormat("%d / %d epocas", c->epoca_actual, c->epocas_totales));
    y += 56;

    int n_train_hist = 0;
    const double *hist_train = red_historial_error(c->red, &n_train_hist);
    Rectangle area_grafico = { (float)MARGEN, (float)y, SINA_ANCHO_VENTANA - 2.0f * MARGEN, 220 };
    dibujar_grafico_error(area_grafico,
                           hist_train, n_train_hist, "MSE train", COLOR_ACENTO,
                           c->historial_val, c->historial_val_n, "MSE val", COLOR_ACENTO_2);
    y += 236;

    bool puede_entrenar = c->epoca_actual < c->epocas_totales;
    Rectangle r1 = { (float)MARGEN, (float)y, 180, 40 };
    if (boton(r1, c->entrenando ? "Pausar" : "Entrenar", puede_entrenar)) {
        c->entrenando = !c->entrenando;
    }

    Rectangle r2 = { (float)MARGEN + 190, (float)y, 180, 40 };
    if (boton(r2, "Reiniciar red", true)) {
        accion_reiniciar_red(app, app->cultivo_sel);
        mostrar_mensaje(app, "Red reiniciada con pesos nuevos", false);
    }

    Rectangle r3 = { (float)MARGEN + 380, (float)y, 200, 40 };
    if (boton(r3, "Evaluar en TEST", c->split.n_test > 0)) {
        c->ultimo_mse_test = evaluar_red(c->red, c->split.test, c->split.n_test);
        c->evaluado_en_test = true;
        mostrar_mensaje(app, TextFormat("MSE en test: %.6f", c->ultimo_mse_test), false);
    }

    Rectangle r4 = { (float)MARGEN + 590, (float)y, 200, 40 };
    if (boton(r4, "Guardar pesos", true)) {
        char ruta[160];
        snprintf(ruta, sizeof(ruta), "%spesos_%s.txt", SINA_RUTA_REPORTES_DIR, c->nombre);
        if (guardar_pesos(c->red, ruta) == 0) {
            mostrar_mensaje(app, TextFormat("Pesos guardados en %s", ruta), false);
        } else {
            mostrar_mensaje(app, "Error guardando pesos (ver consola)", true);
        }
    }

    /* --- Segunda fila: controles de aceleración y early stopping --- */
    float y2 = (float)y + 50;

    /* Ciclar épocas por frame: 1 -> 5 -> 10 -> 25 -> 1 ... */
    Rectangle b_accel = { (float)MARGEN, y2, 230, 36 };
    if (boton(b_accel, TextFormat("Velocidad: x%d", c->epocas_por_frame), true)) {
        if      (c->epocas_por_frame < 5)  c->epocas_por_frame = 5;
        else if (c->epocas_por_frame < 10) c->epocas_por_frame = 10;
        else if (c->epocas_por_frame < 25) c->epocas_por_frame = 25;
        else                                c->epocas_por_frame = 1;
    }

    /* Toggle early stopping */
    Rectangle b_es = { (float)MARGEN + 240, y2, 260, 36 };
    if (boton(b_es, TextFormat("Early stopping: %s", c->early_stopping_on ? "ON" : "OFF"), true)) {
        c->early_stopping_on = !c->early_stopping_on;
        if (c->early_stopping_on) {
            mostrar_mensaje(app, TextFormat("Early stopping ON (paciencia %d epocas)", c->paciencia), false);
        } else {
            mostrar_mensaje(app, "Early stopping OFF", false);
        }
    }

    /* Ajustar paciencia: 10 -> 20 -> 40 -> 10 ... */
    Rectangle b_pac = { (float)MARGEN + 510, y2, 230, 36 };
    if (boton(b_pac, TextFormat("Paciencia: %d", c->paciencia), true)) {
        if      (c->paciencia < 20) c->paciencia = 20;
        else if (c->paciencia < 40) c->paciencia = 40;
        else                         c->paciencia = 10;
    }

    if (c->evaluado_en_test) {
        DrawText(TextFormat("Ultimo MSE en TEST: %.6f", c->ultimo_mse_test), MARGEN, (int)y2 + 44, 14, COLOR_TEXTO_TENUE);
    }

    if (boton_volver()) app->pantalla = PANTALLA_MENU;
}

static void pantalla_grafico_error(EstadoApp *app) {
    dibujar_encabezado("Grafico de error");
    CultivoApp *c = &app->cultivos[app->cultivo_sel];

    DrawText(TextFormat("Cultivo: %s", c->nombre), MARGEN, 84, 18, COLOR_TEXTO);

    int n_train_hist = 0;
    const double *hist_train = c->red_lista ? red_historial_error(c->red, &n_train_hist) : NULL;

    Rectangle area = { (float)MARGEN, 120, SINA_ANCHO_VENTANA - 2.0f * MARGEN, SINA_ALTO_VENTANA - 200.0f };
    dibujar_grafico_error(area,
                           hist_train, n_train_hist, "MSE train", COLOR_ACENTO,
                           c->historial_val, c->historial_val_n, "MSE val", COLOR_ACENTO_2);

    if (boton_volver()) app->pantalla = PANTALLA_MENU;
}

static void pantalla_prediccion(EstadoApp *app) {
    dibujar_encabezado("Realizar prediccion");

    const char *nombres[SINA_NUM_CULTIVOS] = { "Maiz", "Arroz", "Sorgo" };
    DrawText("Cultivo:", MARGEN, 84, 16, COLOR_TEXTO_TENUE);
    for (int i = 0; i < SINA_NUM_CULTIVOS; i++) {
        Rectangle r = { (float)(MARGEN + 90 + i * 110), 78, 100, 28 };
        bool sel = (app->cultivo_sel == i);
        DrawRectangleRec(r, sel ? COLOR_BOTON_HOVER : COLOR_BOTON);
        DrawRectangleLinesEx(r, sel ? 2 : 1, sel ? COLOR_ACENTO : COLOR_BORDE);
        int tw = MeasureText(nombres[i], 14);
        DrawText(nombres[i], (int)(r.x + (r.width - tw) / 2), (int)r.y + 7, 14, COLOR_TEXTO);
        if (CheckCollisionPointRec(GetMousePosition(), r) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            app->cultivo_sel = i;
        }
    }

    int col_ancho = (SINA_ANCHO_VENTANA - 2 * MARGEN - 40) / 2;
    int y0 = 150;
    for (int i = 0; i < DS_NUM_INPUTS; i++) {
        int col = i / 4;
        int fila = i % 4;
        Rectangle r = { (float)(MARGEN + col * (col_ancho + 40)), (float)(y0 + fila * 64), (float)col_ancho, 34 };

        if (CheckCollisionPointRec(GetMousePosition(), r) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            app->campo_activo = i;
        }
        dibujar_campo_texto(r, ETIQUETAS_ENTRADA[i], app->campos_texto[i], app->campo_activo == i);
    }

    if (IsKeyPressed(KEY_TAB)) {
        app->campo_activo = (app->campo_activo + 1) % DS_NUM_INPUTS;
    }
    if (app->campo_activo >= 0 && app->campo_activo < DS_NUM_INPUTS) {
        campo_texto_manejar_teclado(app->campos_texto[app->campo_activo], 32);
    }

    /* ---- Modo imagen: arrastrar una imagen calcula tono y textura ---- */
    if (IsFileDropped()) {
        FilePathList caidos = LoadDroppedFiles();
        if (caidos.count > 0) {
            img_procesar_archivo(app, caidos.paths[0]);
        }
        UnloadDroppedFiles(caidos);
    }

    /* Panel del modo imagen — colocado DEBAJO de los campos, horizontal,
     * para no pisar la columna derecha (tono/textura/encharcamiento). */
    int y_img = y0 + 4 * 64 + 10;
    Rectangle pimg = { (float)MARGEN, (float)y_img, (float)(SINA_ANCHO_VENTANA - 2 * MARGEN), 96.0f };
    DrawRectangleRec(pimg, COLOR_PANEL);
    DrawRectangleLinesEx(pimg, 1, COLOR_BORDE);
    DrawText("Modo imagen", (int)pimg.x + 12, (int)pimg.y + 8, 15, COLOR_ACENTO);
    DrawText("Arrastra una imagen del terreno a la ventana: calcula TONO y TEXTURA (2 campos).",
             (int)pimg.x + 12, (int)pimg.y + 28, 12, COLOR_TEXTO_TENUE);
    DrawText("Las otras 5 variables van a mano (vendrían de sensores).",
             (int)pimg.x + 12, (int)pimg.y + 44, 12, COLOR_TEXTO_TENUE);

    if (app->img_cargada && app->img_textura) {
        /* Miniatura (72x72) DENTRO del panel, pegada al borde derecho. */
        Texture2D *tex = (Texture2D *)app->img_textura;
        int mini_x = (int)(pimg.x + pimg.width - 72 - 12);
        int mini_y = (int)(pimg.y + 12);
        DrawTexture(*tex, mini_x, mini_y, WHITE);

        /* Datos de la imagen (una línea, sin chocar con la miniatura). */
        DrawText(TextFormat("Tono: %.0f/255   Textura: %.2f",
                            (double)app->img_tono, (double)app->img_textura_idx),
                 (int)pimg.x + 12, (int)pimg.y + 66, 12, COLOR_TEXTO);

        /* Botón limpiar imagen, a la izquierda de la miniatura. */
        Rectangle blimp = { pimg.x + 260, pimg.y + 60, 130, 24 };
        if (boton(blimp, "Limpiar imagen", true)) {
            img_liberar(app);
            app->campos_texto[IN_TONO_COLOR][0] = '\0';
            app->campos_texto[IN_TEXTURA][0] = '\0';
        }
    } else {
        DrawText("(sin imagen cargada)", (int)pimg.x + 12, (int)pimg.y + 66, 12, COLOR_TEXTO_TENUE);
    }

    int y_btn = y_img + (int)pimg.height + 12;
    Rectangle r_predecir = { (float)MARGEN, (float)y_btn, 200, 42 };
    if (boton(r_predecir, "Predecir", true) || (app->campo_activo >= 0 && IsKeyPressed(KEY_ENTER))) {
        accion_predecir(app);
    }

    /* Botón "Limpiar campos": borra las 7 entradas y la imagen, para
     * empezar una predicción nueva sin borrar campo por campo. */
    Rectangle r_limpiar = { (float)(MARGEN + 210), (float)y_btn, 200, 42 };
    if (boton(r_limpiar, "Limpiar campos", true)) {
        for (int i = 0; i < DS_NUM_INPUTS; i++) {
            app->campos_texto[i][0] = '\0';
        }
        img_liberar(app);
        app->prediccion_hecha = false;
        app->campo_activo = -1;
        mostrar_mensaje(app, "Campos limpiados", false);
    }

    if (app->prediccion_hecha) {
        DecisionSina *d = &app->ultima_decision;
        Rectangle panel = { (float)MARGEN, (float)(y_btn + 56), SINA_ANCHO_VENTANA - 2.0f * MARGEN, 150 };
        DrawRectangleRec(panel, COLOR_PANEL);
        DrawRectangleLinesEx(panel, 1, COLOR_BORDE);

        DrawText(TextFormat("Indice de estres:      %.3f", d->salidas[OUT_ESTRES]),
                  (int)panel.x + 14, (int)panel.y + 12, 16, COLOR_TEXTO);
        DrawText(TextFormat("Demanda hidrica:       %.3f", d->salidas[OUT_DEMANDA]),
                  (int)panel.x + 14, (int)panel.y + 34, 16, COLOR_TEXTO);
        DrawText(TextFormat("Probabilidad anomalia: %.3f", d->salidas[OUT_ANOMALIA]),
                  (int)panel.x + 14, (int)panel.y + 56, 16, COLOR_TEXTO);

        /* Aptitud y confianza: lectura de riesgo continua */
        DrawText(TextFormat("Aptitud: %.0f%%    Confianza: %.0f%%",
                            (double)(d->aptitud * 100.0f), (double)(d->confianza * 100.0f)),
                  (int)panel.x + 340, (int)panel.y + 12, 16, COLOR_ACENTO);
        if (d->abstiene) {
            DrawText("[ABSTENCION: caso fronterizo]", (int)panel.x + 340, (int)panel.y + 34, 14, COLOR_ALERTA);
        }

        bool favorable = (strcmp(d->accion, "regar y plantar") == 0) || (strcmp(d->accion, "plantar y esperar") == 0);
        Color color_accion = favorable ? COLOR_ACENTO : COLOR_ALERTA;
        DrawText(TextFormat("Decision: %s", d->accion), (int)panel.x + 14, (int)panel.y + 84, 20, color_accion);
        DrawText(d->motivo, (int)panel.x + 14, (int)panel.y + 110, 13, COLOR_TEXTO_TENUE);

        DrawText("Entrenada con datos documental+sintetico (salidas por regla):",
                  (int)panel.x + 14, (int)panel.y + 132, 12, COLOR_AMBAR);
    }

    if (boton_volver()) app->pantalla = PANTALLA_MENU;
}

static void pantalla_reporte(EstadoApp *app) {
    dibujar_encabezado("Generar reporte final");

    int y = 100;
    DrawText("Esto guarda el estado de entrenamiento de las 3 redes en", MARGEN, y, 16, COLOR_TEXTO_TENUE);
    y += 22;
    DrawText("reports/training_log.txt, y la ultima prediccion realizada", MARGEN, y, 16, COLOR_TEXTO_TENUE);
    y += 22;
    DrawText("(si existe) en reports/predictions.txt", MARGEN, y, 16, COLOR_TEXTO_TENUE);
    y += 50;

    Rectangle r = { (float)MARGEN, (float)y, 260, 44 };
    if (boton(r, "Generar reporte", true)) {
        char ruta1[160], ruta2[160];
        int ok1 = generar_reporte_entrenamiento(app, ruta1, sizeof(ruta1));
        int ok2 = generar_reporte_prediccion(app, ruta2, sizeof(ruta2));

        if (ok1 == 0) {
            mostrar_mensaje(app, TextFormat("Reporte guardado en %s", ruta1), false);
        } else {
            mostrar_mensaje(app, "No se pudo escribir training_log.txt (ver consola)", true);
        }
        if (ok2 != 0 && app->prediccion_hecha) {
            fprintf(stderr, "[interface] AVISO: no se pudo escribir %s\n", ruta2);
        }
    }

    if (boton_volver()) app->pantalla = PANTALLA_MENU;
}

/* =========================================================
 * 6) API PÚBLICA
 * ========================================================= */

void interface_inicializar(EstadoApp *app) {
    memset(app, 0, sizeof(EstadoApp));

    app->pantalla = PANTALLA_MENU;
    app->cultivo_sel = SINA_IDX_MAIZ;
    app->campo_activo = -1;
    app->cultivo_prediccion = -1;

    app->cultivos[SINA_IDX_MAIZ].nombre   = "maiz";
    app->cultivos[SINA_IDX_MAIZ].ruta_csv  = SINA_RUTA_DATASET_MAIZ;
    app->cultivos[SINA_IDX_ARROZ].nombre  = "arroz";
    app->cultivos[SINA_IDX_ARROZ].ruta_csv = SINA_RUTA_DATASET_ARROZ;
    app->cultivos[SINA_IDX_SORGO].nombre  = "sorgo";
    app->cultivos[SINA_IDX_SORGO].ruta_csv = SINA_RUTA_DATASET_SORGO;

    config_cargar(SINA_RUTA_CONFIG, &app->cfg);

    for (int i = 0; i < DS_NUM_INPUTS; i++) {
        app->campos_texto[i][0] = '\0';
    }
}

void interface_actualizar_y_dibujar(EstadoApp *app) {
    ClearBackground(COLOR_FONDO);

    switch (app->pantalla) {
        case PANTALLA_MENU:           pantalla_menu(app); break;
        case PANTALLA_CONFIG:         pantalla_config(app); break;
        case PANTALLA_DATASET:        pantalla_dataset(app); break;
        case PANTALLA_ENTRENAMIENTO:  pantalla_entrenamiento(app); break;
        case PANTALLA_GRAFICO_ERROR:  pantalla_grafico_error(app); break;
        case PANTALLA_PREDICCION:     pantalla_prediccion(app); break;
        case PANTALLA_REPORTE:        pantalla_reporte(app); break;
        default:
            pantalla_menu(app);
            break;
    }

    dibujar_mensaje(app);

    /* Pie de pantalla con el nombre de la pantalla actual, util en depuracion */
    DrawText(NOMBRE_PANTALLA[app->pantalla], SINA_ANCHO_VENTANA - 180, SINA_ALTO_VENTANA - 24, 12, COLOR_TEXTO_TENUE);
}

void interface_liberar(EstadoApp *app) {
    /* Soltar la textura del modo imagen si quedó cargada. */
    img_liberar(app);

    for (int i = 0; i < SINA_NUM_CULTIVOS; i++) {
        CultivoApp *c = &app->cultivos[i];
        if (c->red) liberar_red(c->red);
        if (c->split_listo) dataset_split_free(&c->split);
        if (c->ds_cargado) dataset_free(&c->ds);
        free(c->historial_val);
    }
}
