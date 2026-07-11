/*
 * SINA-V — Generador de Dataset Sintético
 * Sistema de Inteligencia Neuronal Autónoma - Venezuela
 *
 * Cultivos: MAÍZ, ARROZ, SORGO
 * Arquitectura objetivo: 7 entradas → 5 neuronas → 3 salidas
 *
 * Fuentes de rangos agronómicos:
 *   - FAO (1992) "Maize in Human Nutrition", FAO Food & Nutrition Series No.25
 *   - FAO (1995) "Sorghum and millets in human and animal nutrition"
 *   - IRRI International Rice Research Institute — Rice Agronomy Factsheets
 *   - INIA Venezuela — Manuales de manejo de cultivos (Llanos venezolanos)
 *   - FONAIAP — Boletines de divulgación de cultivos tropicales
 *
 * Diseño de datos (dos orígenes, marcados fila por fila en 'origen'):
 *   - documental (1500): entradas ancladas a datos reales publicados.
 *       * pH: distribución poblacional real por estado (FONAIAP 39, 1992).
 *       * temp/humedad/encharcamiento: rango agronómico documentado (FAO/INIA).
 *       * tono_color/textura/hora_dia: SINTÉTICO (variables de sensor, sin
 *         fuente documental posible; marcadas como tales en 'notas').
 *   - sintetico (510): generación libre en rangos; refuerza las categorías
 *       que ninguna fuente documenta (no-aptos extremos y anomalías).
 *
 * Limitación declarada:
 *   NINGUNA fila es 'campo_real': no hay mediciones individuales de campo.
 *   El anclaje real está en las ENTRADAS; las 3 salidas se calculan por
 *   REGLA (ver calcular_estres/demanda/anomalia). Cobertura: Llanos
 *   venezolanos. Ver data/README_DATASET.md para el detalle completo.
 */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <time.h>

#include "fuentes_reales.h"  /* distribuciones/rangos reales para "documental" */

/* =========================================================
 * CONSTANTES GLOBALES
 * ========================================================= */

#define TOTAL_CULTIVOS        3

/* -----------------------------------------------------------------
 * MEZCLA DE ORÍGENES (por cultivo)
 * -----------------------------------------------------------------
 * Plan acordado: 1500 documental + 500 sintético en TOTAL (los 3
 * cultivos), es decir por cultivo: 500 documental + ~167 sintético.
 * Redondeamos a 500 + 170 = 670 por cultivo -> 2010 en total
 * (1500 documental exactas + 510 sintéticas).
 *
 *   documental: entradas ancladas a distribuciones/rangos reales
 *               (pH poblacional por estado, temp/humedad por rango).
 *   sintetico : generación libre dentro de rangos agronómicos, se
 *               conserva sobre todo para categorías que NINGUNA
 *               fuente documenta (no-aptos extremos y anomalías).
 * ----------------------------------------------------------------- */
#define DOCU_POR_CULTIVO   500   /* 500 * 3 = 1500 documental */
#define SINT_POR_CULTIVO   170   /* 170 * 3 = 510  sintetico  */
#define MUESTRAS_POR_CULTIVO (DOCU_POR_CULTIVO + SINT_POR_CULTIVO)

/* Proporciones de categorías (deben sumar 1.0).
 * Se aplican por separado dentro de cada origen. */
#define PROP_A  0.30   /* Condiciones óptimas       */
#define PROP_B  0.30   /* Condiciones límite         */
#define PROP_C  0.25   /* Condiciones no aptas       */
#define PROP_D  0.15   /* Anomalías / contradicciones */

/* Para el bloque SINTÉTICO reforzamos las categorías que la vía
 * documental no puede cubrir con respaldo real (C y D). Estas
 * proporciones aplican SOLO a las muestras sintéticas. */
#define SPROP_A  0.10
#define SPROP_B  0.15
#define SPROP_C  0.40
#define SPROP_D  0.35

/* =========================================================
 * ESTRUCTURAS DE RANGOS AGRONÓMICOS
 * ========================================================= */

typedef struct {
    float opt_min;   /* Rango óptimo mínimo */
    float opt_max;   /* Rango óptimo máximo */
    float lim_min;   /* Límite inferior tolerable */
    float lim_max;   /* Límite superior tolerable */
    float abs_min;   /* Mínimo absoluto del dominio (para anomalías) */
    float abs_max;   /* Máximo absoluto del dominio (para anomalías) */
} Rango;

