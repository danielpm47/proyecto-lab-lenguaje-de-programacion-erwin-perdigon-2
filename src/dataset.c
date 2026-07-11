/*
 * SINA-V — dataset.c
 * Implementación del módulo de datos
 */

/* Necesario para strtok_r() y rand_r() bajo -std=c11/-std=gnu11 estrictos.
 * Sin esto, glibc no expone esos prototipos y el compilador los trata como
 * funciones implícitas que devuelven int -> el puntero resultante se trunca
 * a 32 bits y el programa corrompe memoria o crashea en el primer parseo.
 * Debe ir ANTES de cualquier #include. */
#define _POSIX_C_SOURCE 200809L

#include "dataset.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* =========================================================
 * FUNCIONES INTERNAS (privadas)
 * ========================================================= */

/* Convierte el primer carácter de la columna "notas" en la categoría.
 * El campo notas tiene la forma: "catA_optimo_FAO_maiz" */
static char extraer_categoria(const char *notas) {
    /* busca "cat" seguido de A/B/C/D */
    const char *p = strstr(notas, "cat");
    if (p && (p[3] == 'A' || p[3] == 'B' || p[3] == 'C' || p[3] == 'D')) {
        return p[3];
    }
    return CAT_UNKNOWN;
}

/* Índice numérico de categoría: A=0, B=1, C=2, D=3 */
static int cat_index(char c) {
    switch (c) {
        case 'A': return 0;
        case 'B': return 1;
        case 'C': return 2;
        case 'D': return 3;
        default:  return -1;
    }
}

/* Cuenta líneas de datos en el CSV (excluye header y líneas vacías) */
static int contar_filas(FILE *f) {
    int count = 0;
    char line[DS_MAX_LINE];
    int primera = 1;
    while (fgets(line, DS_MAX_LINE, f)) {
        if (primera) { primera = 0; continue; } /* saltar header */
        if (line[0] != '\0' && line[0] != '\n' && line[0] != '\r')
            count++;
    }
    return count;
}

/* Parsea una línea CSV del dataset SINA-V.
 * Formato esperado (14 columnas):
 *   id, cultivo,
 *   humedad, temperatura, pH, hora_dia,
 *   tono_color, textura, encharcamiento,
 *   indice_estres, demanda_hidrica, anomalia,
 *   origen, notas
 *
 * Retorna 0 si OK, -1 si la línea no se pudo parsear.
 */
static int parsear_linea(const char *linea, Muestra *m) {
    /* Hacemos una copia mutable */
    char buf[DS_MAX_LINE];
    strncpy(buf, linea, DS_MAX_LINE - 1);
    buf[DS_MAX_LINE - 1] = '\0';

    /* Eliminar newline al final */
    size_t len = strlen(buf);
    while (len > 0 && (buf[len-1] == '\n' || buf[len-1] == '\r'))
        buf[--len] = '\0';

    char *tok;
    char *rest = buf;

    /* ---- col 1: id ---- */
    tok = strtok_r(rest, ",", &rest);
    if (!tok) return -1;
    m->id = atoi(tok);

    /* ---- col 2: cultivo ---- */
    tok = strtok_r(rest, ",", &rest);
    if (!tok) return -1;
    strncpy(m->cultivo, tok, 15);
    m->cultivo[15] = '\0';

    /* ---- cols 3-9: 7 entradas (raw) ---- */
    for (int i = 0; i < DS_NUM_INPUTS; i++) {
        tok = strtok_r(rest, ",", &rest);
        if (!tok) return -1;
        m->inputs_raw[i] = (float)atof(tok);
    }

    /* ---- col 10: indice_estres ---- */
    tok = strtok_r(rest, ",", &rest);
    if (!tok) return -1;
    m->outputs[OUT_ESTRES] = (float)atof(tok);

    /* ---- col 11: demanda_hidrica ---- */
    tok = strtok_r(rest, ",", &rest);
    if (!tok) return -1;
    m->outputs[OUT_DEMANDA] = (float)atof(tok);

    /* ---- col 12: anomalia (int 0/1, guardado como float) ---- */
    tok = strtok_r(rest, ",", &rest);
    if (!tok) return -1;
    m->outputs[OUT_ANOMALIA] = (float)atoi(tok);

    /* ---- col 13: origen ---- */
    tok = strtok_r(rest, ",", &rest);
    if (!tok) return -1;
    strncpy(m->origen, tok, 15);
    m->origen[15] = '\0';

    /* ---- col 14: notas (puede estar entre comillas) ---- */
    tok = strtok_r(rest, ",", &rest);
    if (!tok) {
        m->notas[0] = '\0';
    } else {
        /* quitar comillas dobles si las hay */
        char *p = tok;
        if (*p == '"') p++;
        strncpy(m->notas, p, DS_MAX_NOTES - 1);
        m->notas[DS_MAX_NOTES - 1] = '\0';
        len = strlen(m->notas);
        if (len > 0 && m->notas[len-1] == '"')
            m->notas[len-1] = '\0';
    }

    /* Extraer categoría de las notas */
    m->categoria = extraer_categoria(m->notas);

    return 0;
}

