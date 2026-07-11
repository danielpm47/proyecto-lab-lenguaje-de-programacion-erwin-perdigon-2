# SINA-V — Manual Técnico

**Sistema de Inteligencia Neuronal Autónoma — Venezuela**
Red neuronal multicapa en C puro + raylib para decidir la aptitud de un
terreno para sembrar **maíz, arroz o sorgo** a partir de 7 variables
agronómicas.

---

## 1. Objetivo del sistema

SINA-V decide, para un terreno descrito por 7 variables, cuál de **cuatro
acciones** recomendar: *regar y plantar*, *plantar y esperar*, *no apto* o
*intervención humana*. Lo hace con **tres redes neuronales independientes**
(una por cultivo), implementadas desde cero sin librerías de inteligencia
artificial externas.

El sistema es **académico**: valida la arquitectura y el flujo de una red
neuronal real. Su rigor está en las *entradas* (ancladas a datos reales
publicados de suelos venezolanos) y en la *transparencia* sobre sus
limitaciones (las salidas se calculan por regla; ver sección 9).

---

## 2. Arquitectura general

```
           ┌─────────────┐   ┌─────────────┐   ┌─────────────┐
           │  RED MAÍZ   │   │  RED ARROZ  │   │  RED SORGO  │
           │   7→5→3     │   │   7→5→3     │   │   7→5→3     │
           └─────────────┘   └─────────────┘   └─────────────┘
                  ▲                 ▲                 ▲
                  └─────────────────┴─────────────────┘
                          selector de cultivo
                                  ▲
   7 entradas normalizadas ───────┘
   (humedad, temp, pH, hora, tono_color, textura, encharcamiento)

   3 salidas de la red ──► MOTOR DE DECISIÓN ──► 1 de 4 acciones
   (indice_estres, demanda_hidrica, prob_anomalia)
```

- **Tres redes independientes**, una por cultivo. Cada una es una red
  feedforward con topología **fija 7 → 5 → 3** (7 entradas, 5 neuronas en
  capa oculta, 3 salidas).
- **Activación:** sigmoide en la capa oculta y en la de salida (la salida
  queda naturalmente en `(0,1)`, que es el rango de las 3 salidas).
  También están implementadas ReLU y lineal como extensiones.
- **Aprendizaje:** descenso de gradiente estocástico (1 muestra a la vez)
  con backpropagation clásico; error medido como **MSE**.
- **Inicialización de pesos:** Xavier/Glorot simplificada
  (`±1/√n_entradas`).

### Separación de responsabilidades

El núcleo matemático (`neural_network`, `dataset`, `metricas`) **no depende
de raylib**. La interfaz (`interface`) se comunica con el entrenamiento
mediante un *callback de progreso*. Esto refleja la división de trabajo del
enunciado (Estudiante 1: núcleo; Estudiante 2: interfaz) y permite probar el
núcleo por consola sin abrir la ventana gráfica.

---

## 3. Estructura de archivos

```
SINA-V/
├── src/
│   ├── main.c               Punto de entrada (ventana + ciclo raylib)
│   ├── neural_network.c/.h  Neurona, Capa, RedNeuronal; forward/backprop
│   ├── dataset.c/.h         Carga CSV, normaliza, particiona (estratificado)
│   ├── metricas.c/.h        Exactitud (anomalía y decisión) + matriz confusión
│   ├── interface.c/.h       Pantallas raylib + motor de decisión + modo imagen
│   ├── generate_dataset.c   Generador de los CSV (documental + sintético)
│   └── fuentes_reales.h     Distribuciones/rangos reales (FONAIAP, FAO, INIA)
├── data/
│   ├── config.txt           Hiperparámetros (tasa de aprendizaje, épocas)
│   ├── dataset_maiz.csv      670 muestras (500 documental + 170 sintético)
│   ├── dataset_arroz.csv     670 muestras
│   ├── dataset_sorgo.csv     670 muestras
│   ├── normalizacion.csv     Rangos min/max por variable
│   └── README_DATASET.md     Documentación del dataset y sus fuentes
├── reports/                 Salidas de entrenamiento, predicción y pesos
├── tests/test_core.c        Prueba de consola del núcleo (sin GUI)
├── docs/                    Manuales y reporte
├── Makefile
└── README.md
```

---

## 4. Estructuras de datos

### Neurona (`neural_network.h`)
```c
typedef struct {
    double *pesos;     // arreglo dinámico, 1 peso por entrada
    int     num_pesos;
    double  bias;
    double  neta;      // suma ponderada + bias, antes de activar (cache)
    double  salida;    // activación(neta)
    double  delta;     // gradiente local (backpropagation)
} Neurona;
```