typedef struct {
    char  nombre[16];
    Rango humedad;        /* % volumétrico de humedad del suelo */
    Rango temperatura;    /* °C */
    Rango pH;             /* pH del suelo */
    Rango encharcamiento; /* % del área visible con encharcamiento */
    /* Nota: hora_dia, tono_color, textura se generan igual para todos */
} RangosCultivo;

/* =========================================================
 * DEFINICIÓN DE RANGOS POR CULTIVO
 * Fuente: FAO, IRRI, INIA Venezuela (ver cabecera)
 * ========================================================= */

static RangosCultivo CULTIVOS[3] = {
    {
        /* ---- MAÍZ (Zea mays) ----
         * Fuente: FAO 1992, INIA Venezuela, CIMMYT
         * Predomina en Llanos Occ. (Portuguesa, Barinas) y Llanos Or. (Anzoátegui)
         * Suelos Franco-arcillosos, pH 5.5-6.8 típico en la región */
        "maiz",
        /* humedad */    {50.0f, 80.0f, 30.0f, 95.0f,  5.0f, 100.0f},
        /* temperatura */{20.0f, 30.0f, 15.0f, 38.0f, 10.0f,  45.0f},
        /* pH */         { 5.8f,  7.0f,  5.0f,  8.0f,  3.5f,   9.5f},
        /* encharcam. */ { 0.0f,  5.0f,  0.0f, 15.0f,  0.0f, 100.0f}
    },
    {
        /* ---- ARROZ (Oryza sativa) ----
         * Fuente: IRRI, FAO, INIA Venezuela
         * Cultivo de inundación — encharcamiento es NORMAL, no anomalía
         * Zonas bajas inundables de los Llanos venezolanos */
        "arroz",
        /* humedad */    {70.0f, 100.0f, 50.0f, 100.0f,  5.0f, 100.0f},
        /* temperatura */{22.0f,  32.0f, 16.0f,  40.0f, 10.0f,  45.0f},
        /* pH */         { 5.5f,   7.0f,  4.5f,   8.0f,  3.5f,   9.5f},
        /* encharcam. */ {20.0f, 100.0f,  5.0f, 100.0f,  0.0f, 100.0f}
    },
    {
        /* ---- SORGO (Sorghum bicolor) ----
         * Fuente: FAO 1995, INIA Venezuela, FONAIAP
         * Resistente a sequía — humedad óptima más baja que maíz
         * Usado como cultivo de segunda siembra en Anzoátegui, Monagas */
        "sorgo",
        /* humedad */    {35.0f, 70.0f, 20.0f, 85.0f,  5.0f, 100.0f},
        /* temperatura */{25.0f, 35.0f, 18.0f, 42.0f, 10.0f,  45.0f},
        /* pH */         { 5.5f,  7.5f,  5.0f,  8.5f,  3.5f,   9.5f},
        /* encharcam. */ { 0.0f,  5.0f,  0.0f, 10.0f,  0.0f, 100.0f}
    }
};

/* =========================================================
 * UTILIDADES DE GENERACIÓN ALEATORIA
 * ========================================================= */

/* Número aleatorio uniforme en [min, max] */
float rand_uniform(float min, float max) {
    return min + ((float)rand() / (float)RAND_MAX) * (max - min);
}

/* Número aleatorio en zona límite (entre opt y lim, por encima o por debajo) */
float rand_limite_sup(Rango r) {
    return rand_uniform(r.opt_max, r.lim_max);
}

float rand_limite_inf(Rango r) {
    return rand_uniform(r.lim_min, r.opt_min);
}

/* Número fuera del rango tolerable (zona no apta) */
float rand_no_apto_sup(Rango r) {
    return rand_uniform(r.lim_max, r.abs_max);
}

float rand_no_apto_inf(Rango r) {
    return rand_uniform(r.abs_min, r.lim_min);
}

/* Clamp a [abs_min, abs_max] */
float clamp(float v, float mn, float mx) {
    if (v < mn) return mn;
    if (v > mx) return mx;
    return v;
}

/* =========================================================
 * CÁLCULO DETERMINISTA DE SALIDAS
 * Las salidas NO son aleatorias: se derivan de las entradas
 * con reglas documentadas. Eso es lo que hace el dataset
 * técnicamente justificable.
 * ========================================================= */

/*
 * Índice de estrés: 0.0 (sin estrés) → 1.0 (estrés máximo)
 * Combina desviación de temperatura, humedad y pH del óptimo.
 */
