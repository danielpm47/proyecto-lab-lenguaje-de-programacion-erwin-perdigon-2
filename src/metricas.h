/*
 * SINA-V — metricas.h
 * Métricas de evaluación de la red sobre un conjunto de muestras:
 *   - Exactitud de la salida binaria 'anomalia' (0/1).
 *   - Exactitud de la DECISIÓN final (las 4 acciones del motor).
 *   - Matriz de confusión de las 4 acciones (predicho vs esperado).
 *
 * Diseño (separación de responsabilidades):
 *   Este módulo NO conoce el motor de decisión concreto ni raylib.
 *   La función de decisión se inyecta como callback (FnDecision), de
 *   modo que 'metricas' depende solo de dataset.h / neural_network.h
 *   y puede probarse por consola. interface.c le pasa su
 *   sina_decidir_accion() envuelta en una FnDecision.
 *
 * Nota de rigor: la exactitud se mide contra etiquetas generadas por
 * REGLA (ver data/README_DATASET.md, sección 6). Mide qué tan bien la
 * red reproduce esas reglas, NO acierto en campo real.
 */

#ifndef METRICAS_H
#define METRICAS_H

#include "dataset.h"
#include "neural_network.h"

/* Umbral para binarizar la salida 'anomalia' de la red (probabilidad
 * -> 0/1). Coincide con SINA_UMBRAL_ANOMALIA del motor de decisión. */
#define MET_UMBRAL_ANOMALIA 0.50f

/* Cantidad de acciones posibles del motor de decisión. */
#define MET_NUM_ACCIONES 4

/* Índices canónicos de las 4 acciones (orden fijo para la matriz).
 * DEBE coincidir con metricas_accion_indice() en metricas.c. */
#define ACC_REGAR_PLANTAR    0  /* "regar y plantar"     */
#define ACC_PLANTAR_ESPERAR  1  /* "plantar y esperar"   */
#define ACC_NO_APTO          2  /* "no apto"             */
#define ACC_INTERV_HUMANA    3  /* "intervencion humana" */

/*
 * FnDecision
 * Firma del motor de decisión inyectado. Recibe las 3 salidas
 * (indice_estres, demanda_hidrica, prob_anomalia) y escribe en
 * accion_out (buffer de al menos 32 bytes) el nombre de la acción.
 */
typedef void (*FnDecision)(float indice_estres, float demanda_hidrica,
                           float prob_anomalia, char *accion_out,
                           int accion_out_size);

/* =========================================================
 * RESULTADO DE MÉTRICAS
 * ========================================================= */

typedef struct {
    int   n;                     /* muestras evaluadas                       */

    /* --- Anomalía binaria --- */
    int   anom_correctas;        /* aciertos en anomalia (0/1)               */
    float anom_exactitud;        /* anom_correctas / n  (0..1)               */

    /* --- Decisión final (4 acciones) --- */
    int   dec_correctas;         /* aciertos en la acción final              */
    float dec_exactitud;         /* dec_correctas / n   (0..1)               */

    /* Matriz de confusión de acciones: [esperado][predicho].
     * Filas = acción según las salidas ESPERADas del dataset,
     * Columnas = acción según las salidas PREDICHAS por la red. */
    int   confusion[MET_NUM_ACCIONES][MET_NUM_ACCIONES];
} Metricas;

/* =========================================================
 * API
 * ========================================================= */

/*
 * metricas_accion_indice()
 * Traduce el nombre de una acción a su índice canónico ACC_*.
 * Devuelve -1 si el nombre no coincide con ninguna acción conocida.
 */
int metricas_accion_indice(const char *accion);

/*
 * metricas_evaluar()
 * Recorre 'muestras' (n punteros), corre la red en cada una y calcula
 * todas las métricas. 'decidir' es el motor de decisión inyectado; si
 * es NULL, solo se calcula la exactitud de anomalía (las de decisión
 * quedan en 0 y la matriz en ceros).
 *
 * No modifica la red (solo forward). Devuelve la estructura por valor.
 */
Metricas metricas_evaluar(RedNeuronal *red,
                          Muestra * const *muestras, int n,
                          FnDecision decidir);

/*
 * metricas_nombre_accion()
 * Nombre corto legible de una acción por su índice ACC_* (para
 * imprimir cabeceras de la matriz). Devuelve "?" si el índice es
 * inválido.
 */
const char *metricas_nombre_accion(int idx);

#endif /* METRICAS_H */
