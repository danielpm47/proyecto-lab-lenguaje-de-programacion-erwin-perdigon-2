/*
 * SINA-V — neural_network.c
 * Implementación del núcleo de red neuronal.
 *
 * Nota de diseño: este módulo NO imprime nada por stdout durante el
 * entrenamiento (salvo red_imprimir_resumen(), pensada solo para
 * depuración rápida). Toda la presentación visual (barra de progreso,
 * gráfico de error, pantallas raylib) vive en interface.c y se conecta
 * aquí únicamente a través de CallbackProgreso. Esto refleja la
 * división de trabajo planteada en el enunciado: Estudiante 1 (núcleo
 * matemático) / Estudiante 2 (interfaz).
 */

/* Necesario para strtok_r() bajo -std=c11/-std=gnu11 estrictos (ver
 * misma nota en dataset.c). Debe ir ANTES de cualquier #include. */
#define _POSIX_C_SOURCE 200809L

#include "neural_network.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* =========================================================
 * FUNCIONES DE ACTIVACIÓN Y DERIVADAS
 * ========================================================= */

static double activar(double neta, TipoActivacion act) {
    switch (act) {
        case ACT_SIGMOID:
            return 1.0 / (1.0 + exp(-neta));
        case ACT_RELU:
            return (neta > 0.0) ? neta : 0.0;
        case ACT_LINEAL:
        default:
            return neta;
    }
}

/* Derivada de la función de activación respecto a 'neta'.
 * Para sigmoid se aprovecha que ya conocemos la salida = sigmoid(neta),
 * lo que evita recalcular exp() (salida*(1-salida) es la identidad
 * estándar de la derivada de la sigmoide). */
static double derivada_activacion(double neta, double salida, TipoActivacion act) {
    switch (act) {
        case ACT_SIGMOID:
            return salida * (1.0 - salida);
        case ACT_RELU:
            return (neta > 0.0) ? 1.0 : 0.0;
        case ACT_LINEAL:
        default:
            return 1.0;
    }
}

static const char *texto_activacion(TipoActivacion act) {
    switch (act) {
        case ACT_SIGMOID: return "SIGMOID";
        case ACT_RELU:    return "RELU";
        case ACT_LINEAL:  return "LINEAL";
        default:          return "SIGMOID";
    }
}

static TipoActivacion activacion_desde_texto(const char *s) {
    if (strcmp(s, "RELU") == 0)   return ACT_RELU;
    if (strcmp(s, "LINEAL") == 0) return ACT_LINEAL;
    return ACT_SIGMOID;
}

/* =========================================================
 * INICIALIZACIÓN DE PESOS
 * Heurística de Xavier/Glorot simplificada: pesos uniformes en
 * [-limite, limite] con limite = 1/sqrt(num_entradas_de_la_neurona).
 * Evita que las neuronas empiecen saturadas (sigmoid) o "muertas"
 * (ReLU) cuando la cantidad de entradas es grande.
 * ========================================================= */

static double peso_aleatorio(unsigned int *seed, int num_entradas_neurona) {
    double limite = 1.0 / sqrt((double)(num_entradas_neurona > 0 ? num_entradas_neurona : 1));
    double r = (double)rand_r(seed) / (double)RAND_MAX; /* [0,1] */
    return (r * 2.0 - 1.0) * limite;                    /* [-limite, limite] */
}

/* =========================================================
 * HISTORIAL DE ERROR (crece dinámicamente)
 * ========================================================= */

static int historial_push(RedNeuronal *red, double valor) {
    if (red->historial_n >= red->historial_cap) {
        int nueva_cap = (red->historial_cap == 0) ? 64 : red->historial_cap * 2;
        double *tmp = (double *)realloc(red->historial_error,
                                         (size_t)nueva_cap * sizeof(double));
        if (!tmp) {
            fprintf(stderr, "[nn] ERROR: realloc falló creciendo historial de error\n");
            return -1;
        }
        red->historial_error = tmp;
        red->historial_cap = nueva_cap;
    }
    red->historial_error[red->historial_n++] = valor;
    return 0;
}

/* =========================================================
 * inicializar_red() / liberar_red()
 * ========================================================= */

