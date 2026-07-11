/*
 * SINA-V — tests/test_core.c
 * Prueba de consola del nucleo (dataset + red neuronal), SIN raylib.
 *
 * Sirve para dos cosas:
 *   1. Verificar rapidamente, sin abrir la ventana grafica, que el
 *      pipeline carga -> normaliza -> particiona -> entrena -> evalua
 *      funciona y que el error de entrenamiento disminuye.
 *   2. Documentar como se conectan dataset.h y neural_network.h
 *      (es, en esencia, lo mismo que hace interface.c pero por consola).
 *
 * Compilar con:
 *   make test
 * o manualmente:
 *   gcc -std=c11 -Isrc tests/test_core.c src/dataset.c src/neural_network.c -lm -o test_core
 */

#include "dataset.h"
#include "neural_network.h"
#include "metricas.h"

#include <stdio.h>
#include <string.h>

/* Motor de decisión para la prueba de consola: misma lógica y umbrales
 * que sina_decidir_accion() en interface.c, con la firma FnDecision. */
static void decidir_consola(float estres, float demanda, float anom,
                            char *out, int sz) {
    if (anom >= 0.50f)         snprintf(out, (size_t)sz, "intervencion humana");
    else if (estres >= 0.65f)  snprintf(out, (size_t)sz, "no apto");
    else if (demanda >= 0.50f) snprintf(out, (size_t)sz, "regar y plantar");
    else                        snprintf(out, (size_t)sz, "plantar y esperar");
}

/* Imprime exactitudes y matriz de confusión de un conjunto. */
static void imprimir_metricas(RedNeuronal *red, Muestra * const *m, int n,
                              const char *etiqueta) {
    Metricas mt = metricas_evaluar(red, m, n, decidir_consola);
    printf("  [%s] acierto anomalia=%.1f%%  acierto decision=%.1f%%  (n=%d)\n",
           etiqueta, mt.anom_exactitud * 100.0f, mt.dec_exactitud * 100.0f, mt.n);

    printf("  Matriz de confusion (filas=esperado, columnas=predicho):\n");
    printf("  %-14s %-8s %-8s %-8s %-8s\n", "esperado\\pred",
           "regar", "plantar", "no_apto", "interv");
    for (int i = 0; i < MET_NUM_ACCIONES; i++) {
        /* etiqueta corta por fila para no desalinear */
        const char *corta[] = { "regar", "plantar", "no_apto", "interv" };
        printf("  %-14s", corta[i]);
        for (int j = 0; j < MET_NUM_ACCIONES; j++) {
            printf(" %-8d", mt.confusion[i][j]);
        }
        printf("\n");
    }
}

static int probar_cultivo(const char *ruta, const char *nombre) {
    printf("================ %s ================\n", nombre);

    Dataset ds;
    if (dataset_load(ruta, &ds) != 0) {
        fprintf(stderr, "No se pudo cargar %s\n", ruta);
        return -1;
    }
    dataset_print_info(&ds);

    DatasetSplit sp;
    if (dataset_split(&ds, &sp, 0.70f, 0.15f, 42u) != 0) {
        dataset_free(&ds);
        return -1;
    }
    dataset_print_split_info(&sp);

    int neuronas_por_capa[NN_NUM_CAPAS]      = { NN_NUM_OCULTAS, NN_NUM_SALIDAS };
    TipoActivacion activaciones[NN_NUM_CAPAS] = { ACT_SIGMOID, ACT_SIGMOID };

    RedNeuronal *red = inicializar_red(NN_NUM_ENTRADAS, NN_NUM_CAPAS,
                                        neuronas_por_capa, activaciones, 0.30, 42u);
    if (!red) {
        dataset_split_free(&sp);
        dataset_free(&ds);
        return -1;
    }

    const int EPOCAS = 300;
    printf("Entrenando %d epocas...\n", EPOCAS);
    for (int e = 1; e <= EPOCAS; e++) {
        double mse_tr = entrenar_una_epoca(red, sp.train, sp.n_train);
        if (e == 1 || e % 50 == 0 || e == EPOCAS) {
            double mse_val = evaluar_red(red, sp.val, sp.n_val);
            printf("  epoca %3d  mse_train=%.6f  mse_val=%.6f\n", e, mse_tr, mse_val);
        }
    }

    int hn = 0;
    const double *hist = red_historial_error(red, &hn);
    double mse_test = evaluar_red(red, sp.test, sp.n_test);

    printf("  -> MSE test final: %.6f\n", mse_test);
    int bajo = (hn > 1 && hist[hn - 1] < hist[0]);
    printf("  -> error %s durante el entrenamiento (%.6f -> %.6f)\n",
           bajo ? "DISMINUYO" : "NO disminuyo (revisar)", hist[0], hist[hn - 1]);

    /* Métricas de clasificación sobre el conjunto de TEST. */
    imprimir_metricas(red, sp.test, sp.n_test, "TEST");

    liberar_red(red);
    dataset_split_free(&sp);
    dataset_free(&ds);
    printf("\n");
    return bajo ? 0 : -1;
}

int main(void) {
    int fallos = 0;
    fallos += (probar_cultivo("data/dataset_maiz.csv",  "MAIZ")  != 0);
    fallos += (probar_cultivo("data/dataset_arroz.csv", "ARROZ") != 0);
    fallos += (probar_cultivo("data/dataset_sorgo.csv", "SORGO") != 0);

    if (fallos == 0) {
        printf("=== TODAS LAS PRUEBAS DEL NUCLEO PASARON ===\n");
        return 0;
    }
    printf("=== %d cultivo(s) con problemas ===\n", fallos);
    return 1;
}
