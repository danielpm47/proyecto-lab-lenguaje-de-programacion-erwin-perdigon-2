/*
 * SINA-V — main.c
 * Punto de entrada del programa. Integra dataset.h, neural_network.h
 * e interface.h: crea la ventana de raylib, inicializa el estado de
 * la aplicación y corre el ciclo principal (1 frame = 1 actualización
 * + 1 dibujo de la pantalla actual).
 *
 * Toda la lógica de pantallas, carga de datos y entrenamiento vive en
 * interface.c; este archivo solo arma el ciclo de vida de la app.
 *
 * IMPORTANTE: se asume que el ejecutable corre desde la raíz del
 * proyecto SINA-V/ (junto a data/, reports/, docs/), ya que las
 * rutas relativas (data/dataset_maiz.csv, reports/training_log.txt,
 * etc.) se definen así en interface.h.
 */

#include "raylib.h"
#include "dataset.h"
#include "neural_network.h"
#include "interface.h"

int main(void) {
    InitWindow(SINA_ANCHO_VENTANA, SINA_ALTO_VENTANA, "SINA-V - Red Neuronal en C");
    SetTargetFPS(60);

    EstadoApp app;
    interface_inicializar(&app);

    while (!WindowShouldClose()) {
        BeginDrawing();
        interface_actualizar_y_dibujar(&app);
        EndDrawing();
    }

    interface_liberar(&app);
    CloseWindow();
    return 0;
}
