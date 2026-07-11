# SINA-V — Documentación del Dataset Sintético

## 1. Descripción general

Este directorio contiene los datasets de entrenamiento y evaluación para el
sistema SINA-V (Sistema de Inteligencia Neuronal Autónoma — Venezuela).

Cada archivo CSV corresponde a uno de los tres cultivos evaluados:

| Archivo              | Cultivo          | Muestras | Documental | Sintético |
|----------------------|------------------|----------|------------|-----------|
| `dataset_maiz.csv`   | Maíz (Zea mays)  | 670      | 500        | 170       |
| `dataset_arroz.csv`  | Arroz (Oryza sativa) | 670  | 500        | 170       |
| `dataset_sorgo.csv`  | Sorgo (Sorghum bicolor) | 670 | 500     | 170       |

**Total: 2 010 muestras (1 500 documental + 510 sintético).**

---

## 2. Origen de los datos

El dataset tiene **dos tipos de origen**, marcados fila por fila en la columna
`origen`. Ninguna fila se etiqueta como `campo_real`: **no existen mediciones
individuales de campo** en este dataset (ver sección 2.3).

### 2.1 `origen = documental` (1 500 muestras, 74.6%)

Muestras cuyas variables de entrada se **anclan a datos reales publicados** de
suelos venezolanos. El nivel de anclaje **no es igual para todas las variables**,
y esto se declara explícitamente en la columna `notas` de cada fila:

| Variable            | Nivel de anclaje                                             | Fuente |
|---------------------|-------------------------------------------------------------|--------|
| `pH`                | **Distribución poblacional real** por estado (% por banda)  | FONAIAP DIVULGA 39 (1992), 17 541 análisis reales |
| `temperatura`       | Rango agroclimático real por región/cultivo                 | FAO / INIA / estudios de zonificación |
| `humedad_suelo`     | Rango agronómico documentado por cultivo                    | FAO / IRRI / INIA |
| `encharcamiento_pct`| Régimen hídrico documentado (arroz bajo inundación en SRRG) | IRRI / estudio SRRG Guárico |
| `tono_color_promedio` | **Sintético** — variable de sensor de imagen, sin fuente  | (generado) |
| `textura`           | **Sintético** — índice de imagen, sin fuente documental     | (generado) |
| `hora_dia`          | **Sintético** — no aplica a datos de suelo publicados        | (generado) |

**Qué significa "distribución poblacional real" para el pH:** al generar las
muestras documentales de un cultivo, se elige un estado productor real (p. ej.
Guárico para arroz) y el pH se sortea respetando el **porcentaje real** de
muestras que cayó en cada banda (ácido / normal / alcalino) según FONAIAP. Así,
la *distribución* de pH del bloque documental reproduce la medida en campo,
aunque cada fila individual no sea una parcela concreta.

### 2.2 `origen = sintetico` (510 muestras, 25.4%)

Muestras generadas libremente dentro de los rangos agronómicos. Se conservan
sobre todo para las categorías que **ninguna fuente documental respalda**:
condiciones no aptas extremas (C) y anomalías/contradicciones de sensor (D).
Ninguna publicación reporta "suelos donde el cultivo fracasó" ni "fallos de
sensor", así que esos casos se construyen sintéticamente, a propósito.

### Fuentes de los rangos y distribuciones

- **FONAIAP DIVULGA No. 39 (1992).** *Características de acidez de los suelos
  venezolanos, vista a través de los resúmenes de análisis rutinarios.*
  (Distribución real de pH por estado — ancla principal.)
- **FAO (1992).** *Maize in Human Nutrition.* FAO Food and Nutrition Series No. 25.
- **FAO (1995).** *Sorghum and millets in human and animal nutrition.* FAO.
- **IRRI — International Rice Research Institute.** Rice Agronomy Factsheets.
- **INIA Venezuela** — Manuales de manejo de cultivos (Llanos venezolanos).
- **Olivares B. et al. (2018).** *Zonificación agroclimática del cultivo de maíz…
  Carabobo.* Rev. Univ. de Geografía 27(2).
- **Estudio SRRG Guárico** (ve.scielo.org, S0002-192X2013000200006) — arroz bajo
  inundación en el Sistema de Riego del Río Guárico.

### 2.3 Limitación declarada (leer antes de presentar resultados)