float calcular_estres(float humedad, float temperatura, float pH,
                      float encharcamiento, RangosCultivo *c, int es_anomalia) {
    if (es_anomalia) {
        return rand_uniform(0.55f, 1.0f);
    }

    float e_hum = 0.0f, e_temp = 0.0f, e_pH = 0.0f, e_ench = 0.0f;

    /* Estrés por humedad */
    if (humedad < c->humedad.opt_min)
        e_hum = (c->humedad.opt_min - humedad) / (c->humedad.opt_min - c->humedad.lim_min + 1e-6f);
    else if (humedad > c->humedad.opt_max)
        e_hum = (humedad - c->humedad.opt_max) / (c->humedad.lim_max - c->humedad.opt_max + 1e-6f);
    e_hum = clamp(e_hum, 0.0f, 1.0f);

    /* Estrés por temperatura */
    if (temperatura < c->temperatura.opt_min)
        e_temp = (c->temperatura.opt_min - temperatura) / (c->temperatura.opt_min - c->temperatura.lim_min + 1e-6f);
    else if (temperatura > c->temperatura.opt_max)
        e_temp = (temperatura - c->temperatura.opt_max) / (c->temperatura.lim_max - c->temperatura.opt_max + 1e-6f);
    e_temp = clamp(e_temp, 0.0f, 1.0f);

    /* Estrés por pH */
    if (pH < c->pH.opt_min)
        e_pH = (c->pH.opt_min - pH) / (c->pH.opt_min - c->pH.lim_min + 1e-6f);
    else if (pH > c->pH.opt_max)
        e_pH = (pH - c->pH.opt_max) / (c->pH.lim_max - c->pH.opt_max + 1e-6f);
    e_pH = clamp(e_pH, 0.0f, 1.0f);

    /* Estrés por encharcamiento (solo si el cultivo no tolera inundación) */
    if (encharcamiento > c->encharcamiento.opt_max)
        e_ench = (encharcamiento - c->encharcamiento.opt_max) /
                 (c->encharcamiento.lim_max - c->encharcamiento.opt_max + 1e-6f);
    e_ench = clamp(e_ench, 0.0f, 1.0f);

    /* Promedio ponderado: temp y humedad pesan más */
    float estres = (e_hum * 0.35f) + (e_temp * 0.30f) + (e_pH * 0.20f) + (e_ench * 0.15f);
    return clamp(estres, 0.0f, 1.0f);
}

/*
 * Demanda hídrica: 0.0 (no necesita riego) → 1.0 (riego urgente)
 * Inversamente proporcional a la humedad respecto al óptimo.
 */
float calcular_demanda_hidrica(float humedad, RangosCultivo *c, int es_anomalia) {
    if (es_anomalia) {
        return rand_uniform(0.0f, 1.0f); /* incierta en anomalías */
    }
    if (humedad >= c->humedad.opt_min) {
        /* Por encima del mínimo óptimo — poca o ninguna demanda */
        float exceso = (humedad - c->humedad.opt_min) /
                       (c->humedad.opt_max - c->humedad.opt_min + 1e-6f);
        return clamp(0.2f - exceso * 0.2f, 0.0f, 0.2f);
    } else {
        /* Por debajo del óptimo — demanda proporcional al déficit */
        float deficit = (c->humedad.opt_min - humedad) /
                        (c->humedad.opt_min - c->humedad.lim_min + 1e-6f);
        return clamp(0.2f + deficit * 0.8f, 0.2f, 1.0f);
    }
}

/*
 * Anomalía: 0 = normal, 1 = anomalía detectada
 * Se activa en categoría D, o cuando hay contradicción física.
 */
int calcular_anomalia(float humedad, float temperatura, float pH,
                      float encharcamiento, float hora_dia,
                      RangosCultivo *c, char categoria) {
    if (categoria == 'D') return 1;

    /* Contradicciones físicas detectables */
    /* Humedad muy alta pero sin encharcamiento visible (sensor sospechoso) */
    if (humedad > 90.0f && encharcamiento < 2.0f &&
        strcmp(c->nombre, "arroz") != 0) return 1;

    /* Temperatura imposible a las 2am (sensor fallido) */
    if (hora_dia < 4.0f && temperatura > 36.0f) return 1;

    /* pH incompatible con vida vegetal */
    if (pH < 3.8f || pH > 9.0f) return 1;

    /* Estrés compuesto: temp alta + humedad muy baja = doble estrés crítico */
    if (temperatura > c->temperatura.lim_max * 0.95f &&
        humedad < c->humedad.lim_min * 1.05f) return 1;

    return 0;
}

