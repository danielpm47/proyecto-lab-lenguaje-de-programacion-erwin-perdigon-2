/*
 * SINA-V — fuentes_reales.h
 * Distribuciones y rangos REALES publicados de suelos venezolanos,
 * usados para anclar las muestras de origen "documental".
 *
 * ===================================================================
 * IMPORTANTE — QUÉ ES ESTO Y QUÉ NO ES
 * ===================================================================
 * Esto NO es un conjunto de mediciones individuales de campo. Es un
 * conjunto de PARÁMETROS ESTADÍSTICOS y RANGOS extraídos de fuentes
 * publicadas y verificables. Las muestras "documental" se generan
 * MUESTREANDO estas distribuciones reales, de modo que la DISTRIBUCIÓN
 * poblacional de las variables ancladas coincide con la reportada en
 * la literatura, aunque cada fila individual no corresponda a una
 * parcela concreta medida.
 *
 * Niveles de anclaje (declarados por variable, para ser auditable):
 *   - pH            : distribución poblacional real (% por banda, por
 *                     estado). Fuente primaria: FONAIAP DIVULGA No. 39
 *                     (1992), resumen de 17.541 análisis rutinarios.
 *   - temperatura   : rango agroclimático real por región/cultivo
 *                     (FAO/INIA/estudios de zonificación). NO es una
 *                     distribución poblacional medida.
 *   - humedad       : idem temperatura (rango documentado, no medido
 *                     fila a fila).
 *   - encharcamiento: régimen hídrico documentado por cultivo (p. ej.
 *                     arroz bajo inundación en el SRRG, Guárico).
 *   - tono_color    : SIN respaldo documental. Variable de sensor de
 *   - textura         imagen propia del sistema; se genera de forma
 *   - hora_dia        sintética. Se marca como tal en 'notas'.
 *
 * ===================================================================
 * FUENTES
 * ===================================================================
 * [F39]  FONAIAP. "Características de acidez de los suelos venezolanos,
 *        vista a través de los resúmenes de análisis rutinarios."
 *        FONAIAP DIVULGA No. 39, Enero-Marzo 1992.
 *        sian.inia.gob.ve/FonaiapDivulga/fd39/texto/caracteristicas.htm
 * [ZC]   Olivares B. et al. "Zonificación agroclimática del cultivo de
 *        maíz... Carabobo, Venezuela." Rev. Univ. de Geografía 27(2),
 *        2018, pp. 135-156.
 * [LLO]  "Rendimiento del maíz y las épocas de siembra en los Llanos
 *        Occidentales de Venezuela." Agronomía Trop. (ve.scielo.org,
 *        S0002-192X2009000200005).
 * [SRRG] "Efecto de la aplicación de nitrógeno... arroz FONAIAP-1 en
 *        Guárico." (ve.scielo.org, S0002-192X2013000200006). Sistema
 *        de Riego del Río Guárico, Calabozo; arroz bajo inundación.
 * [ALF]  "Susceptibilidad a la degradación física de Alfisoles de los
 *        llanos centrales y occidentales de Venezuela." (INDER/INIA
 *        2012, citado). pH medio esperado 4.5-5.1; MO media 0.91%.
 *
 * NOTA: los rangos [F39] son datos reales agregados. Los porcentajes
 * por banda de pH se transcriben de la tabla publicada por estado.
 */

#ifndef FUENTES_REALES_H
#define FUENTES_REALES_H

/* =========================================================
 * DISTRIBUCIÓN REAL DE pH POR ESTADO — FONAIAP DIVULGA 39 (1992)
 *
 * Cada estado reporta el % de muestras (de un total N real medido en
 * laboratorio) que cayó en cada banda de pH. Bandas del boletín:
 *   ácido   : pH < 5.5
 *   normal  : 5.5 <= pH <= 8.5  (rango agronómicamente favorable)
 *   alcalino: pH > 8.5
 *
 * Estos porcentajes son el ANCLA para muestrear pH: al generar N
 * muestras documentales de un estado, la proporción que cae en cada
 * banda respeta estos valores reales.
 * ========================================================= */

typedef struct {
    const char *estado;      /* nombre del estado                          */
    int         n_real;      /* N de muestras reales que respaldan el dato  */
    float       pct_acido;   /* % con pH < 5.5                              */
    float       pct_normal;  /* % con 5.5 <= pH <= 8.5                      */
    float       pct_alcalino;/* % con pH > 8.5                              */
} DistribPH_Estado;

/* Estados productores de maíz/arroz/sorgo en los Llanos.
 * Valores transcritos de la tabla de [F39]. */
static const DistribPH_Estado PH_POR_ESTADO[] = {
    /* estado        N     ácido  normal alcal. */
    { "Portuguesa", 1685,  16.2f, 83.1f,  0.7f },
    { "Guarico",    2363,  52.8f, 47.1f,  0.1f },
    { "Barinas",    1363,  32.1f, 67.9f,  0.0f },
    { "Cojedes",    1547,  38.3f, 61.1f,  0.1f },
};

#define N_ESTADOS_PH ((int)(sizeof(PH_POR_ESTADO) / sizeof(PH_POR_ESTADO[0])))

/* Sub-rangos de pH dentro de cada banda, para muestrear un valor
 * concreto una vez elegida la banda según los % de arriba.
 * Acotados al dominio físico del proyecto (3.5 - 9.5). */
#define PH_ACIDO_MIN     3.8f   /* por debajo de esto es anomalía */
#define PH_ACIDO_MAX     5.5f
#define PH_NORMAL_MIN    5.5f
#define PH_NORMAL_MAX    8.5f
#define PH_ALCALINO_MIN  8.5f
#define PH_ALCALINO_MAX  9.0f   /* por encima es anomalía */

/* =========================================================
 * MAPA CULTIVO -> ESTADOS DONDE SE CULTIVA (para elegir de dónde
 * tomar la distribución real de pH). Basado en zonas productoras
 * reales reportadas por INIA/FONAIAP.
 * ========================================================= */

typedef struct {
    const char *cultivo;
    const int   idx_estados[4]; /* índices en PH_POR_ESTADO */
    int         n_idx;
} MapaCultivoEstado;

/* maíz: Portuguesa, Barinas, Guárico  [LLO][ZC]
 * arroz: Guárico (SRRG), Portuguesa    [SRRG]
 * sorgo: Guárico, Cojedes, Barinas     [INIA: rinde 7 t/ha Portuguesa/Guárico] */
static const MapaCultivoEstado CULTIVO_ESTADOS[] = {
    { "maiz",  { 0, 2, 1, -1 }, 3 },  /* Portuguesa, Barinas, Guarico */
    { "arroz", { 1, 0, -1, -1 }, 2 }, /* Guarico, Portuguesa          */
    { "sorgo", { 1, 3, 2, -1 }, 3 },  /* Guarico, Cojedes, Barinas    */
};

#define N_MAPA_CULTIVO ((int)(sizeof(CULTIVO_ESTADOS) / sizeof(CULTIVO_ESTADOS[0])))

#endif /* FUENTES_REALES_H */
