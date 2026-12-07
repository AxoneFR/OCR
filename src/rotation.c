#include "../include/image_proc/rotation.h"

#include <SDL2/SDL.h>
#include <math.h>
#include <libexif/exif-data.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <err.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// read the orientation tag of the photo
// (1 = normal, 3 = 180, 6 = 90 clockwise, 8 = 90 counter clockwise)
static int get_exif_orientation_safe(const char *image_path)
{
    if (image_path == NULL || image_path[0] == '\0')
    {
        return 1;
    }

    ExifData *exif = exif_data_new_from_file(image_path);
    if (exif == NULL)
    {
        return 1;
    }

    int orientation = 1;
    ExifEntry *entry = exif_data_get_entry(exif, EXIF_TAG_ORIENTATION);
    if (entry != NULL && entry->format == EXIF_FORMAT_SHORT
        && entry->components >= 1)
    {
        // libexif gives a text like "Right-top" with exif_entry_get_value,
        // so we read the raw number instead of parsing the text
        int val = exif_get_short(entry->data, exif_data_get_byte_order(exif));
        if (val >= 1 && val <= 8)
        {
            orientation = val;
        }
    }

    exif_data_unref(exif);
    return orientation;
}

// make sure the surface is in RGBA32
// so we can read the pixels with 4 bytes each
static SDL_Surface *to_rgba32(SDL_Surface *src)
{
    if(src->format->format == SDL_PIXELFORMAT_RGBA32)
    {
        return src;
    }
    return SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_RGBA32, 0);
}

// project the black pixels on the vertical axis
// after a rotation of angle_degrees
// the score is the sum of the squares of the histogram: it is the highest
// when the lines of the grid are horizontal
// (big peaks instead of a flat histogram)
static double profile_score(SDL_Surface *src, double angle_degrees,
    int *hist, int hist_size, int step)
{
    double radians = angle_degrees * M_PI / 180.0;
    double cos_theta = cos(radians);
    double sin_theta = sin(radians);
    double cx = src->w / 2.0;
    double cy = src->h / 2.0;
    int offset = hist_size / 2;

    memset(hist, 0, hist_size * sizeof(int));

    for(int y = 0; y < src->h; y += step)
    {
        Uint8 *row = (Uint8 *)src->pixels + y * src->pitch;
        for(int x = 0; x < src->w; x += step)
        {
            // black pixel (the image is binarized before)
            if(row[x * 4] < 128)
            {
                int y_rot = (int)floor(sin_theta * (x - cx)
                    + cos_theta * (y - cy) + 0.5) + offset;
                if(y_rot >= 0 && y_rot < hist_size)
                {
                    hist[y_rot]++;
                }
            }
        }
    }

    double score = 0.0;
    for(int i = 0; i < hist_size; i++)
    {
        score += (double)hist[i] * (double)hist[i];
    }
    return score;
}

// calculate the angle of the image
// we try every angle between -45 and 45 degrees (1 degree step),
// then we refine around the best one with a 0.1 degree step
double calculate_angle(SDL_Surface *src)
{
    if(src == NULL || src->pixels == NULL)
    {
        return 0.0;
    }

    SDL_Surface *img = to_rgba32(src);
    if(img == NULL)
    {
        return 0.0;
    }

    // big photos are too slow, so we only look at 1 pixel out of step
    int step = 1;
    while((long)(img->w / step) * (long)(img->h / step) > 1000000L)
    {
        step++;
    }

    double diagonal = sqrt((double)img->w * img->w
        + (double)img->h * img->h);
    int hist_size = 2 * (int)ceil(diagonal / 2.0) + 3;
    int *hist = malloc(hist_size * sizeof(int));
    if(hist == NULL)
    {
        if(img != src)
        {
            SDL_FreeSurface(img);
        }
        return 0.0;
    }

    double best_angle = 0.0;
    double best_score = profile_score(img, 0.0, hist, hist_size, step);

    for(int a = -45; a <= 45; a++)
    {
        double score = profile_score(img, a, hist, hist_size, step);
        if(score > best_score)
        {
            best_score = score;
            best_angle = a;
        }
    }

    double coarse = best_angle;
    for(int i = -10; i <= 10; i++)
    {
        double angle = coarse + i / 10.0;
        double score = profile_score(img, angle, hist, hist_size, step);
        if(score > best_score)
        {
            best_score = score;
            best_angle = angle;
        }
    }

    free(hist);
    if(img != src)
    {
        SDL_FreeSurface(img);
    }
    return best_angle;
}