/* =========================================================
 * construir_no_apto()
 * Construye una condición GENUINAMENTE NO APTA para sembrar:
 *   - índice de estrés alto (>= umbral de "no apto"), y
 *   - anomalia = 0 (lecturas coherentes, NO es fallo de sensor).
 *
 * Por qué hace falta: un solo parámetro fuera de rango aporta a lo
 * sumo su peso al estrés (humedad 0.35, temp 0.30, pH 0.20, ench 0.15),
 * así que nunca alcanza 0.65. "No apto" exige combinar 2-3 ejes de
 * estrés SIN cruzar las reglas de anomalía de calcular_anomalia()
 * (que si no, la muestra se marcaría como 'intervención humana').
 *
 * Combinaciones coherentes por cultivo:
 *   - arroz : humedad baja (mal, el arroz necesita mucha) + pH malo +
 *             temperatura algo alta, cuidando NO activar la regla
 *             compuesta (temp muy alta Y humedad muy baja a la vez).
 *   - otros : encharcamiento/humedad altos (anegamiento) + pH malo,
 *             que es un suelo malo pero físicamente consistente.
 *
 * Verifica el resultado y reintenta; devuelve por punteros.
 * ========================================================= */
#define UMBRAL_NO_APTO 0.66f  /* > SINA_UMBRAL_ESTRES_ALTO (0.65) del motor */

static void construir_no_apto(RangosCultivo *c,
                              float *hum_out, float *temp_out,
                              float *ph_out, float *ench_out) {
    int es_arroz = (strcmp(c->nombre, "arroz") == 0);
    float hum = 0, temp = 0, ph = 0, ench = 0;

    for (int intento = 0; intento < 200; intento++) {
        /* pH malo pero seguro: dentro de [3.9, 8.9] para NO gatillar la
         * regla de anomalía (pH < 3.8 || pH > 9.0). */
        if (rand() % 2)
            ph = rand_uniform(3.9f, 4.6f);   /* muy ácido, e_pH -> ~1.0 */
        else
            ph = rand_uniform(8.2f, 8.9f);   /* muy alcalino, e_pH -> ~1.0 */

        if (es_arroz) {
            /* Humedad baja (mal para arroz) + temp moderada-alta (< regla).
             * Mantener temp por debajo de 0.95*lim_max para evitar la
             * regla compuesta si la humedad queda baja. */
            hum  = rand_uniform(c->humedad.abs_min, c->humedad.lim_min);
            temp = rand_uniform(c->temperatura.opt_max,
                                c->temperatura.lim_max * 0.93f);
            ench = rand_uniform(c->encharcamiento.opt_min,
                                c->encharcamiento.opt_max);
        } else {
            /* Anegamiento: humedad y encharcamiento altos (coherentes) +
             * temperatura óptima (no toca la regla compuesta). */
            hum  = rand_uniform(c->humedad.opt_max, c->humedad.lim_max);
            temp = rand_uniform(c->temperatura.opt_min, c->temperatura.opt_max);
            ench = rand_uniform(c->encharcamiento.lim_max * 0.6f,
                                c->encharcamiento.lim_max);
            /* Evitar la regla humedad>90 && ench<2 (no aplica: ench alto). */
        }

        float estres = calcular_estres(hum, temp, ph, ench, c, 0);
        int anom = calcular_anomalia(hum, temp, ph, ench, 12.0f /*mediodía*/, c, 'C');

        if (estres >= UMBRAL_NO_APTO && anom == 0) {
            *hum_out = hum; *temp_out = temp; *ph_out = ph; *ench_out = ench;
            return;
        }
    }
    /* Fallback (raro): devolver el último intento aunque no sea ideal. */
    *hum_out = hum; *temp_out = temp; *ph_out = ph; *ench_out = ench;
}

/* =========================================================
 * GENERADOR DE UNA MUESTRA POR CATEGORÍA
 * ========================================================= */

typedef struct {
    int   id;
    char  cultivo[16];
    float humedad;
    float temperatura;
    float pH;
    float hora_dia;
    float tono_color;
    float textura;
    float encharcamiento;
    float indice_estres;
    float demanda_hidrica;
    int   anomalia;
    char  origen[16];
    char  notas[128];   /* ampliado: las notas documentales citan fuente+estado */
} Muestra;

/* =========================================================
 * MUESTREO DE pH SEGÚN DISTRIBUCIÓN REAL POR ESTADO  [F39]
 * Elige una banda de pH (ácido/normal/alcalino) respetando los
 * porcentajes reales del estado, y sortea un valor dentro de la banda.
 * Devuelve el pH y escribe en 'banda_out' un texto corto para 'notas'.
 * ========================================================= */