/* =========================================================
 * NORMALIZACIÓN
 * ========================================================= */

void dataset_normalize_muestra(Muestra *m) {
    for (int i = 0; i < DS_NUM_INPUTS; i++) {
        float range = NORM_MAX[i] - NORM_MIN[i];
        if (range < 1e-9f) {
            m->inputs[i] = 0.0f;
        } else {
            float v = (m->inputs_raw[i] - NORM_MIN[i]) / range;
            /* clamp a [0,1] por seguridad ante valores extremos */
            if (v < 0.0f) v = 0.0f;
            if (v > 1.0f) v = 1.0f;
            m->inputs[i] = v;
        }
    }
}

/* =========================================================
 * dataset_load()
 * ========================================================= */

int dataset_load(const char *filepath, Dataset *ds) {
    if (!filepath || !ds) {
        fprintf(stderr, "[dataset] ERROR: punteros nulos en dataset_load\n");
        return -1;
    }

    /* Inicializar estructura */
    memset(ds, 0, sizeof(Dataset));

    /* Primera pasada: contar filas */
    FILE *f = fopen(filepath, "r");
    if (!f) {
        fprintf(stderr, "[dataset] ERROR: no se pudo abrir '%s'\n", filepath);
        return -1;
    }
    int total = contar_filas(f);
    fclose(f);

    if (total <= 0) {
        fprintf(stderr, "[dataset] ERROR: archivo vacío o sin datos '%s'\n", filepath);
        return -1;
    }

    /* Alocar arreglo de muestras */
    ds->muestras = (Muestra *)malloc((size_t)total * sizeof(Muestra));
    if (!ds->muestras) {
        fprintf(stderr, "[dataset] ERROR: malloc falló para %d muestras\n", total);
        return -1;
    }
    memset(ds->muestras, 0, (size_t)total * sizeof(Muestra));

    /* Segunda pasada: parsear y normalizar */
    f = fopen(filepath, "r");
    if (!f) {
        free(ds->muestras);
        ds->muestras = NULL;
        fprintf(stderr, "[dataset] ERROR: no se pudo reabrir '%s'\n", filepath);
        return -1;
    }

    char line[DS_MAX_LINE];
    int primera = 1;
    int idx = 0;
    int errores = 0;

    while (fgets(line, DS_MAX_LINE, f) && idx < total) {
        /* Saltar header */
        if (primera) {
            primera = 0;
            continue;
        }
        /* Saltar líneas vacías */
        if (line[0] == '\0' || line[0] == '\n' || line[0] == '\r')
            continue;

        Muestra *m = &ds->muestras[idx];
        if (parsear_linea(line, m) != 0) {
            fprintf(stderr, "[dataset] WARN: línea %d no parseada, se omite\n",
                    idx + 2);
            errores++;
            continue;
        }

        /* Normalizar entradas */
        dataset_normalize_muestra(m);

        /* Registrar cultivo desde primera muestra */
        if (idx == 0) {
            strncpy(ds->cultivo, m->cultivo, 15);
            ds->cultivo[15] = '\0';
        }

        /* Conteo por categoría */
        int ci = cat_index(m->categoria);
        if (ci >= 0 && ci < 4)
            ds->n_cat[ci]++;

        idx++;
    }
    fclose(f);

    ds->n = idx;

    if (errores > 0) {
        fprintf(stderr, "[dataset] WARN: %d líneas con error omitidas\n", errores);
    }
    if (ds->n == 0) {
        fprintf(stderr, "[dataset] ERROR: ninguna muestra cargada de '%s'\n", filepath);
        free(ds->muestras);
        ds->muestras = NULL;
        return -1;
    }

    return 0;
}