> **1. El anclaje real está en las ENTRADAS, no en las SALIDAS.** Las tres
> salidas (`indice_estres`, `demanda_hidrica`, `anomalia`) se calculan con
> **reglas deterministas** (ver sección 6), no se midieron en campo. Por tanto,
> cualquier métrica de "precisión" se mide contra etiquetas generadas por regla:
> valida que la red aprende las reglas, **no** que acierta en un campo real.
>
> **2. Datos documentales ≠ mediciones de campo.** El pH reproduce una
> distribución real, pero cada fila no es una parcela medida. `temperatura`,
> `humedad` y `encharcamiento` usan rangos documentados, no distribuciones
> poblacionales. `tono_color`, `textura` y `hora_dia` son sintéticos.
>
> **3. Cobertura geográfica.** Llanos venezolanos (Portuguesa, Barinas, Guárico,
> Cojedes). Otras regiones requieren re-calibración.
>
> **4. Camino a datos reales de campo.** Cuando se midan con sensores, se añaden
> con `origen = campo_real` (ver sección 9) y **no** se mezclan con sintético en
> el split de test.

---

## 3. Estructura de columnas

```
id, cultivo,
humedad_suelo, temperatura, pH, hora_dia,
tono_color_promedio, textura, encharcamiento_pct,
indice_estres, demanda_hidrica, anomalia,
origen, notas
```

### Entradas de la red (7 columnas)

| Columna               | Tipo  | Rango crudo     | Descripción                                      |
|-----------------------|-------|-----------------|--------------------------------------------------|
| `humedad_suelo`       | float | 0.0 – 100.0 %   | Humedad volumétrica del suelo                    |
| `temperatura`         | float | 10.0 – 45.0 °C  | Temperatura ambiente o superficial               |
| `pH`                  | float | 3.5 – 9.5       | pH potenciométrico del suelo                     |
| `hora_dia`            | float | 0.0 – 23.99     | Hora decimal (9.5 = 09:30 AM)                    |
| `tono_color_promedio` | float | 0 – 255         | Canal verde promedio de imagen del suelo         |
| `textura`             | float | 0.0 – 1.0       | Índice de uniformidad de imagen (0=heterogéneo)  |
| `encharcamiento_pct`  | float | 0.0 – 100.0 %   | Porcentaje del área con encharcamiento visible   |

### Salidas esperadas de la red (3 columnas)

| Columna           | Tipo  | Rango    | Descripción                                              |
|-------------------|-------|----------|----------------------------------------------------------|
| `indice_estres`   | float | 0.0–1.0  | Nivel de estrés hídrico/edáfico (0=sin estrés)          |
| `demanda_hidrica` | float | 0.0–1.0  | Necesidad de riego normalizada (0=no necesita)          |
| `anomalia`        | int   | 0 / 1    | 0=condición normal, 1=anomalía o contradicción detectada |

### Metadatos

| Columna   | Tipo   | Valores posibles                          |
|-----------|--------|-------------------------------------------|
| `origen`  | string | `sintetico` / `documental` / `campo_real` |
| `notas`   | string | Categoría generadora + fuente             |

---

## 4. Distribución de categorías

La distribución de categorías se aplica **por separado a cada origen**, a
propósito: el bloque documental concentra las condiciones que las fuentes reales
sí respaldan (óptimas y límite), y el bloque sintético refuerza las que no
(no aptas y anomalías). Cifras **por cultivo**:

| Cat | Nombre               | Documental | Sintético | Total | Descripción                                       |
|-----|----------------------|------------|-----------|-------|---------------------------------------------------|
| A   | Condiciones óptimas  | 150        | 17        | 167   | Todos los parámetros en rango óptimo documentado  |
| B   | Condiciones límite   | 150        | 25        | 175   | Al menos 1 parámetro en zona de estrés tolerable  |
| C   | Condiciones no aptas | 125        | 68        | 193   | Al menos 1 parámetro fuera del límite tolerable   |
| D   | Anomalías            | 75         | 60        | 135   | Contradicciones físicas o estrés compuesto crítico |
| —   | **Total**            | **500**    | **170**   | **670** |                                                  |

> El split de entrenamiento debe seguir siendo **estratificado por categoría**
> (A/B/C/D). Además, para no contaminar la evaluación, conviene que el split de
> test no mezcle `documental` con `sintetico` de forma opaca: la partición
> estratificada del proyecto conserva proporciones por categoría; si más adelante
> entran datos `campo_real`, esos van en un test aparte (ver sección 9).

---

## 5. Rangos agronómicos utilizados

### MAÍZ (Zea mays)
*Fuente: FAO 1992, INIA Venezuela, CIMMYT*

| Parámetro      | Óptimo          | Límite tolerable   |
|----------------|-----------------|-------------------|
| Humedad suelo  | 50 – 80 %       | 30 – 95 %         |
| Temperatura    | 20 – 30 °C      | 15 – 38 °C        |
| pH             | 5.8 – 7.0       | 5.0 – 8.0         |
| Encharcamiento | 0 – 5 %         | 0 – 15 %          |

### ARROZ (Oryza sativa)
*Fuente: IRRI, FAO, INIA Venezuela*

