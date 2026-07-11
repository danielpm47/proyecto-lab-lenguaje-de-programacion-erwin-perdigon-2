# =====================================================================
# SINA-V — Makefile
# Sistema de Inteligencia Neuronal Autonoma - Venezuela
#
# Compila las 3 redes neuronales independientes (maiz/arroz/sorgo) con
# su interfaz grafica en raylib.
#
# Uso:
#   make            -> compila el ejecutable ./sina-v
#   make run        -> compila y ejecuta
#   make test       -> compila y corre las pruebas de consola (sin GUI)
#   make clean      -> borra binarios y objetos
#
# Requisitos:
#   - gcc o clang
#   - raylib 5.x instalado (paquete del sistema) O la variable
#     RAYLIB_PATH apuntando a una carpeta con raylib.h y libraylib.a
#
#   Ejemplos:
#     # raylib instalado por el sistema (pkg-config lo encuentra):
#     make
#
#     # raylib compilado a mano en ../raylib:
#     make RAYLIB_PATH=../raylib/src
# =====================================================================

CC      ?= gcc
CSTD     = -std=c11
WARN     = -Wall -Wextra
OPT      = -O2
CFLAGS   = $(CSTD) $(WARN) $(OPT) -Isrc

SRC_DIR  = src
BUILD    = build
BIN      = sina-v

# Fuentes que forman el ejecutable con GUI
SOURCES  = $(SRC_DIR)/main.c \
           $(SRC_DIR)/interface.c \
           $(SRC_DIR)/neural_network.c \
           $(SRC_DIR)/dataset.c \
           $(SRC_DIR)/metricas.c

OBJECTS  = $(patsubst $(SRC_DIR)/%.c,$(BUILD)/%.o,$(SOURCES))

# ---------------------------------------------------------------------
# Deteccion de raylib
# ---------------------------------------------------------------------
# 1) Si el usuario pasa RAYLIB_PATH, usamos esa carpeta (raylib.h + libraylib.a)
# 2) Si no, intentamos pkg-config
# ---------------------------------------------------------------------
UNAME_S := $(shell uname -s)

ifdef RAYLIB_PATH
  # raylib.h suele estar en RAYLIB_PATH; libraylib.a puede estar ahi
  # mismo (make install local) o en una subcarpeta de build de CMake.
  RAYLIB_INCLUDE = -I$(RAYLIB_PATH)
  RAYLIB_LIB     = -L$(RAYLIB_PATH) \
                   -L$(RAYLIB_PATH)/.. \
                   -L$(RAYLIB_PATH)/../build/raylib \
                   -lraylib
else
  RAYLIB_INCLUDE = $(shell pkg-config --cflags raylib 2>/dev/null)
  RAYLIB_LIB     = $(shell pkg-config --libs raylib 2>/dev/null)
  ifeq ($(strip $(RAYLIB_LIB)),)
    # pkg-config no encontro raylib: asumimos instalacion estandar
    RAYLIB_LIB = -lraylib
  endif
endif

# Librerias del sistema requeridas por raylib segun plataforma
ifeq ($(UNAME_S),Linux)
  SYS_LIBS = -lm -lpthread -ldl -lrt -lX11
endif
ifeq ($(UNAME_S),Darwin)
  SYS_LIBS = -framework CoreVideo -framework IOKit -framework Cocoa \
             -framework GLUT -framework OpenGL
endif
# Windows (MinGW): make SYS_LIBS="-lopengl32 -lgdi32 -lwinmm"
SYS_LIBS ?= -lm

LDLIBS = $(RAYLIB_LIB) $(SYS_LIBS)

# ---------------------------------------------------------------------
# Reglas
# ---------------------------------------------------------------------
.PHONY: all run test clean dirs gen

all: dirs $(BIN)

dirs:
	@mkdir -p $(BUILD) reports

$(BIN): $(OBJECTS)
	$(CC) $(OBJECTS) -o $@ $(LDLIBS)
	@echo "==> Compilado: ./$(BIN)"

$(BUILD)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) $(RAYLIB_INCLUDE) -c $< -o $@

run: all
	./$(BIN)

# Prueba de consola del nucleo (dataset + red + metricas), SIN raylib.
# Compila un pequeno main de prueba que entrena una red sobre maiz.
test: dirs
	$(CC) $(CFLAGS) -DPRUEBA_CONSOLA \
	  tests/test_core.c $(SRC_DIR)/dataset.c $(SRC_DIR)/neural_network.c \
	  $(SRC_DIR)/metricas.c \
	  -lm -o $(BUILD)/test_core
	./$(BUILD)/test_core

# Regenera los datasets (documental + sintetico) en data/.
# Debe ejecutarse desde src/ porque las rutas de salida son ../data/.
gen: dirs
	$(CC) $(CSTD) $(WARN) $(OPT) -I$(SRC_DIR) \
	  $(SRC_DIR)/generate_dataset.c -lm -o $(BUILD)/generate_dataset
	cd $(SRC_DIR) && ../$(BUILD)/generate_dataset

clean:
	rm -rf $(BUILD) $(BIN)
	@echo "==> Limpiado"