static float muestrear_pH_real(const DistribPH_Estado *e, const char **banda_out) {
    float r = rand_uniform(0.0f, 100.0f);
    if (r < e->pct_acido) {
        *banda_out = "acido";
        return rand_uniform(PH_ACIDO_MIN, PH_ACIDO_MAX);
    } else if (r < e->pct_acido + e->pct_normal) {
        *banda_out = "normal";
        return rand_uniform(PH_NORMAL_MIN, PH_NORMAL_MAX);
    } else {
        *banda_out = "alcalino";
        return rand_uniform(PH_ALCALINO_MIN, PH_ALCALINO_MAX);
    }
}

/* Elige, para un cultivo dado, uno de los estados reales donde se
 * cultiva (según CULTIVO_ESTADOS), para tomar de allí la distribución
 * real de pH. Devuelve puntero al estado elegido, o NULL si no mapea. */
static const DistribPH_Estado *elegir_estado_para_cultivo(const char *cultivo) {
    for (int i = 0; i < N_MAPA_CULTIVO; i++) {
        if (strcmp(CULTIVO_ESTADOS[i].cultivo, cultivo) == 0) {
            const MapaCultivoEstado *mp = &CULTIVO_ESTADOS[i];
            int pick = mp->idx_estados[rand() % mp->n_idx];
            if (pick < 0 || pick >= N_ESTADOS_PH) return NULL;
            return &PH_POR_ESTADO[pick];
        }
    }
    return NULL;
}

Muestra generar_muestra(int id, RangosCultivo *c, char categoria);

/* =========================================================
 * generar_muestra_documental()
 * Igual que generar_muestra(), pero:
 *   - el pH se muestrea de la DISTRIBUCIÓN REAL del estado productor
 *     (no del rango libre del cultivo);
 *   - temperatura, humedad y encharcamiento usan el rango agronómico
 *     documentado del cultivo (mismo que la vía sintética, que ya está
 *     basado en FAO/IRRI/INIA);
 *   - la columna 'origen' queda como "documental" y 'notas' cita la
 *     fuente y el estado, con el nivel de anclaje de cada variable.
 *
 * Se apoya en generar_muestra() para no duplicar la lógica de estrés/
 * demanda/anomalía, y luego SOBRE-ESCRIBE el pH con el valor real y
 * recalcula las salidas dependientes.
 * ========================================================= */
static Muestra generar_muestra_documental(int id, RangosCultivo *c, char categoria) {
    /* Base: reutiliza toda la maquinaria existente. */
    Muestra m = generar_muestra(id, c, categoria);
    strncpy(m.origen, "documental", 15);
    m.origen[15] = '\0';

    /* Sobre-escribir pH con muestreo de distribución real por estado,
     * SOLO para categorías A y B (suelos "típicos", que es lo que la
     * distribución poblacional de FONAIAP realmente describe). Para C
     * (no apto) y D (anomalía) el pH forma parte del estrés/contradicción
     * construido a propósito y NO debe normalizarse a la distribución
     * general. */
    const DistribPH_Estado *est = elegir_estado_para_cultivo(c->nombre);
    if (est != NULL && (categoria == 'A' || categoria == 'B')) {
        const char *banda = "normal";
        float ph_real = muestrear_pH_real(est, &banda);
        m.pH = clamp(ph_real, c->pH.abs_min, c->pH.abs_max);

        /* Recalcular salidas dependientes del pH (estrés y anomalía). */
        int es_anom = 0;
        m.indice_estres = calcular_estres(m.humedad, m.temperatura, m.pH,
                                          m.encharcamiento, c, es_anom);
        m.anomalia = calcular_anomalia(m.humedad, m.temperatura, m.pH,
                                       m.encharcamiento, m.hora_dia, c, categoria);

        /* NOTA: sin comas dentro de 'notas'. El loader (dataset.c) parte
         * el CSV por comas; usamos ';' como separador interno para no
         * romper la columna. */
        snprintf(m.notas, sizeof(m.notas),
                 "cat%c|origen=documental|pH=%s(%s;FONAIAP39;N=%d)|"
                 "temp;hum;ench=rango-FAO-INIA|color;textura=sintetico",
                 categoria, banda, est->estado, est->n_real);
    } else {
        /* Categorías C/D o sin estado mapeado: el pH viene del generador
         * (estrés/contradicción construida). Se deja constancia honesta
         * de que el pH aquí NO proviene de la distribución FONAIAP. */
        snprintf(m.notas, sizeof(m.notas),
                 "cat%c|origen=documental|pH=construido-%s|"
                 "temp;hum;ench=rango-FAO-INIA|color;textura=sintetico",
                 categoria, (categoria == 'C') ? "no_apto" : "anomalia");
    }
    return m;
}