// rotate the image by a given angle (clockwise)
SDL_Surface *rotate_image(SDL_Surface *src, double angle_degrees)
{
    // first, check if the source image is valid
    if(src == NULL || src->pixels == NULL)
    {
        return NULL;
    }

    // the pixels are read as Uint32, so the image has to be in 32 bits
    SDL_Surface *img = to_rgba32(src);
    if(img == NULL)
    {
        return NULL;
    }

    // convert the angle from degrees to radians
    double radians = angle_degrees * M_PI / 180.0;
    // calculate the cos and sin of the angle
    double cos_theta = cos(radians);
    double sin_theta = sin(radians);

    // get the width and height of the source image
    int w = img->w;
    int h = img->h;

    // the rotated image needs a bigger canvas, otherwise the corners are cut
    int new_w = (int)(fabs(w * cos_theta) + fabs(h * sin_theta) + 0.5);
    int new_h = (int)(fabs(w * sin_theta) + fabs(h * cos_theta) + 0.5);

    // create a new surface big enough to contain the whole rotated image
    SDL_Surface *dst = SDL_CreateRGBSurfaceWithFormat(0, new_w, new_h, 32,
        SDL_PIXELFORMAT_RGBA32);
    if(dst == NULL)
    {
        if(img != src)
        {
            SDL_FreeSurface(img);
        }
        return NULL;
    }

    Uint32 white_pixel = SDL_MapRGB(dst->format, 255, 255, 255);

    // calculate the center of the source and destination images
    double cx = (w - 1) / 2.0;
    double cy = (h - 1) / 2.0;
    double new_cx = (new_w - 1) / 2.0;
    double new_cy = (new_h - 1) / 2.0;

    // get pointers to the pixel data of the source and destnation images
    Uint32 *src_pixels = (Uint32 *)img->pixels;
    Uint32 *dst_pixels = (Uint32 *)dst->pixels;
    // calculate the pitch (number of bytes per row)
    // of the source and destination images
    int src_pitch = img->pitch / 4;
    int dst_pitch = dst->pitch / 4;

    // iterate over each pixel in the destination image
    for(int y = 0; y < new_h; y++)
    {
        for(int x = 0; x < new_w; x++)
        {
            // calculate the original x and y coordinates
            // of the pixel in the source image
            // using the rotation matric (rounded to the nearest pixel)
            int x_orig = (int)floor(cos_theta * (x - new_cx)
                + sin_theta * (y - new_cy) + cx + 0.5);
            int y_orig = (int)floor(-sin_theta * (x - new_cx)
                + cos_theta * (y - new_cy) + cy + 0.5);

            // check if the original coordinates are within the bounds
            // of the source image
            if(x_orig >= 0 && x_orig < w && y_orig >= 0 && y_orig < h)
            {
                // copy the pixel from the source image to the destination image
                dst_pixels[y * dst_pitch + x] =
                    src_pixels[y_orig * src_pitch + x_orig];
            }
            else
            {
                // if the original coordinates are out of bounds,
                // set the pixel to white
                dst_pixels[y * dst_pitch + x] = white_pixel;
            }
        }
    }

    if(img != src)
    {
        SDL_FreeSurface(img);
    }
    return dst;
}

// auto-rotate the image
SDL_Surface *auto_rotate_image(SDL_Surface *src, const char *image_path)
{
    if(src == NULL)
    {
        return NULL;
    }

    int orientation = get_exif_orientation_safe(image_path); // galere pro max

    double content_angle = calculate_angle(src);

    double final_angle = content_angle;
    switch (orientation)
    {
        case 3:
            final_angle += 180.0;
            break;
        case 6:
            final_angle += 90.0;
            break;
        case 8:
            final_angle -= 90.0;
            break;
    }

    return rotate_image(src, final_angle);
}
