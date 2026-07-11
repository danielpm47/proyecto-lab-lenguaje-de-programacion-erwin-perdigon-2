# SINA-V — Reporte Final

**Sistema de Inteligencia Neuronal Autónoma — Venezuela**
Red neuronal multicapa en C puro (+ raylib) para decidir la aptitud de un
terreno para sembrar maíz, arroz o sorgo.

---

## 1. Resumen

SINA-V implementa, **desde cero y sin librerías de IA externas**, tres redes
neuronales feedforward independientes (una por cultivo, topología 7→5→3) que,
a partir de 7 variables agronómicas, producen 3 salidas que un motor de
decisión traduce en una de cuatro acciones: *regar y plantar*, *plantar y
esperar*, *no apto* o *intervención humana*.

El proyecto prioriza el **rigor honesto**: las entradas de entrenamiento se
anclan a datos reales publicados de suelos venezolanos, y las limitaciones
(salidas calculadas por regla, no medidas en campo) se declaran de forma
explícita en la documentación y en los reportes que genera el propio sistema.

---

## 2. Objetivos y alcance

**Objetivo general.** Construir un sistema funcional de red neuronal en C que
clasifique la aptitud de un terreno para tres cultivos y que sea comprensible,
depurable y visualizable, sin cajas negras.

**Objetivos específicos alcanzados.**
- Implementar Neurona, Capa y RedNeuronal con memoria 100 % dinámica.
- Forward propagation y backpropagation (SGD, MSE) desde cero.
- Cargar datos desde CSV, normalizar y particionar de forma estratificada.
- Visualizar el entrenamiento en tiempo real (barra de progreso, gráfico de
  error, métricas en vivo).
- Motor de decisión agronómico sobre las 3 salidas.
- Anclar los datos de entrenamiento a fuentes reales venezolanas.
- Métricas de evaluación: exactitud y matriz de confusión.
- Extensiones: entrenamiento acelerado, early stopping, guardar/cargar pesos,
  modo imagen (cálculo de 2 entradas desde una foto).

**Fuera de alcance (declarado).** Calibración con mediciones de campo reales;
las salidas se derivan de reglas deterministas.

---

## 3. Arquitectura de la solución

- **3 redes independientes** (maíz/arroz/sorgo), cada una **7 → 5 → 3**.
- **Activación:** sigmoide (oculta y salida); ReLU y lineal disponibles.
- **Aprendizaje:** descenso de gradiente estocástico + backpropagation; error
  MSE; inicialización Xavier/Glorot.
- **Separación núcleo/interfaz:** `neural_network`, `dataset` y `metricas` no
  dependen de raylib; la interfaz se conecta por *callback*. Esto permite la
  prueba de consola `make test` sin entorno gráfico.

El detalle de estructuras y algoritmos está en `docs/manual_tecnico.md`.

---

## 4. Datos: diseño y honestidad

Cada dataset tiene **670 muestras** (2 010 en total), con dos orígenes
marcados fila por fila:

| Origen      | Cantidad (total) | Qué es |
|-------------|------------------|--------|
| documental  | 1 500 (74.6 %)   | Entradas ancladas a datos reales publicados |
| sintetico   | 510 (25.4 %)     | Refuerza categorías sin fuente (no aptos, anomalías) |

**Anclaje real por variable (documental):**
- `pH`: **distribución poblacional real por estado** — FONAIAP DIVULGA 39
  (1992), resumen de 17 541 análisis rutinarios. Ej.: Portuguesa (N=1685),
  Guárico (N=2363), Barinas (N=1363), Cojedes (N=1547).
- `temperatura`, `humedad`, `encharcamiento`: rangos agronómicos documentados
  (FAO, IRRI, INIA, estudios de zonificación venezolanos).
- `tono_color`, `textura`, `hora_dia`: sintéticos (variables de sensor sin
  fuente documental posible).

**Distribución de categorías** (por cultivo): A (óptimo) 167, B (límite) 175,
C (no apto) 193, D (anomalía) 135. La partición es **70/15/15 estratificada**
por categoría.

**Limitación central declarada.** El anclaje real está en las *entradas*. Las
3 *salidas* (`indice_estres`, `demanda_hidrica`, `anomalia`) se calculan por
regla determinista; no se midieron en campo. Ninguna fila es `campo_real`. Por
tanto, las métricas miden qué tan bien la red **reproduce las reglas**, no su
acierto en un terreno real. (Ver `data/README_DATASET.md`.)

---

## 5. Metodología de entrenamiento y evaluación

- **Partición:** 70 % entrenamiento, 15 % validación, 15 % prueba, estratificada.
- **Hiperparámetros** (`data/config.txt`): tasa de aprendizaje y épocas
  configurables; topología fija.
- **Entrenamiento:** una o varias épocas por frame (modo normal / acelerado),
  con MSE de entrenamiento y validación registrados por época.
- **Early stopping:** detiene si el MSE de validación no mejora durante
  `paciencia` épocas.
- **Métricas:** exactitud de anomalía (0/1), exactitud de decisión (4
  acciones) y matriz de confusión 4×4.

---

## 6. Resultados

> Los valores exactos varían entre ejecuciones (inicialización aleatoria de
> pesos y barajado del split). Los siguientes son **resultados representativos**
> obtenidos con `make test` (300 épocas). Reproduzca los suyos con el mismo
> comando.