RedNeuronal *inicializar_red(int num_entradas, int num_capas,
                              const int *neuronas_por_capa,
                              const TipoActivacion *activaciones,
                              double tasa_aprendizaje,
                              unsigned int seed) {
    if (num_entradas <= 0 || num_capas <= 0 || !neuronas_por_capa || !activaciones) {
        fprintf(stderr, "[nn] ERROR: parámetros inválidos en inicializar_red\n");
        return NULL;
    }

    RedNeuronal *red = (RedNeuronal *)calloc(1, sizeof(RedNeuronal));
    if (!red) {
        fprintf(stderr, "[nn] ERROR: calloc falló para RedNeuronal\n");
        return NULL;
    }

    red->num_entradas = num_entradas;
    red->num_capas = num_capas;
    red->tasa_aprendizaje = tasa_aprendizaje;
    red->historial_error = NULL;
    red->historial_n = 0;
    red->historial_cap = 0;

    red->ultima_entrada = (double *)calloc((size_t)num_entradas, sizeof(double));
    if (!red->ultima_entrada) {
        fprintf(stderr, "[nn] ERROR: calloc falló para ultima_entrada\n");
        free(red);
        return NULL;
    }

    red->capas = (Capa *)calloc((size_t)num_capas, sizeof(Capa));
    if (!red->capas) {
        fprintf(stderr, "[nn] ERROR: calloc falló para arreglo de capas\n");
        free(red->ultima_entrada);
        free(red);
        return NULL;
    }

    unsigned int s = seed;

    for (int c = 0; c < num_capas; c++) {
        int n_neuronas = neuronas_por_capa[c];
        int n_entradas_capa = (c == 0) ? num_entradas : neuronas_por_capa[c - 1];

        if (n_neuronas <= 0) {
            fprintf(stderr, "[nn] ERROR: capa %d tiene %d neuronas (debe ser > 0)\n",
                    c, n_neuronas);
            liberar_red(red);
            return NULL;
        }

        Capa *capa = &red->capas[c];
        capa->num_neuronas = n_neuronas;
        capa->num_entradas_por_neurona = n_entradas_capa;
        capa->activacion = activaciones[c];
        capa->neuronas = (Neurona *)calloc((size_t)n_neuronas, sizeof(Neurona));
        if (!capa->neuronas) {
            fprintf(stderr, "[nn] ERROR: calloc falló para neuronas de capa %d\n", c);
            liberar_red(red);
            return NULL;
        }

        for (int n = 0; n < n_neuronas; n++) {
            Neurona *neu = &capa->neuronas[n];
            neu->num_pesos = n_entradas_capa;
            neu->pesos = (double *)malloc((size_t)n_entradas_capa * sizeof(double));
            if (!neu->pesos) {
                fprintf(stderr, "[nn] ERROR: malloc falló para pesos (capa %d, neurona %d)\n",
                        c, n);
                liberar_red(red);
                return NULL;
            }
            for (int j = 0; j < n_entradas_capa; j++) {
                neu->pesos[j] = peso_aleatorio(&s, n_entradas_capa);
            }
            neu->bias = peso_aleatorio(&s, n_entradas_capa);
            neu->neta = 0.0;
            neu->salida = 0.0;
            neu->delta = 0.0;
        }
    }

    return red;
}

void liberar_red(RedNeuronal *red) {
    if (!red) return;

    if (red->capas) {
        for (int c = 0; c < red->num_capas; c++) {
            Capa *capa = &red->capas[c];
            if (capa->neuronas) {
                for (int n = 0; n < capa->num_neuronas; n++) {
                    free(capa->neuronas[n].pesos);
                    capa->neuronas[n].pesos = NULL;
                }
                free(capa->neuronas);
                capa->neuronas = NULL;
            }
        }
        free(red->capas);
        red->capas = NULL;
    }

    free(red->ultima_entrada);
    red->ultima_entrada = NULL;

    free(red->historial_error);
    red->historial_error = NULL;
    red->historial_n = 0;
    red->historial_cap = 0;

    free(red);
}

/* =========================================================
 * forward_propagation()
 * ========================================================= */