### Capa y RedNeuronal
Una `Capa` es un arreglo dinámico de `Neurona` más su función de activación.
Una `RedNeuronal` es un arreglo de `Capa` más la tasa de aprendizaje, la
caché de la última entrada y el historial de error por época (crece con
`realloc`).

### Muestra (`dataset.h`)
```c
typedef struct {
    int   id; char cultivo[16];
    float inputs_raw[7];   // valores crudos del CSV
    float inputs[7];       // normalizados a [0,1] — entran a la red
    float outputs[3];      // salidas esperadas (etiquetas)
    char  origen[16];      // "sintetico" / "documental" / "campo_real"
    char  categoria;       // 'A' 'B' 'C' 'D'
    char  notas[...];
} Muestra;
```

Toda la memoria es **dinámica** (`malloc`/`realloc`/`free`); no hay arreglos
estáticos de tamaño fijo para muestras, capas, neuronas ni pesos.

---

## 5. Las 7 entradas y las 3 salidas

| # | Entrada               | Rango crudo    | Fuente del valor |
|---|-----------------------|----------------|------------------|
| 0 | humedad_suelo         | 0–100 %        | sensor           |
| 1 | temperatura           | 10–45 °C       | sensor           |
| 2 | pH                    | 3.5–9.5        | sensor           |
| 3 | hora_dia              | 0–23.99        | reloj            |
| 4 | tono_color_promedio   | 0–255          | **imagen**       |
| 5 | textura               | 0–1            | **imagen**       |
| 6 | encharcamiento_pct    | 0–100 %        | sensor/imagen    |

| # | Salida          | Rango | Significado |
|---|-----------------|-------|-------------|
| 0 | indice_estres   | 0–1   | estrés hídrico/edáfico (0 = sin estrés) |
| 1 | demanda_hidrica | 0–1   | necesidad de riego (0 = no necesita) |
| 2 | anomalia        | 0–1   | probabilidad de lectura no confiable |

La normalización usa siempre `data/normalizacion.csv`:
`valor_norm = (valor_crudo − min) / (max − min)`.

---

## 6. Flujo de forward y backpropagation

**Forward** (`forward_propagation`): para cada capa, cada neurona calcula
`neta = bias + Σ(peso·entrada)` y `salida = activar(neta)`; la entrada de la
primera capa es el vector normalizado (cacheado), y la de las siguientes es
la salida de la capa anterior.

**Backpropagation** (`backpropagation`):
1. Capa de salida: `delta = (salida − esperado) · f'(neta)`; se acumula el
   error cuadrático → MSE de la muestra.
2. Capas ocultas (de atrás hacia adelante):
   `delta = (Σ delta_siguiente · peso) · f'(neta)`.
3. Actualización: `peso −= η · delta · entrada`; `bias −= η · delta`.

Para la sigmoide, `f'(neta) = salida·(1 − salida)` (se reutiliza la salida ya
calculada, evitando recomputar `exp`).

---

## 7. Motor de decisión

Definido en `interface.c` (`sina_decidir_accion`). Cruza las 3 salidas con
umbrales y evalúa **en este orden**:

1. `prob_anomalia ≥ 0.50` → **intervención humana** (dato no confiable).
2. `indice_estres ≥ 0.65` → **no apto**.
3. `demanda_hidrica ≥ 0.50` → **regar y plantar**.
4. en otro caso → **plantar y esperar**.

> El orden importa: la anomalía se evalúa primero porque un dato no confiable
> invalida cualquier otra conclusión. Por eso las muestras "no apto" del
> dataset se construyen con estrés alto **pero** `anomalia = 0` (ver
> `data/README_DATASET.md`, sección 6), para que esa acción sea alcanzable.

Los umbrales (`SINA_UMBRAL_*`) son **valores de ejemplo razonables** para un
trabajo académico, no una calibración validada con datos de campo.

### Gestión de riesgo: confianza, abstención y costos

El motor no solo emite una etiqueta; también calcula:

- **`aptitud` (0–1):** `1 − max(indice_estres, prob_anomalia)`. Lectura
  continua de qué tan apto es el terreno, independiente de la etiqueta.
- **`confianza` (0–1):** crece con la distancia del caso a los umbrales de
  decisión. Un caso justo sobre el umbral tiene confianza ~0.5.
- **`abstiene` (bool):** si la confianza cae por debajo de
  `SINA_CONFIANZA_MINIMA` o el caso está dentro de `SINA_MARGEN_CONSERVADOR`
  de un umbral, el sistema devuelve "intervención humana" en lugar de
  arriesgar una etiqueta dura.