/* =========================================================
 * SHUFFLE FISHER-YATES (solo sobre punteros)
 * ========================================================= */

static void shuffle_ptrs(Muestra **arr, int n, unsigned int *seed) {
    for (int i = n - 1; i > 0; i--) {
        /* rand_r es reentrante; en Windows usar rand() con srand() */
#ifdef _WIN32
        (void)seed;
        int j = rand() % (i + 1);
#else
        int j = (int)(rand_r(seed) % (unsigned int)(i + 1));
#endif
        Muestra *tmp = arr[i];
        arr[i] = arr[j];
        arr[j] = tmp;
    }
}

/* =========================================================
 * dataset_split()
 * Estratificado: de cada categoría tomamos proporciones iguales
 * para train/val/test, luego concatenamos y mezclamos.
 * ========================================================= */

int dataset_split(const Dataset *ds, DatasetSplit *split,
                  float ratio_train, float ratio_val,
                  unsigned int seed) {
    if (!ds || !split || ds->n <= 0) {
        fprintf(stderr, "[dataset] ERROR: punteros nulos o dataset vacío en split\n");
        return -1;
    }
    if (ratio_train <= 0.0f || ratio_val <= 0.0f ||
        ratio_train + ratio_val >= 1.0f) {
        fprintf(stderr, "[dataset] ERROR: ratios inválidos (train=%.2f val=%.2f)\n",
                ratio_train, ratio_val);
        return -1;
    }

    memset(split, 0, sizeof(DatasetSplit));

    /* Acumular punteros por categoría */
    /* Cada elemento: puntero a Muestra dentro de ds->muestras */
    Muestra **por_cat[4];
    int       n_cat[4];
    memset(n_cat, 0, sizeof(n_cat));

    /* Contar cuántos hay de cada categoría */
    for (int i = 0; i < ds->n; i++) {
        int ci = cat_index(ds->muestras[i].categoria);
        if (ci >= 0) n_cat[ci]++;
    }

    /* Alocar arreglos de punteros por categoría */
    for (int c = 0; c < 4; c++) {
        if (n_cat[c] == 0) {
            por_cat[c] = NULL;
            continue;
        }
        por_cat[c] = (Muestra **)malloc((size_t)n_cat[c] * sizeof(Muestra *));
        if (!por_cat[c]) {
            fprintf(stderr, "[dataset] ERROR: malloc falló en split cat %d\n", c);
            /* liberar lo ya alocado */
            for (int k = 0; k < c; k++) free(por_cat[k]);
            return -1;
        }
    }

    /* Llenar arreglos por categoría */
    int idx_cat[4] = {0, 0, 0, 0};
    for (int i = 0; i < ds->n; i++) {
        int ci = cat_index(ds->muestras[i].categoria);
        if (ci >= 0) {
            por_cat[ci][idx_cat[ci]++] = &ds->muestras[i];
        }
    }

    /* Mezclar dentro de cada categoría */
    unsigned int s = seed;
    for (int c = 0; c < 4; c++) {
        if (n_cat[c] > 0)
            shuffle_ptrs(por_cat[c], n_cat[c], &s);
    }

    /* Calcular tamaños de cada split por categoría */
    int total_train = 0, total_val = 0, total_test = 0;
    int cat_train[4], cat_val[4], cat_test[4];

    for (int c = 0; c < 4; c++) {
        cat_train[c] = (int)floorf((float)n_cat[c] * ratio_train);
        cat_val[c]   = (int)floorf((float)n_cat[c] * ratio_val);
        cat_test[c]  = n_cat[c] - cat_train[c] - cat_val[c];
        if (cat_test[c] < 0) cat_test[c] = 0;
        total_train += cat_train[c];
        total_val   += cat_val[c];
        total_test  += cat_test[c];
    }

    /* Alocar arreglos del split */
    split->train = (Muestra **)malloc((size_t)total_train * sizeof(Muestra *));
    split->val   = (Muestra **)malloc((size_t)total_val   * sizeof(Muestra *));
    split->test  = (Muestra **)malloc((size_t)total_test  * sizeof(Muestra *));

    if (!split->train || !split->val || !split->test) {
        fprintf(stderr, "[dataset] ERROR: malloc falló en arreglos de split\n");
        free(split->train); free(split->val); free(split->test);
        for (int c = 0; c < 4; c++) free(por_cat[c]);
        return -1;
    }

    /* Copiar punteros a los splits */
    int it = 0, iv = 0, ie = 0;
    for (int c = 0; c < 4; c++) {
        int offset = 0;
        for (int i = 0; i < cat_train[c]; i++)
            split->train[it++] = por_cat[c][offset++];
        for (int i = 0; i < cat_val[c]; i++)
            split->val[iv++]   = por_cat[c][offset++];
        for (int i = 0; i < cat_test[c]; i++)
            split->test[ie++]  = por_cat[c][offset++];
    }

    split->n_train = total_train;
    split->n_val   = total_val;
    split->n_test  = total_test;

    /* Mezclar los splits finales para no tener A/B/C/D agrupados */
    shuffle_ptrs(split->train, split->n_train, &s);
    shuffle_ptrs(split->val,   split->n_val,   &s);
    shuffle_ptrs(split->test,  split->n_test,  &s);

    /* Liberar arreglos temporales por categoría */
    for (int c = 0; c < 4; c++) free(por_cat[c]);

    return 0;
}