void forward_propagation(RedNeuronal *red, const float *entradas) {
    if (!red || !entradas) return;

    /* Cachear la entrada: backpropagation() la necesita para ajustar
     * los pesos de la primera capa oculta. */
    for (int j = 0; j < red->num_entradas; j++) {
        red->ultima_entrada[j] = (double)entradas[j];
    }

    for (int c = 0; c < red->num_capas; c++) {
        Capa *capa = &red->capas[c];
        for (int n = 0; n < capa->num_neuronas; n++) {
            Neurona *neu = &capa->neuronas[n];
            double suma = neu->bias;
            for (int j = 0; j < neu->num_pesos; j++) {
                double entrada_j = (c == 0) ? red->ultima_entrada[j]
                                             : red->capas[c - 1].neuronas[j].salida;
                suma += neu->pesos[j] * entrada_j;
            }
            neu->neta = suma;
            neu->salida = activar(suma, capa->activacion);
        }
    }
}

/* =========================================================
 * backpropagation()
 * ========================================================= */

double backpropagation(RedNeuronal *red, const float *salidas_esperadas) {
    if (!red || !salidas_esperadas) return 0.0;

    int ultima = red->num_capas - 1;
    Capa *capa_salida = &red->capas[ultima];

    /* ---- 1) Delta de la capa de salida + acumular error cuadrático ---- */
    double suma_error_cuadrado = 0.0;
    for (int k = 0; k < capa_salida->num_neuronas; k++) {
        Neurona *neu = &capa_salida->neuronas[k];
        double error = neu->salida - (double)salidas_esperadas[k];
        suma_error_cuadrado += error * error;
        neu->delta = error * derivada_activacion(neu->neta, neu->salida, capa_salida->activacion);
    }
    double mse = suma_error_cuadrado / (double)capa_salida->num_neuronas;

    /* ---- 2) Delta de las capas ocultas, de atrás hacia adelante ---- */
    for (int c = ultima - 1; c >= 0; c--) {
        Capa *capa = &red->capas[c];
        Capa *capa_siguiente = &red->capas[c + 1];
        for (int j = 0; j < capa->num_neuronas; j++) {
            Neurona *neu = &capa->neuronas[j];
            double suma = 0.0;
            for (int k = 0; k < capa_siguiente->num_neuronas; k++) {
                Neurona *neu_sig = &capa_siguiente->neuronas[k];
                suma += neu_sig->delta * neu_sig->pesos[j];
            }
            neu->delta = suma * derivada_activacion(neu->neta, neu->salida, capa->activacion);
        }
    }

    /* ---- 3) Actualizar pesos y bias de TODAS las capas ---- */
    for (int c = 0; c < red->num_capas; c++) {
        Capa *capa = &red->capas[c];
        for (int n = 0; n < capa->num_neuronas; n++) {
            Neurona *neu = &capa->neuronas[n];
            for (int j = 0; j < neu->num_pesos; j++) {
                double entrada_j = (c == 0) ? red->ultima_entrada[j]
                                             : red->capas[c - 1].neuronas[j].salida;
                neu->pesos[j] -= red->tasa_aprendizaje * neu->delta * entrada_j;
            }
            neu->bias -= red->tasa_aprendizaje * neu->delta;
        }
    }

    return mse;
}

/* =========================================================
 * predecir()
 * ========================================================= */

void predecir(RedNeuronal *red, const float *entradas_norm, float *salidas_out) {
    if (!red || !entradas_norm || !salidas_out) return;

    forward_propagation(red, entradas_norm);

    Capa *capa_salida = &red->capas[red->num_capas - 1];
    for (int k = 0; k < capa_salida->num_neuronas; k++) {
        salidas_out[k] = (float)capa_salida->neuronas[k].salida;
    }
    /* Nota: salidas_out[OUT_ANOMALIA] queda como probabilidad continua
     * en [0,1] (salida de la sigmoide), NO como 0/1 binario. La capa de
     * presentación/decisión (main.c / interface.c) decide el umbral
     * (típicamente >= 0.5) según el criterio agronómico del proyecto. */
}

/* =========================================================
 * entrenar_una_epoca() / evaluar_red()
 * ========================================================= */

