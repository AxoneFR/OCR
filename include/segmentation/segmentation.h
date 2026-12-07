#ifndef SEGMENTATION_H
#define SEGMENTATION_H

#include <SDL2/SDL.h>
#include "../solver/grid.h"
#include "../neural_network/neural_network.h"

struct segment
{
    struct grid *grid;
    double *xs;
    double *ys;
    double pitch;
    char **words;
    int count;
};

struct segment *segment_image(SDL_Surface *surface, Network *net);
int segment_save(const struct segment *segment, const char *grid_path,
    const char *words_path);
void segment_free(struct segment *segment);

#endif