Además, un estrés **apenas por debajo** del umbral se trata como "no apto"
(asimetría de costos: un falso "apto" cuesta la siembra). El resultado es un
sistema **más prudente**: pide revisión humana con más frecuencia en casos
ambiguos. Estos parámetros están centralizados como `#define` en `interface.c`
para facilitar su ajuste con un agrónomo.

---

## 8. Métricas de evaluación (`metricas.c`)

Sobre cualquier conjunto (validación o test), sin modificar la red:

- **Exactitud de anomalía (0/1):** binariza la salida de anomalía con umbral
  0.50 y la compara con la etiqueta.
- **Exactitud de decisión (4 acciones):** corre el motor de decisión sobre
  las salidas *predichas* y sobre las *esperadas*, y compara la acción.
- **Matriz de confusión 4×4:** filas = acción esperada, columnas = predicha.
  Revela en qué se equivoca la red (p. ej. confundir "no apto" con "plantar
  y esperar" cerca del umbral de estrés).

El módulo recibe el motor de decisión como *callback* (`FnDecision`), de modo
que no depende de la interfaz y puede probarse por consola (`make test`).

### Entrenamiento: control fino

- **Entrenamiento acelerado:** varias épocas por frame (x1 / x5 / x10 / x25),
  para no esperar en datasets/épocas grandes.
- **Early stopping:** detiene el entrenamiento cuando el MSE de validación no
  mejora durante `paciencia` épocas (evita sobreajuste). Registra la época
  del mejor MSE.
- **Guardar/cargar pesos:** formato de texto propio, legible y depurable
  (`guardar_pesos` / `cargar_pesos`).

---

## 9. Datos: documental + sintético (y sus límites)

Los datasets combinan dos orígenes, marcados fila por fila:

- **documental (1500):** entradas ancladas a datos reales publicados. El
  `pH` reproduce la **distribución poblacional real por estado** (FONAIAP
  DIVULGA 39, 1992; 17 541 análisis). Temperatura, humedad y encharcamiento
  usan rangos agronómicos documentados (FAO/IRRI/INIA). `tono_color`,
  `textura` y `hora_dia` son sintéticos (variables de sensor sin fuente).
- **sintetico (510):** refuerza las categorías que ninguna fuente documenta
  (no aptos extremos y anomalías).

**Limitación de rigor declarada:** el anclaje real está en las *entradas*.
Las 3 *salidas* se calculan por regla determinista, no se midieron en campo.
Por tanto, una exactitud alta valida que la red aprende las reglas, **no** que
acierta en un terreno real. Ninguna fila es `campo_real`; ese origen queda
reservado para mediciones de sensor futuras.

Detalle completo en `data/README_DATASET.md`.

---

## 10. Modo imagen

En la pantalla de predicción se puede arrastrar una imagen del terreno. El
sistema calcula 2 de las 7 entradas:

- **tono_color_promedio:** media del canal verde de la imagen (0–255).
- **textura:** índice de uniformidad `1 − (desv_std_luminancia / 128)`,
  acotado a `[0,1]`. Suelo homogéneo → textura alta; suelo con grumos,
  piedras o sombras → textura baja.

La constante de normalización (128) puede ajustarse en `interface.c`
(`img_procesar_archivo`) si las fotos reales dan texturas concentradas en un
rango muy estrecho. Las otras 5 entradas se ingresan a mano.

---

## 11. Compilación

Requisitos: `gcc` (o `clang`) y **raylib 5.x**.

```bash
make            # compila ./sina-v (usa pkg-config para raylib)
make run        # compila y ejecuta
make test       # prueba de consola del núcleo (sin GUI): entrena y
                # muestra métricas + matriz de confusión de los 3 cultivos
make gen        # regenera los datasets (documental + sintético)
make clean      # borra binarios y objetos
```

Si raylib está compilado a mano: `make RAYLIB_PATH=../raylib/src`.

Ejecutar `./sina-v` desde la **raíz** del proyecto (las rutas a `data/` y
`reports/` son relativas).

---

## 12. Manejo de memoria

- Toda estructura dinámica se libera: `liberar_red`, `dataset_free`,
  `dataset_split_free`, historiales, y la textura del modo imagen
  (`interface_liberar`).
- El *caller* es responsable de liberar cualquier `RedNeuronal` creada con
  `inicializar_red` o `cargar_pesos`.
- El generador y el núcleo compilan sin advertencias con `-Wall -Wextra`.
