#include "../include/image_proc/rotation.h"

#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <err.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// read a 16 or 32 bits number with the byte order of the EXIF block
static unsigned int read_u16(const unsigned char *p, int little_endian)
{
    if (little_endian)
    {
        return p[0] | (p[1] << 8);
    }
    return (p[0] << 8) | p[1];
}

static unsigned int read_u32(const unsigned char *p, int little_endian)
{
    if (little_endian)
    {
        return read_u16(p, 1) | (read_u16(p + 2, 1) << 16);
    }
    return (read_u16(p, 0) << 16) | read_u16(p + 2, 0);
}

// look for the orientation tag (0x0112) in the first list of tags (IFD0)
// of the EXIF block: "II" or "MM" (byte order), 42, offset of the IFD0
static int parse_exif_orientation(const unsigned char *tiff, size_t size)
{
    int little_endian;

    if (size < 8)
    {
        return 1;
    }
    if (tiff[0] == 'I' && tiff[1] == 'I')
    {
        little_endian = 1;
    }
    else if (tiff[0] == 'M' && tiff[1] == 'M')
    {
        little_endian = 0;
    }
    else
    {
        return 1;
    }
    if (read_u16(tiff + 2, little_endian) != 42)
    {
        return 1;
    }

    size_t ifd = read_u32(tiff + 4, little_endian);
    if (ifd + 2 > size)
    {
        return 1;
    }

    // each tag takes 12 bytes: tag, type, count, value
    unsigned int count = read_u16(tiff + ifd, little_endian);
    for (unsigned int i = 0; i < count; i++)
    {
        size_t entry = ifd + 2 + 12 * (size_t)i;
        if (entry + 12 > size)
        {
            break;
        }
        if (read_u16(tiff + entry, little_endian) == 0x0112)
        {
            unsigned int val = read_u16(tiff + entry + 8, little_endian);
            if (val >= 1 && val <= 8)
            {
                return (int)val;
            }
            return 1;
        }
    }
    return 1;
}

// read the orientation tag of the photo
// (1 = normal, 3 = 180, 6 = 90 clockwise, 8 = 90 counter clockwise)
// the EXIF block is stored in the APP1 part of a JPEG file,
// so we read it by hand instead of using a library
static int get_exif_orientation_safe(const char *image_path)
{
    if (image_path == NULL || image_path[0] == '\0')
    {
        return 1;
    }

    FILE *file = fopen(image_path, "rb");
    if (file == NULL)
    {
        return 1;
    }

    // a JPEG file starts with FF D8, the other formats have no EXIF here
    unsigned char header[4];
    if (fread(header, 1, 2, file) != 2 || header[0] != 0xFF
        || header[1] != 0xD8)
    {
        fclose(file);
        return 1;
    }

    int orientation = 1;
    int found = 0;
    // each part of the file: FF, marker, length on 2 bytes, data
    while (!found && fread(header, 1, 4, file) == 4 && header[0] == 0xFF)
    {
        unsigned int marker = header[1];
        size_t length = ((size_t)header[2] << 8) | header[3];

        // start of the image data: there is no EXIF block after
        if (marker == 0xDA || marker == 0xD9 || length < 2)
        {
            break;
        }
        if (marker == 0xE1 && length > 8)
        {
            unsigned char *block = malloc(length - 2);
            if (block == NULL)
            {
                break;
            }
            if (fread(block, 1, length - 2, file) == length - 2
                && memcmp(block, "Exif\0\0", 6) == 0)
            {
                orientation = parse_exif_orientation(block + 6, length - 8);
                found = 1;
            }
            free(block);
        }
        else if (fseek(file, (long)length - 2, SEEK_CUR) != 0)
        {
            break;
        }
    }

    fclose(file);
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