| Cultivo | MSE test | Acierto anomalía | Acierto decisión |
|---------|----------|------------------|------------------|
| Maíz    | ~0.012   | ~100 %           | ~91 %            |
| Arroz   | ~0.008   | ~100 %           | ~98 %            |
| Sorgo   | ~0.011   | ~100 %           | ~90 %            |

**Matriz de confusión representativa (maíz, conjunto de test):**

| esperado \ predicho | regar | plantar | no_apto | interv |
|---------------------|-------|---------|---------|--------|
| regar               | 1     | 0       | 0       | 0      |
| plantar             | 0     | 53      | 0       | 0      |
| no_apto             | 0     | 9       | 20      | 0      |
| interv              | 0     | 0       | 0       | 21     |

**Lectura de resultados.**
- El error de entrenamiento baja de forma consistente (~0.11 → ~0.015) y se
  estabiliza; el de validación acompaña sin dispararse.
- La detección de **anomalía** es casi perfecta: la red aprende bien a marcar
  "intervención humana".
- El principal error de decisión es confundir **"no apto"** con **"plantar y
  esperar"** en casos cuyo estrés queda cerca del umbral 0.65. Es un error
  *suave y explicable* (frontera de decisión), no aleatorio.

---

## 7. Discusión

El sistema demuestra que una red mínima (≈50 pesos por cultivo) aprende sin
problema las relaciones del dominio con las muestras disponibles; el cuello de
botella del realismo **no es la cantidad de datos**, sino que las etiquetas de
salida provienen de reglas. Aumentar el número de muestras sintéticas no
mejoraría el acierto en campo: solo haría que la red reprodujera mejor las
mismas reglas.

Un hallazgo de diseño relevante: la acción "no apto" era inicialmente
inalcanzable, porque toda condición de estrés alto también se marcaba como
anomalía (evaluada primero). Se corrigió construyendo muestras de categoría C
con estrés alto **pero lecturas coherentes** (`anomalia = 0`), lo que hizo que
las cuatro acciones fueran representables y que la matriz de confusión se
volviera informativa.

---

## 8. Limitaciones

1. **Salidas por regla, no medidas.** Es la limitación principal (sección 4).
2. **Cobertura geográfica:** Llanos venezolanos (Portuguesa, Barinas, Guárico,
   Cojedes). Otras regiones requieren re-calibración.
3. **Dos entradas sin respaldo documental** (`tono_color`, `textura`): son
   variables de imagen propias del sistema.
4. **Umbrales de decisión de ejemplo:** deben revisarse con criterio agronómico
   antes de cualquier uso fuera del aula.

---

## 8.b Gestión de riesgo (confianza, abstención, costos)

Sobre las decisiones absolutas del motor original se añadieron tres mejoras
estructurales, **sin inventar datos**, para acercar el sistema a un uso
responsable:

- **Confianza y aptitud continuas.** Cada decisión reporta una `aptitud`
  (0–100 %, qué tan apto es el terreno) y una `confianza` (0–100 %, qué tan
  lejos está el caso de los umbrales). Aprovecha la salida continua de la red
  en vez de aplastarla a una etiqueta dura.
- **Abstención por baja confianza.** Cerca de cualquier umbral, el caso es
  *fronterizo*: el sistema NO decide en automático, marca "intervención
  humana" y lo señala como abstención. Convierte los errores que mostraba la
  matriz de confusión (frontera "no apto"/"plantar") en una abstención honesta.
- **Margen conservador (asimetría de costos).** Un estrés apenas por debajo
  del umbral se trata como "no apto", porque un falso "apto" (sembrar en
  terreno malo) es mucho más costoso que un falso "no apto".

> Efecto declarado: el sistema se vuelve **más prudente, no más preciso**.
> Pedirá revisión humana con más frecuencia en casos dudosos, que es el
> comportamiento correcto para minimizar pérdidas en campo. La matriz de
> confusión sobre datos-regla no cambia (mide consistencia con las reglas, no
> seguridad); el beneficio aparece en producción, ante casos reales ambiguos.

---

## 9. Trabajo futuro
- Incorporar datos `campo_real` medidos con sensores, sin mezclarlos con
  sintéticos en el conjunto de prueba (la infraestructura ya lo contempla:
  columna `origen`).
- Calibrar los umbrales del motor de decisión con un agrónomo.
- Afinar el índice de textura del modo imagen con fotografías reales de
  terreno (la constante de normalización es un parámetro ajustable).
- Explorar regularización adicional si, con datos reales, aparece sobreajuste.

---

## 10. Conclusión

SINA-V cumple el objetivo académico: es una red neuronal funcional,
construida desde cero en C, entrenable y visualizable, con un motor de decisión
coherente y un conjunto de datos cuyas entradas se anclan a fuentes reales
venezolanas. Su mayor valor no es un porcentaje de acierto alto —que, medido
contra reglas, sería engañoso— sino la **transparencia** con que separa lo que
es dato real, lo que es supuesto documentado y lo que es limitación. Esa
honestidad metodológica es lo que lo deja preparado para, en el futuro,
incorporar mediciones de campo y dar el salto hacia un uso real.

---

## Anexos

- **Manual técnico:** `docs/manual_tecnico.md`
- **Manual de usuario:** `docs/manual_usuario.md`
- **Documentación del dataset:** `data/README_DATASET.md`
- **Reproducir métricas:** `make test`
- **Regenerar datos:** `make gen`
