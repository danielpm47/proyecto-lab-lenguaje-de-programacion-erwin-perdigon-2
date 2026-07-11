# SINA-V — Sistema de Inteligencia Neuronal Autónoma (Venezuela)

Sistema en **C puro + raylib** que decide si es apto sembrar **maíz, arroz
o sorgo** en un terreno, a partir de 7 variables agronómicas. Usa **tres
redes neuronales independientes** (una por cultivo), implementadas desde
cero, sin librerías de inteligencia artificial externas.

> Proyecto académico. Los datos de entrenamiento son **documentales +
> sintéticos** (1500 documental + 510 sintético; ver
> `data/README_DATASET.md`). En los documentales, las **entradas** se anclan
> a datos reales publicados de suelos venezolanos (pH: distribución
> poblacional real por estado, FONAIAP 1992; temp/humedad/encharcamiento:
> rangos FAO/INIA). Las **3 salidas** se calculan por regla determinista, no
> se midieron en campo: el sistema valida la arquitectura y el flujo de la
> red, y deja el camino listo para datos `campo_real` futuros, pero **no**
> sustituye la calibración con mediciones de campo.

---

## 1. Arquitectura

- **3 redes independientes**, una por cultivo, cada una con topología
  **7 → 5 → 3** (7 entradas, 5 neuronas ocultas, 3 salidas).
- **7 entradas** (normalizadas a `[0,1]`): `humedad_suelo`, `temperatura`,
  `pH`, `hora_dia`, `tono_color_promedio`, `textura`, `encharcamiento_pct`.
- **3 salidas**: `indice_estres` (float `[0,1]`), `demanda_hidrica`
  (float `[0,1]`) y `anomalia` (probabilidad `[0,1]`; el dataset la trae
  como `0/1`).
- **Motor de decisión** cruza las 3 salidas con umbrales agronómicos y
  produce una de 4 acciones: `regar y plantar`, `plantar y esperar`,
  `no apto`, `intervención humana`.

### Activación y aprendizaje

- Activación **sigmoide** en capa oculta y de salida (la salida queda
  naturalmente en `[0,1]`, que es justo el rango de las 3 salidas).
- Inicialización de pesos tipo **Xavier/Glorot** (`±1/√n_entradas`).
- Entrenamiento por **descenso de gradiente estocástico** (1 muestra a la
  vez) con **backpropagation** clásico; error medido como **MSE**.
- También está implementada **ReLU** y activación **lineal** como
  extensiones (ver `TipoActivacion` en `neural_network.h`).

---

## 2. Estructura de carpetas

```
SINA-V/
├── src/
│   ├── main.c               Punto de entrada (arma ventana + ciclo)
│   ├── neural_network.c/.h  Núcleo: Neurona, Capa, RedNeuronal, forward/back
│   ├── dataset.c/.h         Carga CSV, normaliza, particiona (estratificado)
│   ├── interface.c/.h       Pantallas raylib + motor de decisión agronómico
│   └── generate_dataset.c   Generador de los CSV (ya ejecutado)
├── data/
│   ├── config.txt           Hiperparámetros de entrenamiento
│   ├── dataset_maiz.csv      600 muestras
│   ├── dataset_arroz.csv     600 muestras
│   ├── dataset_sorgo.csv     600 muestras
│   ├── normalizacion.csv     Rangos min/max por variable
│   └── README_DATASET.md     Documentación del dataset y sus fuentes
├── reports/
│   ├── training_log.txt      Resumen de entrenamiento (ejemplo incluido)
│   ├── predictions.txt        Registro de predicciones (se crea al predecir)
│   └── pesos_<cultivo>.txt    Pesos entrenados guardados (ejemplos incluidos)
├── tests/
│   └── test_core.c          Prueba de consola del núcleo (sin raylib)
├── Makefile
└── README.md
```

---

## 3. Compilar y ejecutar

### Requisitos

- `gcc` (o `clang`)
- **raylib 5.x**

### Opción A — raylib instalado en el sistema

```bash
make
./sina-v
```

(El `Makefile` usa `pkg-config` para encontrar raylib.)

### Opción B — raylib compilado a mano

Si compilaste raylib en, por ejemplo, `../raylib`:

