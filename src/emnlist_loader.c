#include "../include/neural_network/emnlist_loader.h"

static uint32_t read_uint32_be(FILE *fp)
{
    uint8_t bytes[4];
    if (fread(bytes, 1, 4, fp) != 4)
        return 0;
    return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16)
        | ((uint32_t)bytes[2] << 8) | (uint32_t)bytes[3];
}

static int parse_images(FILE *fp, Dataset *ds, uint32_t rows, uint32_t cols)
{
    uint8_t *buf = malloc(IMG_SIZE);
    if (!buf)
        return -1;

    for (int i = 0; i < ds->count; i++)
    {
        ds->inputs[i] = malloc(IMG_SIZE * sizeof(double));
        if (!ds->inputs[i] || fread(buf, 1, IMG_SIZE, fp) != IMG_SIZE)
        {
            free(buf);
            return -1;
        }
        /* Transpose EMNIST image and normalize pixels to [0.0, 1.0] */
        for (uint32_t r = 0; r < rows; r++)
        {
            for (uint32_t c = 0; c < cols; c++)
            {
                uint8_t px = buf[c * rows + r];
                ds->inputs[i][r * cols + c] = (double)px / 255.0;
            }
        }
    }
    free(buf);
    return 0;
}

static int parse_labels(FILE *fp, Dataset *ds)
{
    for (int i = 0; i < ds->count; i++)
    {
        uint8_t label = 0;
        if (fread(&label, 1, 1, fp) != 1)
            return -1;

        ds->targets[i] = calloc(NB_CLASSES, sizeof(double));
        if (!ds->targets[i])
            return -1;

        /* EMNIST Letters labels are 1..26 -> map to 0..25 one-hot */
        if (label >= 1 && label <= NB_CLASSES)
            ds->targets[i][label - 1] = 1.0;
    }
    return 0;
}

Dataset *load_emnist_dataset(const char *image_path, const char *label_path, int max_samples)
{
    FILE *img_fp = fopen(image_path, "rb");
    FILE *lbl_fp = fopen(label_path, "rb");
    if (!img_fp || !lbl_fp)
    {
        if (img_fp)
            fclose(img_fp);
        if (lbl_fp)
            fclose(lbl_fp);
        return NULL;
    }

    uint32_t img_magic = read_uint32_be(img_fp);
    uint32_t img_count = read_uint32_be(img_fp);
    uint32_t rows = read_uint32_be(img_fp);
    uint32_t cols = read_uint32_be(img_fp);

    uint32_t lbl_magic = read_uint32_be(lbl_fp);
    uint32_t lbl_count = read_uint32_be(lbl_fp);

    if (img_magic != 2051 || lbl_magic != 2049 || img_count != lbl_count
        || rows * cols != IMG_SIZE)
    {
        fclose(img_fp);
        fclose(lbl_fp);
        return NULL;
    }

    int count = (int)img_count;
    if (max_samples > 0 && max_samples < count)
        count = max_samples;

    Dataset *ds = calloc(1, sizeof(Dataset));
    if (!ds)
    {
        fclose(img_fp);
        fclose(lbl_fp);
        return NULL;
    }

    ds->count = count;
    ds->inputs = calloc((size_t)count, sizeof(double *));
    ds->targets = calloc((size_t)count, sizeof(double *));

    if (!ds->inputs || !ds->targets || parse_images(img_fp, ds, rows, cols) != 0
        || parse_labels(lbl_fp, ds) != 0)
    {
        free_dataset(ds);
        fclose(img_fp);
        fclose(lbl_fp);
        return NULL;
    }

    fclose(img_fp);
    fclose(lbl_fp);
    return ds;
}

void free_dataset(Dataset *dataset)
{
    if (!dataset)
        return;

    for (int i = 0; i < dataset->count; i++)
    {
        if (dataset->inputs)
            free(dataset->inputs[i]);
        if (dataset->targets)
            free(dataset->targets[i]);
    }
    free(dataset->inputs);
    free(dataset->targets);
    free(dataset);
}