| Parámetro      | Óptimo          | Límite tolerable   |
|----------------|-----------------|-------------------|
| Humedad suelo  | 70 – 100 %      | 50 – 100 %        |
| Temperatura    | 22 – 32 °C      | 16 – 40 °C        |
| pH             | 5.5 – 7.0       | 4.5 – 8.0         |
| Encharcamiento | 20 – 100 %      | 5 – 100 %         |

> **Nota crítica:** Para arroz, el encharcamiento es NORMAL y esperado.
> Un valor alto de encharcamiento NO activa la salida `anomalia=1`.

### SORGO (Sorghum bicolor)
*Fuente: FAO 1995, INIA Venezuela, FONAIAP*

| Parámetro      | Óptimo          | Límite tolerable   |
|----------------|-----------------|-------------------|
| Humedad suelo  | 35 – 70 %       | 20 – 85 %         |
| Temperatura    | 25 – 35 °C      | 18 – 42 °C        |
| pH             | 5.5 – 7.5       | 5.0 – 8.5         |
| Encharcamiento | 0 – 5 %         | 0 – 10 %          |

---

## 6. Cómo se calcularon las salidas

Las salidas **no son aleatorias**. Se derivan de reglas deterministas:

### `indice_estres`
Promedio ponderado de 4 componentes de estrés:
- Estrés por humedad (peso 35%): desviación del rango óptimo
- Estrés por temperatura (peso 30%)
- Estrés por pH (peso 20%)
- Estrés por encharcamiento (peso 15%)

Cada componente se normaliza a [0, 1] antes de combinar.

### `demanda_hidrica`
- Si humedad ≥ óptimo mínimo: demanda baja (0.0 – 0.2)
- Si humedad < óptimo mínimo: demanda proporcional al déficit (0.2 – 1.0)
- En anomalías: valor aleatorio (condición incierta)

### `anomalia`
Se marca como 1 si se cumple alguna de estas condiciones:
- Categoría D (generada como anomalía explícita)
- Humedad > 90% pero encharcamiento < 2% (contradicción sensor)
- Temperatura > 36°C a las 2-4 AM (imposible físicamente)
- pH < 3.8 o pH > 9.0 (incompatible con vida vegetal)
- Temperatura ≥ 95% del límite máximo Y humedad ≤ 105% del límite mínimo
  simultáneamente (estrés compuesto crítico)

### Categoría C — condiciones "no aptas" (diseño intencional)

Para que la acción final **"no apto"** sea alcanzable, la categoría C se
construye con **estrés alto (≥ 0.66) pero lecturas coherentes** (`anomalia=0`).
Esto es necesario porque el motor de decisión evalúa la anomalía **antes** que
el estrés: si una muestra de suelo malo también fuera anomalía, siempre saldría
"intervención humana" y "no apto" nunca aparecería. La categoría C combina 2-3
ejes de estrés **sin** cruzar ninguna regla de anomalía, representando suelos
genuinamente malos pero medidos correctamente (p. ej. anegamiento con pH muy
ácido en maíz/sorgo, o humedad insuficiente con pH extremo en arroz).

### Mapa categoría → acción esperada del motor de decisión

| Categoría | Acción esperada típica          | Por qué |
|-----------|---------------------------------|---------|
| A         | plantar y esperar / regar       | estrés bajo, sin anomalía |
| B         | plantar y esperar / regar       | estrés tolerable |
| C         | **no apto**                     | estrés alto, coherente (anomalia=0) |
| D         | **intervención humana**         | anomalía / contradicción de sensor |

> Verificable: `make test` imprime la **matriz de confusión** de las 4 acciones
> por cultivo, mostrando en qué se equivoca la red (típicamente confunde
> "no apto" con "plantar y esperar" en casos cerca del umbral de estrés).

---

## 7. Normalización antes de entrenar

Usar **siempre** los valores de `normalizacion.csv`:

```
valor_norm = (valor_crudo - min_norm) / (max_norm - min_norm)
```

El archivo `normalizacion.csv` contiene los rangos exactos para cada variable.

---

## 8. Uso sugerido en el proyecto

```
Entrenamiento : 70% de cada dataset (420 muestras)
Validación    : 15% de cada dataset (90 muestras)
Prueba final  : 15% de cada dataset (90 muestras)
```

La división debe ser **estratificada por categoría** para que cada split
contenga proporciones similares de A/B/C/D.

---

## 9. Extensión futura (campo_real)

Cuando se obtengan datos reales de campo, agregarlos al CSV con:
- `origen = campo_real`
- `notas` describiendo la localidad, fecha y metodología de medición

No mezclar datos sintéticos y reales en el mismo split de prueba.
