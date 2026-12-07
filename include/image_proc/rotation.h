#ifndef ROTATION_H
#define ROTATION_H

#include <SDL2/SDL.h>

double calculate_angle(SDL_Surface *src);
SDL_Surface *rotate_image(SDL_Surface *src, double angle_degrees);
SDL_Surface *auto_rotate_image(SDL_Surface *src, const char *image_path);

// calculate_angle : detecte l'inclinaison de la grille
// (methode des projections, entre -45 et 45 degres)
// rotate_image : applique une rotation manuelle de l'image selon un angle
// en degres (sens horaire) pour redresser la grille de mots caches
// La nouvelle image est agrandie pour que les coins de la grille
// ne soient plus coupes
// auto_rotate_image : corrige l'orientation EXIF de la photo
// puis l'inclinaison detectee par calculate_angle

#endif
