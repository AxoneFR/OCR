#include <stdio.h>
#include <stdlib.h>
#include <SDL2/SDL_image.h>
#include "../include/image_proc/binarization.h"
#include "../include/image_proc/rotation.h"
#include "../include/segmentation/segmentation.h"
#include "../include/solver/solver.h"

static SDL_Surface *prepare(const char *path)
{
    SDL_Surface *s;
    SDL_Surface *r;

    s = load_grayscale(path);
    if(s == NULL)
    {
        return NULL;
    }
    apply_threshold(s, otsu_threshold(s));
    remove_isolated(s);
    r = auto_rotate_image(s, path);
    if(r != NULL)
    {
        SDL_FreeSurface(s);
        s = r;
    }
    return s;
}

static void print_result(struct segment *g)
{
    struct match m;
    int i;

    i = 0;
    while(i < g->grid->h)
    {
        printf("%s\n", g->grid->cells[i]);
        i++;
    }
    printf("\n");
    i = 0;
    while(i < g->count)
    {
        if(solver(g->grid, g->words[i], &m))
        {
            printf("%s (%d,%d)(%d,%d)\n", g->words[i], m.x0, m.y0, m.x1,
                m.y1);
        }
        else
        {
            printf("%s Not Found\n", g->words[i]);
        }
        i++;
    }
}

int main(int argc, char **argv)
{
    SDL_Surface *s;
    Network *n;
    struct segment *g;
    const char *a;
    const char *b;

    if(argc < 2)
    {
        fprintf(stderr, "usage: %s <image> [grid_out] [words_out]\n",
            argv[0]);
        return 2;
    }
    a = "grid.txt";
    b = "words.txt";
    if(argc > 2)
    {
        a = argv[2];
    }
    if(argc > 3)
    {
        b = argv[3];
    }
    s = prepare(argv[1]);
    if(s == NULL)
    {
        return 2;
    }
    n = load_network(SAVED_N_DIR "net_letters");
    if(n == NULL)
    {
        fprintf(stderr, "error: cannot load %snet_letters\n", SAVED_N_DIR);
        SDL_FreeSurface(s);
        return 2;
    }
    g = segment_image(s, n);
    SDL_FreeSurface(s);
    free(n);
    if(g == NULL)
    {
        fprintf(stderr, "error: no grid found\n");
        return 1;
    }
    if(!segment_save(g, a, b))
    {
        fprintf(stderr, "error: cannot write %s\n", a);
    }
    print_result(g);
    segment_free(g);
    return 0;
}