Muestra generar_muestra(int id, RangosCultivo *c, char categoria) {
    Muestra m;
    m.id = id;
    strncpy(m.cultivo, c->nombre, 15);
    strncpy(m.origen, "sintetico", 15);

    float hum = 0, temp = 0, ph = 0, ench = 0;
    int eje_estres = 0; /* 0=hum, 1=temp, 2=ph, 3=ench — para categorías B y C */

    switch (categoria) {

        case 'A': /* ---- Condiciones óptimas ---- */
            hum  = rand_uniform(c->humedad.opt_min,     c->humedad.opt_max);
            temp = rand_uniform(c->temperatura.opt_min, c->temperatura.opt_max);
            ph   = rand_uniform(c->pH.opt_min,          c->pH.opt_max);
            ench = rand_uniform(c->encharcamiento.opt_min, c->encharcamiento.opt_max);
            snprintf(m.notas, 63, "catA_optimo_FAO_%s", c->nombre);
            break;

        case 'B': /* ---- Condiciones límite (al menos 1 parámetro en zona límite) ---- */
            /* Comenzamos en óptimo */
            hum  = rand_uniform(c->humedad.opt_min,     c->humedad.opt_max);
            temp = rand_uniform(c->temperatura.opt_min, c->temperatura.opt_max);
            ph   = rand_uniform(c->pH.opt_min,          c->pH.opt_max);
            ench = rand_uniform(c->encharcamiento.opt_min, c->encharcamiento.opt_max);

            /* Ponemos 1 o 2 parámetros en zona límite */
            eje_estres = rand() % 4;
            if (eje_estres == 0) {
                /* humedad en límite (escasez o exceso) */
                hum = (rand() % 2) ? rand_limite_inf(c->humedad)
                                   : rand_limite_sup(c->humedad);
            } else if (eje_estres == 1) {
                temp = (rand() % 2) ? rand_limite_inf(c->temperatura)
                                    : rand_limite_sup(c->temperatura);
            } else if (eje_estres == 2) {
                ph = (rand() % 2) ? rand_limite_inf(c->pH)
                                  : rand_limite_sup(c->pH);
            } else {
                ench = rand_limite_sup(c->encharcamiento);
            }
            snprintf(m.notas, 63, "catB_limite_eje%d_%s", eje_estres, c->nombre);
            break;

        case 'C': /* ---- Condiciones no aptas (estrés alto, coherente) ---- */
            /* Suelo genuinamente malo para sembrar, pero con lecturas
             * físicamente consistentes (anomalia=0). Ver construir_no_apto. */
            construir_no_apto(c, &hum, &temp, &ph, &ench);
            snprintf(m.notas, 63, "catC_no_apto_%s", c->nombre);
            break;

        case 'D': /* ---- Anomalías / contradicciones ---- */
        default: {
            int tipo_anomalia = rand() % 5;
            if (tipo_anomalia == 0) {
                /* Humedad muy alta pero encharcamiento imposiblemente bajo */
                hum  = rand_uniform(88.0f, 100.0f);
                temp = rand_uniform(c->temperatura.opt_min, c->temperatura.opt_max);
                ph   = rand_uniform(c->pH.opt_min, c->pH.opt_max);
                ench = rand_uniform(0.0f, 1.5f);
                snprintf(m.notas, 63, "catD_contradiccion_hum_ench_%s", c->nombre);
            } else if (tipo_anomalia == 1) {
                /* Temperatura de día imposible a las 2am-4am */
                hum  = rand_uniform(c->humedad.opt_min, c->humedad.opt_max);
                temp = rand_uniform(35.0f, 43.0f);
                ph   = rand_uniform(c->pH.opt_min, c->pH.opt_max);
                ench = rand_uniform(0.0f, 3.0f);
                m.hora_dia = rand_uniform(1.0f, 3.5f); /* forzamos noche */
                snprintf(m.notas, 63, "catD_temp_nocturna_imposible_%s", c->nombre);
            } else if (tipo_anomalia == 2) {
                /* pH extremadamente ácido — suelo muerto */
                hum  = rand_uniform(c->humedad.opt_min, c->humedad.opt_max);
                temp = rand_uniform(c->temperatura.opt_min, c->temperatura.opt_max);
                ph   = rand_uniform(3.5f, 4.0f);
                ench = rand_uniform(0.0f, 5.0f);
                snprintf(m.notas, 63, "catD_pH_extremo_acido_%s", c->nombre);
            } else if (tipo_anomalia == 3) {
                /* Estrés compuesto: calor extremo + sequía extrema */
                hum  = rand_uniform(c->humedad.lim_min * 0.3f,
                                    c->humedad.lim_min * 0.7f);
                temp = rand_uniform(c->temperatura.lim_max,
                                    c->temperatura.abs_max);
                ph   = rand_uniform(c->pH.opt_min, c->pH.opt_max);
                ench = rand_uniform(0.0f, 2.0f);
                snprintf(m.notas, 63, "catD_estres_compuesto_calor_sequia_%s", c->nombre);
            } else {
                /* pH muy alcalino + temperatura límite */
                hum  = rand_uniform(c->humedad.opt_min, c->humedad.opt_max);
                temp = rand_uniform(c->temperatura.lim_max * 0.92f,
                                    c->temperatura.lim_max);
                ph   = rand_uniform(8.5f, 9.5f);
                ench = rand_uniform(0.0f, 3.0f);
                snprintf(m.notas, 63, "catD_pH_alcalino_calor_%s", c->nombre);
            }
            break;
        }
    }

    /* Asignar hora_dia si no fue forzada en anomalía */
    if (categoria != 'D' || strstr(m.notas, "nocturna") == NULL) {
        m.hora_dia = rand_uniform(5.0f, 18.0f); /* horas de luz agrícola */
    }

    /* Variables de imagen: tono de color y textura */
    /* Tono verde: más alto = más verde = más saludable (aprox) */
    float factor_salud = 1.0f - calcular_estres(hum, temp, ph, ench, c,
                                                 (categoria == 'D') ? 1 : 0);
    m.tono_color = clamp(80.0f + factor_salud * 130.0f
                         + rand_uniform(-15.0f, 15.0f), 0.0f, 255.0f);
    m.textura    = clamp(0.3f + factor_salud * 0.55f
                         + rand_uniform(-0.08f, 0.08f), 0.0f, 1.0f);

    /* Clamp de seguridad en todas las variables físicas */
    m.humedad       = clamp(hum,  c->humedad.abs_min,       c->humedad.abs_max);
    m.temperatura   = clamp(temp, c->temperatura.abs_min,   c->temperatura.abs_max);
    m.pH            = clamp(ph,   c->pH.abs_min,            c->pH.abs_max);
    m.encharcamiento= clamp(ench, c->encharcamiento.abs_min,c->encharcamiento.abs_max);

    /* Calcular salidas deterministas */
    int es_anom = (categoria == 'D') ? 1 : 0;
    m.indice_estres  = calcular_estres(m.humedad, m.temperatura, m.pH,
                                        m.encharcamiento, c, es_anom);
    m.demanda_hidrica = calcular_demanda_hidrica(m.humedad, c, es_anom);
    m.anomalia        = calcular_anomalia(m.humedad, m.temperatura, m.pH,
                                          m.encharcamiento, m.hora_dia, c, categoria);

    return m;
}

