# SINA-V — Manual de Usuario

**Sistema de Inteligencia Neuronal Autónoma — Venezuela**

Guía para usar SINA-V: un programa que recomienda si sembrar **maíz, arroz o
sorgo** en un terreno, a partir de sus condiciones.

---

## 1. Qué hace SINA-V

Usted le da a SINA-V las condiciones de un terreno (humedad, temperatura, pH,
etc.) y el programa responde con **una recomendación**:

- **Regar y plantar** — apto, pero conviene regar antes o durante la siembra.
- **Plantar y esperar** — condiciones favorables, no necesita riego inmediato.
- **No apto** — las condiciones no son adecuadas para sembrar ahora.
- **Intervención humana** — los datos parecen no confiables; revise antes de
  actuar.

El programa usa tres "cerebros" distintos, uno para cada cultivo, porque cada
planta tolera condiciones diferentes.

> **Importante:** SINA-V es un proyecto académico. Sus recomendaciones ayudan
> a entender cómo funciona una red neuronal, pero **no sustituyen** el criterio
> de un agrónomo ni mediciones de campo reales.

---

## 2. Antes de empezar

1. Asegúrese de tener el programa compilado (`sina-v`). Si no, pida a quien lo
   instaló que ejecute `make` en la carpeta del proyecto.
2. Ejecute el programa **desde la carpeta principal** del proyecto, para que
   encuentre los datos:
   ```
   ./sina-v
   ```
3. Se abrirá una ventana con el menú principal.

---

## 3. El menú principal

Se puede navegar con el **mouse** o con las teclas **1–6**:

1. **Cargar configuración** — vuelve a leer los parámetros de entrenamiento.
2. **Cargar dataset** — carga los datos de un cultivo y prepara su red.
3. **Entrenar red neuronal** — enseña a la red con los datos.
4. **Ver gráfico de error** — muestra cómo bajó el error al entrenar.
5. **Realizar predicción** — el uso principal: pedir una recomendación.
6. **Generar reporte final** — guarda los resultados en archivos.

En varias pantallas hay un selector **Maíz / Arroz / Sorgo** arriba: elija el
cultivo con el que quiere trabajar.

---

## 4. Paso a paso para obtener una recomendación

### Paso 1 — Cargar el dataset del cultivo
En **"Cargar dataset"**, elija el cultivo (por ejemplo, Maíz) y presione el
botón para cargarlo. Esto también crea la red de ese cultivo.

### Paso 2 — Entrenar la red
Vaya a **"Entrenar red neuronal"** y presione **Entrenar**. Verá:
- una **barra de progreso** avanzando por épocas,
- un **gráfico** con el error de entrenamiento (verde) y de validación (otro
  color) bajando,
- los porcentajes de **acierto** actualizándose en vivo.

Puede **Pausar** y reanudar cuando quiera. Deje que el error se estabilice.

**Controles útiles de entrenamiento:**
- **Velocidad (x1 / x5 / x10 / x25):** entrena más rápido (más épocas por
  instante). Útil si tiene prisa.
- **Early stopping (ON/OFF):** si lo activa, el programa se detiene solo
  cuando la red deja de mejorar, para no "sobre-entrenar".
- **Paciencia:** cuántas épocas espera sin mejora antes de detenerse.
- **Evaluar en TEST:** mide el error con datos que la red nunca vio.
- **Guardar pesos:** guarda lo aprendido para no re-entrenar la próxima vez.

### Paso 3 — Realizar la predicción
Vaya a **"Realizar predicción"**. Elija el cultivo y escriba las 7 variables:

| Campo | Qué poner |
|-------|-----------|
| Humedad del suelo (%) | 0 a 100 |
| Temperatura (°C) | 10 a 45 |
| pH del suelo | 3.5 a 9.5 |
| Hora del día | 0 a 23.99 (ej. 9.5 = 9:30 AM) |
| Tono de color promedio | 0 a 255 (o use el modo imagen) |
| Textura | 0 a 1 (o use el modo imagen) |
| Encharcamiento (%) | 0 a 100 |

Use **Tab** para saltar entre campos. Presione **Predecir** (o Enter).

Aparecerá un panel con las 3 salidas de la red y, en grande, la **decisión**
recomendada con su justificación.

---

## 5. Modo imagen (opcional)

Dos de los campos —**Tono de color** y **Textura**— pueden calcularse desde
una foto del terreno, en vez de escribirlos a mano:

1. En la pantalla de predicción, **arrastre una imagen** (JPG o PNG) del
   terreno hacia la ventana del programa.
2. SINA-V mostrará una miniatura y calculará:
   - **Tono detectado** (qué tan verde es el terreno),
   - **Textura estimada** (qué tan uniforme se ve el suelo).
3. Esos dos campos se rellenan solos. Complete los otros 5 a mano.
4. Presione **Predecir**.

El botón **"Limpiar imagen"** borra la imagen y esos dos campos.

> Las otras 5 variables (humedad, temperatura, pH, hora, encharcamiento) no
> se pueden sacar de una foto: en un sistema real vendrían de sensores.

---

## 6. Ver el gráfico de error

En **"Ver gráfico de error"** se muestra la evolución del error a lo largo del
entrenamiento. Un error que **baja y se aplana** indica que la red aprendió.
Si el error de validación empieza a **subir** mientras el de entrenamiento
sigue bajando, la red se está "sobre-entrenando" (para eso sirve el early
stopping).

---

## 7. Generar el reporte final

En **"Generar reporte final"**, el botón guarda en la carpeta `reports/`:

- `training_log.txt` — estado de las 3 redes: épocas, errores, **porcentajes
  de acierto** y **matriz de confusión** (en qué se equivoca cada red).
- `predictions.txt` — la última predicción realizada.

Estos archivos sirven para documentar su trabajo y comparar ejecuciones.

---

## 8. Preguntas frecuentes

**¿Por qué me dice "intervención humana"?**
Porque las condiciones que ingresó parecen contradictorias o extremas (por
ejemplo, un pH imposible), y el sistema prefiere que una persona revise antes
de decidir.

**¿Puedo confiar en la recomendación para sembrar de verdad?**
No como única fuente. SINA-V es educativo. Las recomendaciones se basan en
reglas y datos de referencia, no en mediciones de su terreno específico.

**Cargué el dataset pero "Predecir" no hace nada.**
Asegúrese de haber cargado el dataset del **mismo cultivo** que seleccionó, y
de haber entrenado la red al menos un poco.

**El programa no encuentra los datos.**
Ejecute `./sina-v` desde la carpeta principal del proyecto (donde están las
carpetas `data/` y `reports/`).

---

## 9. Resumen rápido

```
Cargar dataset → Entrenar → Realizar predicción → (opcional) Reporte
```

Elija cultivo, cargue sus datos, entrene hasta que el error se estabilice,
ingrese las condiciones del terreno (o una foto para 2 de ellas) y lea la
recomendación.
