#ifndef UI_H
#define UI_H

#include <gtk/gtk.h>
#include <SDL2/SDL.h>
#include "solver/grid.h"
#include "solver/solver.h"
#include "segmentation/segmentation.h"

#define UI_MAX_WORDS 128
#define UI_WORD_LEN 64

struct found
{
    char word[UI_WORD_LEN];
    int ok;
    struct match match;
};

struct ui
{
    GtkWidget *window;
    GtkWidget *stack;
    GtkWidget *image_area;
    GtkWidget *grid_area;
    GtkWidget *angle;
    GtkWidget *entry;
    GtkWidget *results;
    GtkWidget *status;
    char *path;
    SDL_Surface *surface;
    GdkPixbuf *pixbuf;
    int stage;
    struct grid *grid;
    struct segment *segment;
    Network *net;
    int ocr;
    struct found found[UI_MAX_WORDS];
    int count;
};

int ui_run(int argc, char **argv);

#endif