/* =========================================================
 * DIAGNÓSTICO / IMPRESIÓN
 * ========================================================= */

void dataset_print_info(const Dataset *ds) {
    if (!ds) return;
    printf("=== Dataset: %s ===\n", ds->cultivo);
    printf("  Total muestras : %d\n", ds->n);
    printf("  Categoría A    : %d (%.1f%%)\n",
           ds->n_cat[0], ds->n > 0 ? 100.0f * ds->n_cat[0] / ds->n : 0.0f);
    printf("  Categoría B    : %d (%.1f%%)\n",
           ds->n_cat[1], ds->n > 0 ? 100.0f * ds->n_cat[1] / ds->n : 0.0f);
    printf("  Categoría C    : %d (%.1f%%)\n",
           ds->n_cat[2], ds->n > 0 ? 100.0f * ds->n_cat[2] / ds->n : 0.0f);
    printf("  Categoría D    : %d (%.1f%%)\n",
           ds->n_cat[3], ds->n > 0 ? 100.0f * ds->n_cat[3] / ds->n : 0.0f);

    /* Estadísticas rápidas de las salidas */
    if (ds->n > 0) {
        float min_e = ds->muestras[0].outputs[OUT_ESTRES];
        float max_e = min_e, sum_e = 0.0f;
        int   n_anom = 0;
        for (int i = 0; i < ds->n; i++) {
            float e = ds->muestras[i].outputs[OUT_ESTRES];
            sum_e += e;
            if (e < min_e) min_e = e;
            if (e > max_e) max_e = e;
            if ((int)ds->muestras[i].outputs[OUT_ANOMALIA] == 1) n_anom++;
        }
        printf("  indice_estres  : min=%.4f max=%.4f media=%.4f\n",
               min_e, max_e, sum_e / ds->n);
        printf("  anomalias (=1) : %d (%.1f%%)\n",
               n_anom, 100.0f * n_anom / ds->n);
    }
    printf("\n");
}

void dataset_print_split_info(const DatasetSplit *sp) {
    if (!sp) return;
    int total = sp->n_train + sp->n_val + sp->n_test;
    printf("=== Split ===\n");
    printf("  Train : %d (%.1f%%)\n",
           sp->n_train, total > 0 ? 100.0f * sp->n_train / total : 0.0f);
    printf("  Val   : %d (%.1f%%)\n",
           sp->n_val,   total > 0 ? 100.0f * sp->n_val   / total : 0.0f);
    printf("  Test  : %d (%.1f%%)\n",
           sp->n_test,  total > 0 ? 100.0f * sp->n_test  / total : 0.0f);
    printf("  Total : %d\n\n", total);
}

/* =========================================================
 * LIBERACIÓN DE MEMORIA
 * ========================================================= */

void dataset_free(Dataset *ds) {
    if (!ds) return;
    if (ds->muestras) {
        free(ds->muestras);
        ds->muestras = NULL;
    }
    ds->n = 0;
}

void dataset_split_free(DatasetSplit *sp) {
    if (!sp) return;
    if (sp->train) { free(sp->train); sp->train = NULL; }
    if (sp->val)   { free(sp->val);   sp->val   = NULL; }
    if (sp->test)  { free(sp->test);  sp->test  = NULL; }
    sp->n_train = sp->n_val = sp->n_test = 0;
}