/* =========================================================
 * ESCRITURA DEL CSV
 * ========================================================= */

void escribir_encabezado(FILE *f) {
    fprintf(f,
        "id,cultivo,"
        "humedad_suelo,temperatura,pH,hora_dia,"
        "tono_color_promedio,textura,encharcamiento_pct,"
        "indice_estres,demanda_hidrica,anomalia,"
        "origen,notas\n"
    );
}

void escribir_muestra(FILE *f, Muestra *m) {
    fprintf(f,
        "%d,%s,"
        "%.4f,%.4f,%.4f,%.4f,"
        "%.4f,%.4f,%.4f,"
        "%.4f,%.4f,%d,"
        "%s,\"%s\"\n",
        m->id, m->cultivo,
        m->humedad, m->temperatura, m->pH, m->hora_dia,
        m->tono_color, m->textura, m->encharcamiento,
        m->indice_estres, m->demanda_hidrica, m->anomalia,
        m->origen, m->notas
    );
}

/* =========================================================
 * FUNCIÓN PRINCIPAL
 * ========================================================= */

/* Reparte 'total' muestras en las 4 categorías según proporciones
 * dadas, garantizando que la suma sea exactamente 'total' (la
 * categoría D absorbe el redondeo). */
static void repartir_categorias(int total, float pA, float pB, float pC,
                                 int *nA, int *nB, int *nC, int *nD) {
    *nA = (int)(total * pA);
    *nB = (int)(total * pB);
    *nC = (int)(total * pC);
    *nD = total - *nA - *nB - *nC;
}

