/*
 * SINA-V — neural_network.h
 * Núcleo de red neuronal multicapa (feedforward + backpropagation)
 * implementado desde cero en C puro, sin librerías de IA externas.
 *
 * Responsabilidades:
 *   - Definir las estructuras Neurona, Capa y RedNeuronal
 *   - Inicializar una red con topología arbitraria (en SINA-V: 7 -> 5 -> 3)
 *   - Forward propagation (cálculo de salida)
 *   - Backpropagation (ajuste de pesos por descenso de gradiente)
 *   - Entrenamiento por épocas sobre un DatasetSplit (ver dataset.h)
 *   - Evaluación y predicción
 *   - Persistencia de pesos entrenados (guardar/cargar)
 *
 * Convenciones:
 *   - Todas las funciones que pueden fallar y no retornan puntero,
 *     retornan int: 0 = éxito, -1 = error (mensaje en stderr).
 *   - Las funciones que retornan puntero (RedNeuronal *) retornan
 *     NULL en caso de error.
 *   - El caller es responsable de llamar liberar_red() sobre cualquier
 *     RedNeuronal que haya creado con inicializar_red() o cargar_pesos().
 *   - Esta capa NO imprime en pantalla ni depende de raylib. Toda la
 *     presentación visual vive en interface.c (separación de
 *     responsabilidades: núcleo matemático vs. interfaz).
 */

#ifndef NEURAL_NETWORK_H
#define NEURAL_NETWORK_H

#include "dataset.h"  /* DS_NUM_INPUTS, DS_NUM_OUTPUTS, Muestra, DatasetSplit */

/* =========================================================
 * TOPOLOGÍA FIJA DEL PROYECTO SINA-V
 * 3 redes independientes (maíz / arroz / sorgo), cada una 7 -> 5 -> 3
 * ========================================================= */

#define NN_NUM_ENTRADAS  DS_NUM_INPUTS    /* 7 */
#define NN_NUM_OCULTAS   5
#define NN_NUM_SALIDAS   DS_NUM_OUTPUTS   /* 3 */
#define NN_NUM_CAPAS     2                /* capa oculta + capa de salida */

/* Longitud máxima de una línea en archivos de pesos guardados */
#define NN_MAX_LINE      256

/* =========================================================
 * FUNCIONES DE ACTIVACIÓN SOPORTADAS
 * ========================================================= */

typedef enum {
    ACT_SIGMOID = 0,  /* 1 / (1 + e^-x) -> salida en (0,1). Default del proyecto. */
    ACT_RELU    = 1,  /* max(0, x). Extensión opcional sugerida en el enunciado.  */
    ACT_LINEAL  = 2   /* f(x) = x. Útil para depurar gradientes.                  */
} TipoActivacion;

/* =========================================================
 * STRUCT: Neurona
 * Una neurona es solo un conjunto de pesos, un bias y una salida.
 * ========================================================= */

typedef struct {
    double *pesos;       /* arreglo dinámico, 1 peso por entrada de la capa anterior */
    int     num_pesos;    /* cantidad de pesos == num. de entradas de esta neurona    */
    double  bias;         /* sesgo de la neurona                                      */

    double  neta;         /* suma ponderada + bias, ANTES de la activación (cache)    */
    double  salida;        /* activación(neta) — última salida calculada              */
    double  delta;         /* gradiente local usado durante backpropagation           */
} Neurona;

/* =========================================================
 * STRUCT: Capa
 * Una capa es simplemente un arreglo de neuronas.
 * ========================================================= */

typedef struct {
    Neurona *neuronas;             /* arreglo dinámico de neuronas de esta capa     */
    int      num_neuronas;          /* cantidad de neuronas en la capa              */
    int      num_entradas_por_neurona; /* tamaño de la capa anterior (o de entrada) */
    TipoActivacion activacion;      /* función de activación de TODA la capa        */
} Capa;

/* =========================================================
 * STRUCT: RedNeuronal
 * Una red es un arreglo de capas + su tasa de aprendizaje.
 * ========================================================= */

