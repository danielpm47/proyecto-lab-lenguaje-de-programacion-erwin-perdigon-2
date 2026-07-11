/*
 * SINA-V — metricas.c
 * Implementación de métricas de evaluación (ver metricas.h).
 */

#define _POSIX_C_SOURCE 200809L

#include "metricas.h"

#include <string.h>

/* Nombres canónicos de las 4 acciones, en el orden de los índices ACC_*.
 * DEBEN coincidir EXACTAMENTE con las cadenas que produce el motor de
 * decisión (sina_decidir_accion en interface.c). */
static const char *ACCIONES[MET_NUM_ACCIONES] = {
    "regar y plantar",     /* ACC_REGAR_PLANTAR   */
    "plantar y esperar",   /* ACC_PLANTAR_ESPERAR */
    "no apto",             /* ACC_NO_APTO         */
    "intervencion humana"  /* ACC_INTERV_HUMANA   */
};

int metricas_accion_indice(const char *accion) {
    if (!accion) return -1;
    for (int i = 0; i < MET_NUM_ACCIONES; i++) {
        if (strcmp(accion, ACCIONES[i]) == 0) return i;
    }
    return -1;
}

const char *metricas_nombre_accion(int idx) {
    if (idx < 0 || idx >= MET_NUM_ACCIONES) return "?";
    return ACCIONES[idx];
}

Metricas metricas_evaluar(RedNeuronal *red,
                          Muestra * const *muestras, int n,
                          FnDecision decidir) {
    Metricas r;
    memset(&r, 0, sizeof(r));
    if (!red || !muestras || n <= 0) return r;

    r.n = n;

    for (int i = 0; i < n; i++) {
        const Muestra *m = muestras[i];

        /* Salida de la red (solo forward, no toca pesos). */
        float pred[NN_NUM_SALIDAS];
        predecir(red, m->inputs, pred);

        /* ---- Exactitud de anomalía (0/1) ---- */
        int anom_pred = (pred[OUT_ANOMALIA] >= MET_UMBRAL_ANOMALIA) ? 1 : 0;
        int anom_real = (m->outputs[OUT_ANOMALIA] >= 0.5f) ? 1 : 0;
        if (anom_pred == anom_real) r.anom_correctas++;

        /* ---- Exactitud de decisión + matriz de confusión ---- */
        if (decidir) {
            char accion_pred[32];
            char accion_real[32];

            /* Acción según lo que PREDICE la red. */
            decidir(pred[OUT_ESTRES], pred[OUT_DEMANDA], pred[OUT_ANOMALIA],
                    accion_pred, sizeof(accion_pred));

            /* Acción según las salidas ESPERADAS del dataset (etiqueta). */
            decidir(m->outputs[OUT_ESTRES], m->outputs[OUT_DEMANDA],
                    m->outputs[OUT_ANOMALIA], accion_real, sizeof(accion_real));

            int ip = metricas_accion_indice(accion_pred);
            int ir = metricas_accion_indice(accion_real);

            if (ip >= 0 && ir >= 0) {
                r.confusion[ir][ip]++;   /* [esperado][predicho] */
                if (ip == ir) r.dec_correctas++;
            }
        }
    }

    r.anom_exactitud = (float)r.anom_correctas / (float)n;
    if (decidir) {
        r.dec_exactitud = (float)r.dec_correctas / (float)n;
    }
    return r;
}
