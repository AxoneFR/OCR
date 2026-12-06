#include "../include/image_proc/rotation.h"

#include <SDL2/SDL.h>
#include <math.h>
#include <libexif/exif-data.h>
#include <stdio.h>
#include <stdlib.h>
#include <err.h>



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
    if (entry != NULL)
    {
        char buf[128] = {0};
        exif_entry_get_value(entry, buf, sizeof(buf));

        if (strstr(buf, "180") != NULL || strcmp(buf, "3") == 0)
        {
            orientation = 3;
        }
        else if (strstr(buf, "90") != NULL && strstr(buf, "CCW") != NULL)
        {
            orientation = 8;
        }
        else if (strstr(buf, "90") != NULL || strcmp(buf, "6") == 0)
        {
            orientation = 6;
        }
        else
        {
            long val = strtol(buf, NULL, 10);
            if (val >= 1 && val <= 8)
            {
                orientation = (int)val;
            }
        }
    }

    exif_data_unref(exif);
    return orientation;
}
// calculate the angle of the image
double calculate_angle(SDL_Surface *src)
{
    return 45.0; // Example angle
}

// rotate the image by a given angle
SDL_Surface *rotate_image(SDL_Surface *src, double angle_degrees)
{
    // first, check if the source image is valid
    if(src == NULL || src->pixels == NULL)
    {
        return NULL;
    }

    // convert the angle from degrees to radians
    double radians = angle_degrees * M_PI / 180.0;
    // calculate the cos and sin of the angle
    double cos_theta = cos(radians);
    double sin_theta = sin(radians);

    // get the width and height of the source image
    int w = src->w;
    int h = src->h;

    // create a new surface with the same dimensions and format as the source image
    SDL_Surface *dst = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, src->format->format);
    if(dst == NULL)
    {
        return NULL;
    }

    Uint32 white_pixel = SDL_MapRGB(dst->format, 255, 255, 255);

    // calculate the center of the image
    int cx = w / 2;
    int cy = h / 2;

    // get pointers to the pixel data of the source and destnation images
    Uint32 *src_pixels = (Uint32 *)src->pixels;
    Uint32 *dst_pixels = (Uint32 *)dst->pixels;
    // calculate the pitch (number of bytes per row) of the source and destination images
    int src_pitch = src->pitch / 4;
    int dst_pitch = dst->pitch / 4;

    // iterate over each pixel in the destination image
    for(int y = 0; y < h; y++)
    {
        for(int x = 0; x < w; x++)
        {
            // calculate the original x and y coordinates of the pixel in the source image
            // using the rotation matric
            int x_orig = (int)(cos_theta * (x - cx) + sin_theta * (y - cy) + cx);
            int y_orig = (int)(-sin_theta * (x - cx) + cos_theta * (y - cy) + cy);

            // check if the original coordinates are within the bounds of the source image
            if(x_orig >= 0 && x_orig < w && y_orig >= 0 && y_orig < h)
            {
                // copy the pixel from the source image to the destination image
                dst_pixels[y * dst_pitch + x] = src_pixels[y_orig * src_pitch + x_orig];
            }
            else
            {
                // if the original coordinates are out of bounds, set the pixel to white
                dst_pixels[y * dst_pitch + x] = white_pixel;
            }
        }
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

    int orientation = 1; // default to normal orientation

    if(image_path != NULL)
    {
        ExifData *exif = exif_data_new_from_file(image_path); // galere pro max
        if(exif != NULL)
        {
            ExifEntry *entry = exif_data_get_entry(exif, EXIF_TAG_ORIENTATION);
            if(entry != NULL)
            {
                char buf[128] = {0};
                exif_entry_get_value(entry, buf, sizeof(buf));
                if(strstr(buf, "180") != NULL || strcmp(buf, "3") == 0)
                {
                    orientation = 3;
                }
                else if(strstr(buf, "90") != NULL && strstr(buf, "CCW") != NULL)
                {
                    orientation = 8;
                }
                else if(strstr(buf, "90") != NULL || strcmp(buf, "6") == 0)
                {
                    orientation = 6;
                }
            }
            exif_data_unref(exif);
        }
    }

    double content_angle = calculate_angle(src);

    double final_angle = content_angle;
    switch (orientation)
    {
        case 3:
            final_angle += 180.0;
            break;
        case 6:
            final_angle -= 90.0;
            break;
        case 8:
            final_angle += 90.0;
            break;
    }

    return rotate_image(src, final_angle);
}
