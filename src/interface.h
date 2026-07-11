/*
 * SINA-V — interface.h
 * Interfaz gráfica en raylib: menú principal, pantallas de carga,
 * entrenamiento (con barra de progreso y gráfico de error en vivo),
 * predicción y generación de reportes.
 *
 * Responsabilidades:
 *   - Mantener el estado de las 3 redes independientes (maíz/arroz/sorgo)
 *   - Disparar carga de dataset, entrenamiento y predicción a partir de
 *     la interacción del usuario (clicks / teclado)
 *   - Dibujar cada pantalla con primitivas de raylib
 *   - Aplicar el motor de decisión agronómico sobre las 3 salidas de
 *     la red para producir una recomendación final
 *
 * Esta capa SÍ depende de raylib. dataset.h y neural_network.h NO
 * dependen de esta capa (separación núcleo matemático / presentación).
 */

#ifndef INTERFACE_H
#define INTERFACE_H

#include "dataset.h"
#include "neural_network.h"

#include <stdbool.h>

/* =========================================================
 * RUTAS DEL PROYECTO
 * Se asume que el ejecutable corre desde la raíz de SINA-V/
 * (junto a las carpetas data/, reports/, docs/), tal como indica
 * el esquema de carpetas del enunciado.
 * ========================================================= */

#define SINA_RUTA_CONFIG         "data/config.txt"
#define SINA_RUTA_DATASET_MAIZ   "data/dataset_maiz.csv"
#define SINA_RUTA_DATASET_ARROZ  "data/dataset_arroz.csv"
#define SINA_RUTA_DATASET_SORGO  "data/dataset_sorgo.csv"
#define SINA_RUTA_REPORTES_DIR   "reports/"

#define SINA_NUM_CULTIVOS 3
#define SINA_IDX_MAIZ  0
#define SINA_IDX_ARROZ 1
#define SINA_IDX_SORGO 2

/* Tamaño de ventana, compartido entre main.c (InitWindow) e
 * interface.c (cálculo de layout de cada pantalla). */
#define SINA_ANCHO_VENTANA 1000
#define SINA_ALTO_VENTANA  820

/* =========================================================
 * PANTALLAS DE LA APLICACIÓN
 * ========================================================= */

typedef enum {
    PANTALLA_MENU,
    PANTALLA_CONFIG,
    PANTALLA_DATASET,
    PANTALLA_ENTRENAMIENTO,
    PANTALLA_GRAFICO_ERROR,
    PANTALLA_PREDICCION,
    PANTALLA_REPORTE
} PantallaSina;

/* =========================================================
 * CONFIGURACIÓN DE ENTRENAMIENTO (data/config.txt)
 * La topología de red (7 -> 5 -> 3) es fija para SINA-V y NO se lee
 * de config.txt; solo los hiperparámetros de entrenamiento.
 * ========================================================= */

typedef struct {
    double tasa_aprendizaje;
    int    epocas;
    bool   cargada_desde_archivo; /* false = se están usando defaults */
} ConfigEntrenamiento;

/*
 * config_cargar()
 * Lee tasa_aprendizaje y épocas desde un archivo "clave=valor".
 * Si el archivo no existe o falta alguna clave, usa defaults
 * razonables (0.30 y 500) y lo deja indicado en el struct.
 * Siempre deja *cfg en un estado utilizable (nunca falla "duro").
 */
void config_cargar(const char *filepath, ConfigEntrenamiento *cfg);

/* =========================================================
 * ESTADO POR CULTIVO
 * Cada cultivo tiene su propio Dataset, su propio split y su propia
 * RedNeuronal — son 3 redes completamente independientes.
 * ========================================================= */

typedef struct {
    const char *nombre;       /* "maiz" / "arroz" / "sorgo"        */
    const char *ruta_csv;     /* ruta al CSV correspondiente        */

    Dataset       ds;
    bool          ds_cargado;
    DatasetSplit  split;
    bool          split_listo;

    RedNeuronal  *red;
    bool          red_lista;
    bool          entrenando;
    int           epoca_actual;
    int           epocas_totales;
    double        ultimo_mse_train;
    double        ultimo_mse_val;
    double        ultimo_mse_test;
    bool          evaluado_en_test;

    /* ---- Métricas en vivo (se recalculan sobre validación cada
     * cierto número de épocas durante el entrenamiento) ---- */
    float         exactitud_anom_val;   /* % acierto anomalía (0..1)      */
    float         exactitud_dec_val;    /* % acierto decisión (0..1)      */
    bool          metricas_listas;      /* ya se calcularon al menos 1 vez */

    /* ---- Entrenamiento acelerado (varias épocas por frame) ---- */
    int           epocas_por_frame;     /* 1 = normal; >1 = acelerado      */

    /* ---- Early stopping ---- */
    bool          early_stopping_on;    /* activado por el usuario          */
    double        mejor_mse_val;        /* mejor MSE de validación visto    */
    int           epocas_sin_mejora;    /* contador de paciencia            */
    int           paciencia;            /* épocas sin mejora antes de parar */
    bool          detenido_temprano;    /* se paró por early stopping       */
    int           epoca_mejor;          /* época del mejor MSE de val       */

    /* Historial de error de VALIDACIÓN paralelo al historial de TRAIN
     * que ya guarda la RedNeuronal internamente (red_historial_error).
     * Se necesita por separado porque evaluar en validación es una
     * decisión de la capa de presentación, no del núcleo matemático. */
    double *historial_val;
    int     historial_val_n;
    int     historial_val_cap;
} CultivoApp;