typedef struct {
    Capa  *capas;             /* arreglo dinámico de capas (oculta(s) + salida)      */
    int    num_capas;          /* cantidad de capas (NO cuenta la entrada)            */
    int    num_entradas;        /* tamaño del vector de entrada de la red             */
    double tasa_aprendizaje;     /* eta, usado en el ajuste de pesos                   */

    /* Cache de la última entrada usada en forward_propagation().
     * backpropagation() la necesita para calcular el gradiente de la
     * primera capa oculta (que no tiene "capa anterior" con .salida). */
    double *ultima_entrada;

    /* Historial de error por época, usado para graficar (barra ASCII /
     * gráfico en raylib). Crece dinámicamente con realloc. */
    double *historial_error;
    int     historial_n;
    int     historial_cap;
} RedNeuronal;

/* =========================================================
 * CALLBACK DE PROGRESO
 * Permite que interface.c dibuje la barra de progreso / gráfico ASCII
 * sin que neural_network.c dependa de printf, raylib ni de ningún
 * detalle de presentación. Se invoca una vez por época.
 * ========================================================= */

typedef void (*CallbackProgreso)(int epoca_actual, int epocas_totales,
                                  double error_train, double error_val,
                                  void *user_data);

/* =========================================================
 * API PÚBLICA — CICLO DE VIDA
 * ========================================================= */

/*
 * inicializar_red()
 * Crea y aloca una RedNeuronal con la topología indicada.
 * Parámetros:
 *   num_entradas      — tamaño del vector de entrada (en SINA-V: 7)
 *   num_capas         — cantidad de capas con neuronas, sin contar la
 *                        entrada (en SINA-V: 2 -> {oculta, salida})
 *   neuronas_por_capa — arreglo de tamaño num_capas con la cantidad de
 *                        neuronas de cada capa (en SINA-V: {5, 3})
 *   activaciones      — arreglo de tamaño num_capas con la activación
 *                        de cada capa (en SINA-V: {ACT_SIGMOID, ACT_SIGMOID})
 *   tasa_aprendizaje  — eta (ej. 0.05)
 *   seed              — semilla para inicialización aleatoria de pesos
 * Retorna: puntero a la red alocada, o NULL en error.
 */
RedNeuronal *inicializar_red(int num_entradas, int num_capas,
                              const int *neuronas_por_capa,
                              const TipoActivacion *activaciones,
                              double tasa_aprendizaje,
                              unsigned int seed);

/*
 * liberar_red()
 * Libera toda la memoria dinámica de la red (capas, neuronas, pesos,
 * historial de error, cache de última entrada).
 */
void liberar_red(RedNeuronal *red);

/* =========================================================
 * API PÚBLICA — PROPAGACIÓN
 * ========================================================= */

/*
 * forward_propagation()
 * Calcula la salida de la red para un vector de entrada ya normalizado
 * (ver dataset_normalize_muestra()). Guarda resultados intermedios
 * (neta, salida) en cada Neurona para que backpropagation() los use.
 * Parámetros:
 *   red      — red ya inicializada
 *   entradas — arreglo de tamaño red->num_entradas, valores en [0,1]
 */
void forward_propagation(RedNeuronal *red, const float *entradas);

/*
 * backpropagation()
 * Calcula el error de cada neurona (delta) propagando desde la capa de
 * salida hacia atrás, y actualiza pesos y bias por descenso de
 * gradiente. DEBE llamarse inmediatamente después de
 * forward_propagation() con la MISMA muestra.
 * Parámetros:
 *   red               — red ya inicializada y propagada hacia adelante
 *   salidas_esperadas — arreglo de tamaño NN_NUM_SALIDAS (targets en [0,1])
 * Retorna: el error cuadrático medio (MSE) de esta muestra, sobre las
 *          NN_NUM_SALIDAS salidas. Útil para acumular el error de época.
 */
double backpropagation(RedNeuronal *red, const float *salidas_esperadas);

