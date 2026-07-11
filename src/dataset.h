/*
 * SINA-V — dataset.h
 * Módulo de carga, normalización y partición del dataset
 *
 * Responsabilidades:
 *   - Leer los CSV generados por generate_dataset.c
 *   - Normalizar las 7 entradas a [0, 1]
 *   - Dividir en train / val / test (70 / 15 / 15)
 *     con estratificación por categoría (A / B / C / D)
 *   - Liberar toda la memoria dinámica asociada
 *
 * Convenciones:
 *   - Todas las funciones que pueden fallar retornan int:
 *       0 = éxito, -1 = error (con mensaje en stderr)
 *   - El caller es responsable de llamar dataset_free()
 *     sobre cualquier Dataset que haya inicializado.
 */

#ifndef DATASET_H
#define DATASET_H

/* =========================================================
 * CONSTANTES
 * ========================================================= */

#define DS_NUM_INPUTS   7   /* entradas por muestra */
#define DS_NUM_OUTPUTS  3   /* salidas por muestra  */
#define DS_MAX_LINE   512   /* longitud máxima de línea CSV */
#define DS_MAX_NOTES  128   /* longitud máxima del campo notas */

/* Índices de entrada — usar siempre estas constantes,
 * nunca números mágicos en el resto del código */
#define IN_HUMEDAD      0
#define IN_TEMPERATURA  1
#define IN_PH           2
#define IN_HORA_DIA     3
#define IN_TONO_COLOR   4
#define IN_TEXTURA      5
#define IN_ENCHARCAM    6

/* Índices de salida */
#define OUT_ESTRES      0
#define OUT_DEMANDA     1
#define OUT_ANOMALIA    2

/* Categorías de muestra */
#define CAT_A  'A'
#define CAT_B  'B'
#define CAT_C  'C'
#define CAT_D  'D'
#define CAT_UNKNOWN '?'

/* =========================================================
 * CONSTANTES DE NORMALIZACIÓN
 * Fuente: normalizacion.csv / consenso FAO-IRRI-INIA
 * fórmula: norm = (crudo - MIN) / (MAX - MIN)
 * ========================================================= */

static const float NORM_MIN[DS_NUM_INPUTS] = {
     0.0f,   /* humedad_suelo       */
    10.0f,   /* temperatura         */
     3.5f,   /* pH                  */
     0.0f,   /* hora_dia            */
     0.0f,   /* tono_color_promedio */
     0.0f,   /* textura             */
     0.0f    /* encharcamiento_pct  */
};

static const float NORM_MAX[DS_NUM_INPUTS] = {
   100.0f,  /* humedad_suelo       */
    45.0f,  /* temperatura         */
     9.5f,  /* pH                  */
    23.99f, /* hora_dia            */
   255.0f,  /* tono_color_promedio */
     1.0f,  /* textura             */
   100.0f   /* encharcamiento_pct  */
};

/* =========================================================
 * STRUCT: Muestra individual
 * ========================================================= */

typedef struct {
    int   id;
    char  cultivo[16];

    /* Valores crudos (tal como vienen del CSV) */
    float inputs_raw[DS_NUM_INPUTS];

    /* Valores normalizados a [0,1] — estos entran a la red */
    float inputs[DS_NUM_INPUTS];

    /* Salidas esperadas (ya están en [0,1] en el CSV) */
    float outputs[DS_NUM_OUTPUTS];

    /* Metadatos */
    char  origen[16];   /* "sintetico" / "documental" / "campo_real" */
    char  categoria;    /* 'A' 'B' 'C' 'D' extraído de notas */
    char  notas[DS_MAX_NOTES];
} Muestra;

/* =========================================================
 * STRUCT: Dataset completo (un cultivo)
 * ========================================================= */

typedef struct {
    Muestra *muestras;   /* arreglo dinámico de todas las muestras */
    int      n;          /* cantidad total de muestras             */
    char     cultivo[16];

    /* Conteos por categoría (para diagnóstico y estratificación) */
    int n_cat[4];  /* [0]=A [1]=B [2]=C [3]=D */
} Dataset;

/* =========================================================
 * STRUCT: Partición train / val / test
 * ========================================================= */

typedef struct {
    /* Punteros a muestras del Dataset original (NO copias).
     * El Dataset padre debe permanecer vivo mientras se use Split. */
    Muestra **train;
    Muestra **val;
    Muestra **test;

    int n_train;
    int n_val;
    int n_test;
} DatasetSplit;

/* =========================================================
 * API PÚBLICA
 * ========================================================= */

/*
 * dataset_load()
 * Lee un CSV de SINA-V, normaliza las entradas, detecta categorías.
 * Parámetros:
 *   filepath  — ruta al archivo CSV (ej: "data/dataset_maiz.csv")
 *   ds        — puntero a Dataset a inicializar (debe estar pre-declarado)
 * Retorna: 0 en éxito, -1 en error.
 */
int dataset_load(const char *filepath, Dataset *ds);

/*
 * dataset_split()
 * Divide un Dataset en train/val/test con estratificación por categoría.
 * Parámetros:
 *   ds         — dataset fuente (ya cargado)
 *   split      — puntero a DatasetSplit a inicializar
 *   ratio_train — fracción para entrenamiento (ej: 0.70f)
 *   ratio_val   — fracción para validación   (ej: 0.15f)
 *   seed        — semilla para el shuffle (usar 42 para reproducibilidad)
 * Nota: ratio_test = 1 - ratio_train - ratio_val (implícito)
 * Retorna: 0 en éxito, -1 en error.
 */
int dataset_split(const Dataset *ds, DatasetSplit *split,
                  float ratio_train, float ratio_val,
                  unsigned int seed);

/*
 * dataset_normalize()
 * Aplica normalización [0,1] sobre inputs_raw → inputs de una muestra.
 * Útil para normalizar muestras individuales en tiempo de inferencia.
 */
void dataset_normalize_muestra(Muestra *m);

/*
 * dataset_print_info()
 * Imprime en stdout un resumen del dataset (conteos, rangos).
 */
void dataset_print_info(const Dataset *ds);

/*
 * dataset_print_split_info()
 * Imprime distribución del split.
 */
void dataset_print_split_info(const DatasetSplit *sp);

/*
 * dataset_free()
 * Libera toda la memoria dinámica del Dataset.
 * Siempre llamar antes de salir si dataset_load() tuvo éxito.
 */
void dataset_free(Dataset *ds);

/*
 * dataset_split_free()
 * Libera los arreglos de punteros del split (NO las muestras en sí).
 */
void dataset_split_free(DatasetSplit *sp);

#endif /* DATASET_H */