/* =========================================================
 * RESULTADO DE UNA PREDICCIÓN + DECISIÓN AGRONÓMICA
 * ========================================================= */

typedef struct {
    float  salidas[NN_NUM_SALIDAS]; /* indice_estres, demanda_hidrica, prob_anomalia */
    char   accion[32];               /* "regar y plantar" | "plantar y esperar" |
                                         "no apto" | "intervencion humana"          */
    char   motivo[160];               /* explica qué regla agronómica se aplicó      */

    /* --- Confianza y gestión de riesgo (mejoras estructurales) --- */
    float  aptitud;      /* 0..1: qué tan apto para sembrar (1 = ideal)             */
    float  confianza;    /* 0..1: qué tan lejos está la decisión de los umbrales;
                            baja = caso fronterizo. Distinta de 'aptitud'.          */
    bool   abstiene;     /* true si la confianza es tan baja que conviene NO decidir
                            automáticamente y pedir revisión humana                 */
} DecisionSina;

/*
 * sina_decidir_accion()
 * Motor de decisión final: cruza las 3 salidas de la red con umbrales
 * agronómicos y devuelve una de las 4 acciones del proyecto.
 *
 * IMPORTANTE: los umbrales (SINA_UMBRAL_*, ver interface.c) son
 * valores de ejemplo razonables para un proyecto académico, NO una
 * calibración validada con datos de campo. Deben revisarse junto al
 * docente/equipo contra las fuentes agronómicas citadas en
 * data/README_DATASET.md antes de usarse fuera del aula.
 */
DecisionSina sina_decidir_accion(float indice_estres, float demanda_hidrica, float prob_anomalia);

/* =========================================================
 * ESTADO GLOBAL DE LA APLICACIÓN
 * ========================================================= */

typedef struct {
    PantallaSina pantalla;

    CultivoApp cultivos[SINA_NUM_CULTIVOS];
    int        cultivo_sel; /* índice del cultivo activo en pantalla */

    ConfigEntrenamiento cfg;

    /* ---- Pantalla de predicción ---- */
    char  campos_texto[DS_NUM_INPUTS][32]; /* buffers editables de las 7 entradas */
    int   campo_activo;                     /* índice del campo con foco, -1 = ninguno */
    bool  prediccion_hecha;
    DecisionSina ultima_decision;
    int   cultivo_prediccion; /* cultivo usado en la última predicción */

    /* ---- Modo imagen (calcula tono_color y textura desde una imagen) ----
     * El usuario arrastra una imagen a la ventana; SINA-V calcula el tono
     * de color promedio (canal verde) y un índice de textura (uniformidad)
     * y rellena esos 2 campos. Las otras 5 entradas se ponen a mano
     * (vendrían de sensores en un despliegue real). */
    bool    img_cargada;         /* hay una imagen procesada                    */
    void   *img_textura;         /* Texture2D* (miniatura) — opaco en el header  */
    float   img_tono;            /* tono de color detectado (0..255)            */
    float   img_textura_idx;     /* índice de textura estimado (0..1)           */
    char    img_nombre[64];      /* nombre de archivo mostrado                  */

    /* ---- Mensaje de estado / notificación transitoria ---- */
    char   mensaje[256];
    double mensaje_segundos_restantes;
    bool   mensaje_es_error;
} EstadoApp;

/* =========================================================
 * API PÚBLICA DE LA INTERFAZ
 * ========================================================= */

/*
 * interface_inicializar()
 * Pone en cero/valores por defecto el EstadoApp, asigna nombres y
 * rutas de CSV a cada cultivo, e intenta cargar data/config.txt.
 * NO carga datasets ni crea redes todavía (eso ocurre por interacción
 * del usuario en PANTALLA_DATASET, como pide el menú del proyecto).
 */
void interface_inicializar(EstadoApp *app);

/*
 * interface_actualizar_y_dibujar()
 * Se llama UNA VEZ POR FRAME desde main.c, entre BeginDrawing() y
 * EndDrawing(). Procesa entrada (mouse/teclado) y dibuja la pantalla
 * actual. Si hay un entrenamiento en curso, avanza exactamente UNA
 * época por frame (ver entrenar_una_epoca() en neural_network.h),
 * lo que produce una barra de progreso animada en tiempo real sin
 * bloquear la ventana.
 */
void interface_actualizar_y_dibujar(EstadoApp *app);

/*
 * interface_liberar()
 * Libera toda la memoria dinámica de las 3 redes/datasets/splits y
 * de los historiales de validación. Llamar antes de CloseWindow().
 */
void interface_liberar(EstadoApp *app);

#endif /* INTERFACE_H */