/*
 * predecir()
 * Azúcar sintáctico de solo-lectura: hace forward_propagation() y copia
 * la salida de la última capa a salidas_out, sin tocar pesos.
 * Parámetros:
 *   entradas_norm — entradas YA normalizadas a [0,1]
 *   salidas_out   — arreglo de tamaño NN_NUM_SALIDAS donde se escribe
 *                   el resultado (indice_estres, demanda_hidrica, anomalia)
 */
void predecir(RedNeuronal *red, const float *entradas_norm, float *salidas_out);

/* =========================================================
 * API PÚBLICA — ENTRENAMIENTO Y EVALUACIÓN
 * ========================================================= */

/*
 * entrenar_una_epoca()
 * Recorre TODAS las muestras de train (en el orden dado, ya barajado
 * por dataset_split()) haciendo forward + backward por cada una
 * (descenso de gradiente estocástico, 1 muestra a la vez).
 * Además registra el MSE resultante en el historial interno de la red
 * (ver red_historial_error()), por lo que puede llamarse directamente
 * una vez por frame desde interface.c para animar el entrenamiento
 * época por época, sin perder el historial para el gráfico de error.
 * Retorna: MSE promedio de la época sobre el set de entrenamiento.
 */
double entrenar_una_epoca(RedNeuronal *red, Muestra * const *muestras, int n_muestras);

/*
 * evaluar_red()
 * Recorre un conjunto (val o test) SOLO con forward_propagation(),
 * sin actualizar pesos. Útil para detectar sobreajuste.
 * Retorna: MSE promedio sobre el conjunto.
 */
double evaluar_red(RedNeuronal *red, Muestra * const *muestras, int n_muestras);

/*
 * entrenar_red()
 * Entrena la red durante 'epocas' épocas completas, registrando el
 * error de train y de validación en el historial interno, e invocando
 * 'callback' (si no es NULL) al final de cada época para que la capa
 * de presentación (interface.c) actualice la barra de progreso y el
 * gráfico de error en tiempo real.
 * Parámetros:
 *   train, n_train — muestras de entrenamiento (de DatasetSplit)
 *   val, n_val      — muestras de validación (puede ser NULL/0)
 *   epocas          — cantidad de épocas a entrenar
 *   callback        — función opcional invocada tras cada época (o NULL)
 *   user_data       — puntero de usuario reenviado tal cual al callback
 */
void entrenar_red(RedNeuronal *red,
                   Muestra * const *train, int n_train,
                   Muestra * const *val,   int n_val,
                   int epocas,
                   CallbackProgreso callback, void *user_data);

/*
 * red_historial_error()
 * Devuelve un puntero de solo-lectura al historial de error de
 * entrenamiento acumulado (una entrada por época entrenada hasta
 * ahora), y escribe en *out_n la cantidad de entradas disponibles.
 * Usado por interface.c para dibujar el gráfico de error.
 */
const double *red_historial_error(const RedNeuronal *red, int *out_n);

/* =========================================================
 * API PÚBLICA — PERSISTENCIA DE PESOS
 * ========================================================= */

/*
 * guardar_pesos()
 * Escribe la topología, pesos y bias de la red en un archivo de texto
 * plano, propio del proyecto (no es un formato estándar). Permite
 * retomar una red entrenada sin reentrenar desde cero.
 * Retorna: 0 en éxito, -1 en error.
 */
int guardar_pesos(const RedNeuronal *red, const char *filepath);

/*
 * cargar_pesos()
 * Crea una RedNeuronal nueva leyendo topología y pesos desde un
 * archivo generado por guardar_pesos().
 * Retorna: puntero a la red cargada, o NULL en error.
 */
RedNeuronal *cargar_pesos(const char *filepath);

/* =========================================================
 * API PÚBLICA — DIAGNÓSTICO
 * ========================================================= */

/*
 * red_imprimir_resumen()
 * Imprime en stdout la topología de la red (capas, neuronas,
 * activaciones, tasa de aprendizaje). Útil para depuración rápida
 * por consola; interface.c tiene su propia presentación gráfica.
 */
void red_imprimir_resumen(const RedNeuronal *red);

#endif /* NEURAL_NETWORK_H */