double entrenar_una_epoca(RedNeuronal *red, Muestra * const *muestras, int n_muestras) {
    if (!red || !muestras || n_muestras <= 0) return 0.0;

    double suma_mse = 0.0;
    for (int i = 0; i < n_muestras; i++) {
        const Muestra *m = muestras[i];
        forward_propagation(red, m->inputs);
        suma_mse += backpropagation(red, m->outputs);
    }
    double mse_epoca = suma_mse / (double)n_muestras;

    /* Se registra aquí (y no solo en entrenar_red()) para que CUALQUIER
     * caller que entrene época por época —por ejemplo interface.c,
     * para animar la barra de progreso a razón de 1 época por frame—
     * alimente el mismo historial que consume red_historial_error(). */
    if (historial_push(red, mse_epoca) != 0) {
        fprintf(stderr, "[nn] WARN: no se pudo registrar error de esta época en el historial\n");
    }

    return mse_epoca;
}

double evaluar_red(RedNeuronal *red, Muestra * const *muestras, int n_muestras) {
    if (!red || !muestras || n_muestras <= 0) return 0.0;

    int n_salidas = red->capas[red->num_capas - 1].num_neuronas;
    double suma_mse = 0.0;

    for (int i = 0; i < n_muestras; i++) {
        const Muestra *m = muestras[i];
        forward_propagation(red, m->inputs);

        Capa *capa_salida = &red->capas[red->num_capas - 1];
        double error_cuadrado = 0.0;
        for (int k = 0; k < n_salidas; k++) {
            double error = capa_salida->neuronas[k].salida - (double)m->outputs[k];
            error_cuadrado += error * error;
        }
        suma_mse += error_cuadrado / (double)n_salidas;
    }
    return suma_mse / (double)n_muestras;
}

/* =========================================================
 * entrenar_red()
 * ========================================================= */

void entrenar_red(RedNeuronal *red,
                   Muestra * const *train, int n_train,
                   Muestra * const *val,   int n_val,
                   int epocas,
                   CallbackProgreso callback, void *user_data) {
    if (!red || !train || n_train <= 0 || epocas <= 0) {
        fprintf(stderr, "[nn] ERROR: parámetros inválidos en entrenar_red\n");
        return;
    }

    for (int epoca = 1; epoca <= epocas; epoca++) {
        double error_train = entrenar_una_epoca(red, train, n_train);
        double error_val = (val && n_val > 0) ? evaluar_red(red, val, n_val) : 0.0;

        if (callback) {
            callback(epoca, epocas, error_train, error_val, user_data);
        }
    }
}

const double *red_historial_error(const RedNeuronal *red, int *out_n) {
    if (!red) {
        if (out_n) *out_n = 0;
        return NULL;
    }
    if (out_n) *out_n = red->historial_n;
    return red->historial_error;
}

/* =========================================================
 * PERSISTENCIA DE PESOS
 * Formato propio de texto plano (no estándar), pensado para ser
 * legible y fácil de depurar a simple vista.
 * ========================================================= */

int guardar_pesos(const RedNeuronal *red, const char *filepath) {
    if (!red || !filepath) {
        fprintf(stderr, "[nn] ERROR: punteros nulos en guardar_pesos\n");
        return -1;
    }

    FILE *f = fopen(filepath, "w");
    if (!f) {
        fprintf(stderr, "[nn] ERROR: no se pudo crear '%s'\n", filepath);
        return -1;
    }

    fprintf(f, "# SINA-V — pesos de red neuronal entrenada\n");
    fprintf(f, "# Formato propio del proyecto, NO es un estandar externo.\n");
    fprintf(f, "NUM_ENTRADAS=%d\n", red->num_entradas);
    fprintf(f, "NUM_CAPAS=%d\n", red->num_capas);
    fprintf(f, "TASA_APRENDIZAJE=%.10f\n", red->tasa_aprendizaje);

    for (int c = 0; c < red->num_capas; c++) {
        const Capa *capa = &red->capas[c];
        fprintf(f, "CAPA %d NUM_NEURONAS=%d NUM_ENTRADAS_POR_NEURONA=%d ACTIVACION=%s\n",
                c, capa->num_neuronas, capa->num_entradas_por_neurona,
                texto_activacion(capa->activacion));

        for (int n = 0; n < capa->num_neuronas; n++) {
            const Neurona *neu = &capa->neuronas[n];
            fprintf(f, "NEURONA %d BIAS=%.10f PESOS=", n, neu->bias);
            for (int j = 0; j < neu->num_pesos; j++) {
                fprintf(f, "%.10f%s", neu->pesos[j], (j + 1 < neu->num_pesos) ? "," : "");
            }
            fprintf(f, "\n");
        }
    }

    fclose(f);
    return 0;
}

