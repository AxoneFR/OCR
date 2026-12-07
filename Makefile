CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -O3 -march=native -ffast-math -Iinclude -Iinclude/solver -Iinclude/image_proc -Iinclude/neural_network -Iinclude/segmentation
PKGS = sdl2 SDL2_image libexif
CFLAGS += $(shell pkg-config --cflags $(PKGS))
LDFLAGS = -lm $(shell pkg-config --libs $(PKGS))

GTK_CFLAGS = $(shell pkg-config --cflags gtk+-3.0)
GTK_LIBS   = $(shell pkg-config --libs gtk+-3.0)

SRC_DIR = src

TARGETS = solver test_binarization nn ocr ocr_cli

SRC_SOLVER = $(SRC_DIR)/main.c $(SRC_DIR)/grid.c $(SRC_DIR)/solver.c
SRC_BINA   = $(SRC_DIR)/test_binarization.c $(SRC_DIR)/binarization.c $(SRC_DIR)/rotation.c
SRC_NN     = $(SRC_DIR)/nn_main.c $(SRC_DIR)/neural_network.c $(SRC_DIR)/mlp_train.c
SRC_OCR    = $(SRC_DIR)/binarization.c $(SRC_DIR)/rotation.c $(SRC_DIR)/segmentation.c $(SRC_DIR)/neural_network.c $(SRC_DIR)/grid.c $(SRC_DIR)/solver.c
SRC_UI     = $(SRC_DIR)/ui_main.c $(SRC_DIR)/ui.c $(SRC_OCR)
SRC_CLI    = $(SRC_DIR)/ocr_main.c $(SRC_OCR)

OBJ_SOLVER = $(SRC_SOLVER:.c=.o)
OBJ_BINA   = $(SRC_BINA:.c=.o)
OBJ_NN     = $(SRC_NN:.c=.o)
OBJ_UI     = $(SRC_UI:.c=.o)
OBJ_CLI    = $(SRC_CLI:.c=.o)

ALL_OBJ    = $(sort $(OBJ_SOLVER) $(OBJ_BINA) $(OBJ_NN) $(OBJ_UI) $(OBJ_CLI))

all: $(TARGETS)

solver: $(OBJ_SOLVER)
	$(CC) $(CFLAGS) -o $@ $^ -lm

test_binarization: $(OBJ_BINA)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

nn: $(OBJ_NN)
	$(CC) $(CFLAGS) -o $@ $^ -lm

ocr: $(OBJ_UI)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS) $(GTK_LIBS)

ocr_cli: $(OBJ_CLI)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(SRC_DIR)/ui.o: $(SRC_DIR)/ui.c include/ui.h
	$(CC) $(CFLAGS) $(GTK_CFLAGS) -c $< -o $@

$(SRC_DIR)/ui_main.o: $(SRC_DIR)/ui_main.c include/ui.h
	$(CC) $(CFLAGS) $(GTK_CFLAGS) -c $< -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(ALL_OBJ)

distclean: clean
	rm -f $(TARGETS) out_gray.png out_binaire.png out_cleaned.png out_rotated.png

.PHONY: all clean distclean solver test_binarization nn ocr ocr_cli