```bash
make RAYLIB_PATH=../raylib/src
./sina-v
```

`RAYLIB_PATH` debe contener `raylib.h`. El `Makefile` busca `libraylib.a`
en esa carpeta y en las subcarpetas típicas de build de CMake.

> **Importante:** ejecutar `./sina-v` desde la **raíz** del proyecto
> (junto a `data/`, `reports/`, `docs/`), porque las rutas a los CSV y a
> los reportes son relativas.

### Otros objetivos del Makefile

```bash
make run     # compila y ejecuta la app gráfica
make test    # compila y corre la prueba de consola del núcleo (sin GUI)
make clean   # borra binarios y objetos
```

---

## 4. Uso de la aplicación

Menú principal (también navegable con teclas `1`–`6`):

1. **Cargar configuración** — relee `data/config.txt`
   (`TASA_APRENDIZAJE`, `EPOCAS`). La topología 7→5→3 es fija.
2. **Cargar dataset** — carga el CSV del cultivo, lo normaliza, lo
   particiona **70/15/15 estratificado por categoría A/B/C/D** e
   inicializa su red.
3. **Entrenar red neuronal** — entrena **una época por frame**, con
   **barra de progreso** y **gráfico de error** (train vs. validación)
   en vivo. Permite pausar/reanudar, reiniciar, evaluar en test y
   guardar pesos.
4. **Ver gráfico de error** — gráfico del MSE acumulado por época.
5. **Realizar predicción** — se ingresan las 7 variables; el sistema
   normaliza, ejecuta la red del cultivo seleccionado y aplica el motor
   de decisión, mostrando la acción recomendada y su justificación.
   **Modo imagen:** se puede *arrastrar una imagen* del terreno a la
   ventana; SINA-V calcula 2 de las 7 entradas — `tono_color_promedio`
   (media del canal verde) y `textura` (índice de uniformidad, 1 = suelo
   homogéneo) — y rellena esos campos. Las otras 5 se ingresan a mano
   (en un despliegue real vendrían de sensores).
6. **Generar reporte final** — escribe `reports/training_log.txt` y
   `reports/predictions.txt`.

El selector de cultivo (Maíz / Arroz / Sorgo) elige **cuál de las 3 redes
independientes** se usa.

---

## 5. Motor de decisión (umbrales)

Definidos en `interface.c` (`SINA_UMBRAL_*`). Orden de evaluación:

1. `prob_anomalia ≥ 0.50` → **intervención humana** (dato no confiable).
2. `indice_estres ≥ 0.65` → **no apto**.
3. `demanda_hidrica ≥ 0.50` → **regar y plantar**.
4. en otro caso → **plantar y esperar**.

> Estos umbrales son **valores de ejemplo** razonables para un trabajo
> académico, **no** una calibración validada con datos de campo. Deben
> revisarse con el equipo docente contra las fuentes FAO / IRRI / INIA
> citadas en `data/README_DATASET.md`.

---

## 6. División del trabajo (referencia del enunciado)

- **Estudiante 1 — núcleo matemático:** `neural_network.c/.h` (forward,
  backprop, cálculo de error, actualización de pesos) y `dataset.c/.h`
  (normalización y partición).
- **Estudiante 2 — interfaz, archivos y control:** `interface.c/.h`
  (pantallas, menú, lectura de configuración, gráficos, reportes) y
  `main.c` (integración).

El núcleo (`dataset`, `neural_network`) **no depende de raylib**; la
interfaz se comunica con el entrenamiento mediante un *callback* de
progreso. Esto mantiene separados el modelo matemático y la presentación.

---

## 7. Notas técnicas

- Memoria 100% dinámica (`malloc`/`realloc`/`free`); sin arreglos
  estáticos de tamaño fijo para muestras, capas, neuronas ni pesos.
- La partición es **estratificada**: cada split (train/val/test) conserva
  proporciones similares de las categorías A/B/C/D.
- Para arroz, el **encharcamiento alto es normal** y por sí solo no marca
  anomalía (coherente con cómo se generó el dataset).
- Los pesos entrenados se pueden **guardar y recargar**
  (`guardar_pesos` / `cargar_pesos`) en un formato de texto propio,
  legible y fácil de depurar.