/* Genera 'n' muestras de una categoría con el generador indicado por
 * 'documental' y las escribe. Devuelve el nuevo id_global. */
static int volcar_categoria(FILE *f, RangosCultivo *c, char categoria,
                            int n, int documental, int id_global,
                            int *contador_anom) {
    for (int i = 0; i < n; i++) {
        Muestra m = documental
                  ? generar_muestra_documental(id_global++, c, categoria)
                  : generar_muestra(id_global++, c, categoria);
        if (m.anomalia) (*contador_anom)++;
        escribir_muestra(f, &m);
    }
    return id_global;
}

int main(void) {
    srand((unsigned int)time(NULL));

    /* Reparto de categorías para el bloque DOCUMENTAL (A/B dominan,
     * que es lo que las fuentes reales respaldan). */
    int dA, dB, dC, dD;
    repartir_categorias(DOCU_POR_CULTIVO, PROP_A, PROP_B, PROP_C,
                         &dA, &dB, &dC, &dD);

    /* Reparto para el bloque SINTÉTICO (C/D dominan, que es lo que la
     * vía documental no puede cubrir con respaldo real). */
    int sA, sB, sC, sD;
    repartir_categorias(SINT_POR_CULTIVO, SPROP_A, SPROP_B, SPROP_C,
                         &sA, &sB, &sC, &sD);

    printf("SINA-V — Generador de Dataset (documental + sintetico)\n");
    printf("======================================================\n");
    printf("Por cultivo: %d documental + %d sintetico = %d\n",
           DOCU_POR_CULTIVO, SINT_POR_CULTIVO, MUESTRAS_POR_CULTIVO);
    printf("  Documental  A/B/C/D : %d/%d/%d/%d\n", dA, dB, dC, dD);
    printf("  Sintetico   A/B/C/D : %d/%d/%d/%d\n", sA, sB, sC, sD);
    printf("TOTAL: %d documental + %d sintetico = %d muestras\n",
           DOCU_POR_CULTIVO * TOTAL_CULTIVOS,
           SINT_POR_CULTIVO * TOTAL_CULTIVOS,
           MUESTRAS_POR_CULTIVO * TOTAL_CULTIVOS);
    printf("\nAnclaje real por variable:\n");
    printf("  pH            : distribucion poblacional real (FONAIAP 39, por estado)\n");
    printf("  temp/hum/ench : rango agronomico documentado (FAO/IRRI/INIA)\n");
    printf("  color/textura : SINTETICO (variable de sensor, sin fuente documental)\n");
    printf("\nGenerando...\n\n");

    int id_global = 1;

    for (int ci = 0; ci < TOTAL_CULTIVOS; ci++) {
        RangosCultivo *c = &CULTIVOS[ci];

        char filename[128];
        snprintf(filename, 127, "../data/dataset_%s.csv", c->nombre);

        FILE *f = fopen(filename, "w");
        if (!f) {
            fprintf(stderr, "ERROR: No se pudo crear %s\n", filename);
            return 1;
        }

        escribir_encabezado(f);

        int anom = 0;

        /* --- Bloque DOCUMENTAL (pH anclado a distribucion real) --- */
        id_global = volcar_categoria(f, c, 'A', dA, 1, id_global, &anom);
        id_global = volcar_categoria(f, c, 'B', dB, 1, id_global, &anom);
        id_global = volcar_categoria(f, c, 'C', dC, 1, id_global, &anom);
        id_global = volcar_categoria(f, c, 'D', dD, 1, id_global, &anom);

        /* --- Bloque SINTÉTICO (refuerza no-aptos y anomalias) --- */
        id_global = volcar_categoria(f, c, 'A', sA, 0, id_global, &anom);
        id_global = volcar_categoria(f, c, 'B', sB, 0, id_global, &anom);
        id_global = volcar_categoria(f, c, 'C', sC, 0, id_global, &anom);
        id_global = volcar_categoria(f, c, 'D', sD, 0, id_global, &anom);

        fclose(f);
        printf("[OK] %-6s — %d muestras (%d documental + %d sintetico), "
               "%d con anomalia -> %s\n",
               c->nombre, MUESTRAS_POR_CULTIVO,
               DOCU_POR_CULTIVO, SINT_POR_CULTIVO, anom, filename);
    }

    printf("\nDatasets generados correctamente.\n");
    printf("Columna 'origen' = 'documental' o 'sintetico' segun la fila.\n");
    printf("Ninguna fila se etiqueta como 'campo_real': no hay mediciones\n");
    printf("individuales de campo. Ver data/README_DATASET.md.\n");
    return 0;
}