/* Lee la lista "v1,v2,v3,..." de pesos de una línea ya posicionada
 * justo después de "PESOS=". Retorna 0 en éxito, -1 en error. */
static int leer_lista_pesos(char *str, double *destino, int cantidad) {
    char *rest = str;
    char *tok;
    for (int j = 0; j < cantidad; j++) {
        tok = strtok_r(rest, ",", &rest);
        if (!tok) return -1;
        destino[j] = atof(tok);
    }
    return 0;
}

RedNeuronal *cargar_pesos(const char *filepath) {
    if (!filepath) {
        fprintf(stderr, "[nn] ERROR: filepath nulo en cargar_pesos\n");
        return NULL;
    }

    FILE *f = fopen(filepath, "r");
    if (!f) {
        fprintf(stderr, "[nn] ERROR: no se pudo abrir '%s'\n", filepath);
        return NULL;
    }

    char linea[NN_MAX_LINE];
    int num_entradas = 0, num_capas = 0;
    double tasa_aprendizaje = 0.0;

    /* ---- Primera pasada: leer cabecera y posición de la primera CAPA ---- */
    long pos_primera_capa = -1;
    while (fgets(linea, NN_MAX_LINE, f)) {
        if (linea[0] == '#' || linea[0] == '\n' || linea[0] == '\r') continue;
        if (strncmp(linea, "NUM_ENTRADAS=", 13) == 0) {
            num_entradas = atoi(linea + 13);
        } else if (strncmp(linea, "NUM_CAPAS=", 10) == 0) {
            num_capas = atoi(linea + 10);
        } else if (strncmp(linea, "TASA_APRENDIZAJE=", 17) == 0) {
            tasa_aprendizaje = atof(linea + 17);
        } else if (strncmp(linea, "CAPA ", 5) == 0) {
            pos_primera_capa = ftell(f) - (long)strlen(linea);
            break;
        }
    }

    if (num_entradas <= 0 || num_capas <= 0 || pos_primera_capa < 0) {
        fprintf(stderr, "[nn] ERROR: archivo de pesos '%s' incompleto o corrupto\n", filepath);
        fclose(f);
        return NULL;
    }

    /* ---- Reservar arreglos temporales para neuronas_por_capa / activaciones ---- */
    int *neuronas_por_capa = (int *)malloc((size_t)num_capas * sizeof(int));
    TipoActivacion *activaciones = (TipoActivacion *)malloc((size_t)num_capas * sizeof(TipoActivacion));
    if (!neuronas_por_capa || !activaciones) {
        fprintf(stderr, "[nn] ERROR: malloc falló leyendo cabecera de '%s'\n", filepath);
        free(neuronas_por_capa);
        free(activaciones);
        fclose(f);
        return NULL;
    }

    /* ---- Pasada previa: solo para conocer neuronas_por_capa/activaciones
     *      de TODAS las capas antes de poder llamar inicializar_red() ---- */
    fseek(f, pos_primera_capa, SEEK_SET);
    int capas_leidas = 0;
    while (capas_leidas < num_capas && fgets(linea, NN_MAX_LINE, f)) {
        if (strncmp(linea, "CAPA ", 5) == 0) {
            int idx_capa, n_neur, n_ent;
            char act_txt[32];
            int leidos = sscanf(linea, "CAPA %d NUM_NEURONAS=%d NUM_ENTRADAS_POR_NEURONA=%d ACTIVACION=%31s",
                                 &idx_capa, &n_neur, &n_ent, act_txt);
            if (leidos != 4 || idx_capa < 0 || idx_capa >= num_capas) {
                fprintf(stderr, "[nn] ERROR: línea CAPA mal formada en '%s'\n", filepath);
                free(neuronas_por_capa);
                free(activaciones);
                fclose(f);
                return NULL;
            }
            neuronas_por_capa[idx_capa] = n_neur;
            activaciones[idx_capa] = activacion_desde_texto(act_txt);
            capas_leidas++;
        }
    }

    if (capas_leidas != num_capas) {
        fprintf(stderr, "[nn] ERROR: '%s' declara NUM_CAPAS=%d pero define %d\n",
                filepath, num_capas, capas_leidas);
        free(neuronas_por_capa);
        free(activaciones);
        fclose(f);
        return NULL;
    }

    RedNeuronal *red = inicializar_red(num_entradas, num_capas, neuronas_por_capa,
                                        activaciones, tasa_aprendizaje, 1u);
    free(neuronas_por_capa);
    free(activaciones);
    if (!red) {
        fprintf(stderr, "[nn] ERROR: no se pudo inicializar red al cargar '%s'\n", filepath);
        fclose(f);
        return NULL;
    }

    /* ---- Pasada final: releer pesos reales de cada NEURONA ---- */
    fseek(f, pos_primera_capa, SEEK_SET);
    int capa_actual = -1;
    int neurona_esperada = 0;

    while (fgets(linea, NN_MAX_LINE, f)) {
        if (linea[0] == '#' || linea[0] == '\n' || linea[0] == '\r') continue;

        if (strncmp(linea, "CAPA ", 5) == 0) {
            int idx_capa, n_neur, n_ent;
            char act_txt[32];
            sscanf(linea, "CAPA %d NUM_NEURONAS=%d NUM_ENTRADAS_POR_NEURONA=%d ACTIVACION=%31s",
                   &idx_capa, &n_neur, &n_ent, act_txt);
            capa_actual = idx_capa;
            neurona_esperada = 0;
            continue;
        }

        if (strncmp(linea, "NEURONA ", 8) == 0) {
            int idx_neurona;
            char *p_bias = strstr(linea, "BIAS=");
            char *p_pesos = strstr(linea, "PESOS=");
            if (!p_bias || !p_pesos || capa_actual < 0) {
                fprintf(stderr, "[nn] ERROR: línea NEURONA mal formada en '%s'\n", filepath);
                liberar_red(red);
                fclose(f);
                return NULL;
            }
            sscanf(linea, "NEURONA %d", &idx_neurona);
            double bias = atof(p_bias + 5);

            if (idx_neurona != neurona_esperada) {
                fprintf(stderr, "[nn] ERROR: orden de neuronas inconsistente en '%s'\n", filepath);
                liberar_red(red);
                fclose(f);
                return NULL;
            }

            Capa *capa = &red->capas[capa_actual];
            Neurona *neu = &capa->neuronas[idx_neurona];
            neu->bias = bias;

            char buf_pesos[NN_MAX_LINE];
            strncpy(buf_pesos, p_pesos + 6, NN_MAX_LINE - 1);
            buf_pesos[NN_MAX_LINE - 1] = '\0';
            size_t len = strlen(buf_pesos);
            while (len > 0 && (buf_pesos[len-1] == '\n' || buf_pesos[len-1] == '\r'))
                buf_pesos[--len] = '\0';

            if (leer_lista_pesos(buf_pesos, neu->pesos, neu->num_pesos) != 0) {
                fprintf(stderr, "[nn] ERROR: pesos incompletos para capa %d neurona %d en '%s'\n",
                        capa_actual, idx_neurona, filepath);
                liberar_red(red);
                fclose(f);
                return NULL;
            }

            neurona_esperada++;
        }
    }

    fclose(f);
    return red;
}

/* =========================================================
 * DIAGNÓSTICO
 * ========================================================= */

void red_imprimir_resumen(const RedNeuronal *red) {
    if (!red) return;
    printf("=== RedNeuronal ===\n");
    printf("  Entradas         : %d\n", red->num_entradas);
    printf("  Capas            : %d\n", red->num_capas);
    for (int c = 0; c < red->num_capas; c++) {
        const Capa *capa = &red->capas[c];
        printf("    Capa %d: %d neuronas, %d entradas/neurona, activacion=%s\n",
               c, capa->num_neuronas, capa->num_entradas_por_neurona,
               texto_activacion(capa->activacion));
    }
    printf("  Tasa aprendizaje : %.4f\n", red->tasa_aprendizaje);
    printf("  Epocas registradas en historial: %d\n", red->historial_n);
    printf("\n");
}
