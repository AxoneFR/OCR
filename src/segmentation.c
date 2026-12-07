#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../include/segmentation/segmentation.h"
#include "../include/solver/solver.h"

struct comp
{
    int x0;
    int y0;
    int x1;
    int y1;
    int area;
    double cx;
    double cy;
    int group;
    int flag;
};

struct comps
{
    struct comp *t;
    int n;
    int cap;
    int *labels;
    int w;
    int h;
};

struct item
{
    int k;
    int x0;
    int x1;
};

static int is_black(SDL_Surface *surface, int x, int y)
{
    Uint8 *p;

    p = (Uint8 *)surface->pixels + y * surface->pitch + x * 4;
    return p[0] < 128;
}

static int comps_new(struct comps *c)
{
    struct comp *t;

    if(c->n == c->cap)
    {
        c->cap = c->cap * 2 + 64;
        t = realloc(c->t, sizeof(struct comp) * c->cap);
        if(t == NULL)
        {
            return -1;
        }
        c->t = t;
    }
    c->n++;
    return c->n - 1;
}

static void comps_fill(struct comps *c, SDL_Surface *surface, int *s,
    int x, int y, int l)
{
    struct comp *o;
    int n;
    int i;
    int u;
    int v;
    int a;
    int b;

    o = &c->t[l];
    o->x0 = x;
    o->y0 = y;
    o->x1 = x;
    o->y1 = y;
    o->area = 0;
    o->group = -1;
    o->flag = 0;
    c->labels[y * c->w + x] = l;
    s[0] = y * c->w + x;
    n = 1;
    while(n > 0)
    {
        n--;
        i = s[n];
        u = i % c->w;
        v = i / c->w;
        o->area++;
        if(u < o->x0)
        {
            o->x0 = u;
        }
        if(u > o->x1)
        {
            o->x1 = u;
        }
        if(v < o->y0)
        {
            o->y0 = v;
        }
        if(v > o->y1)
        {
            o->y1 = v;
        }
        b = -1;
        while(b <= 1)
        {
            a = -1;
            while(a <= 1)
            {
                if(u + a >= 0 && u + a < c->w && v + b >= 0 && v + b < c->h
                    && c->labels[(v + b) * c->w + u + a] == -1
                    && is_black(surface, u + a, v + b))
                {
                    c->labels[(v + b) * c->w + u + a] = l;
                    s[n] = (v + b) * c->w + u + a;
                    n++;
                }
                a++;
            }
            b++;
        }
    }
    o->cx = (o->x0 + o->x1) / 2.0;
    o->cy = (o->y0 + o->y1) / 2.0;
}

static int comps_label(struct comps *c, SDL_Surface *surface)
{
    int *s;
    int x;
    int y;
    int l;

    c->w = surface->w;
    c->h = surface->h;
    c->labels = malloc(sizeof(int) * c->w * c->h);
    s = malloc(sizeof(int) * c->w * c->h);
    if(c->labels == NULL || s == NULL)
    {
        free(s);
        return 0;
    }
    memset(c->labels, -1, sizeof(int) * c->w * c->h);
    y = 0;
    while(y < c->h)
    {
        x = 0;
        while(x < c->w)
        {
            if(c->labels[y * c->w + x] == -1 && is_black(surface, x, y))
            {
                l = comps_new(c);
                if(l < 0)
                {
                    free(s);
                    return 0;
                }
                comps_fill(c, surface, s, x, y, l);
            }
            x++;
        }
        y++;
    }
    free(s);
    return 1;
}

static int width(const struct comp *o)
{
    return o->x1 - o->x0 + 1;
}

static int height(const struct comp *o)
{
    return o->y1 - o->y0 + 1;
}

static double mode(const double *t, int n, double r)
{
    double s;
    int b;
    int i;
    int j;
    int k;
    int m;

    b = -1;
    m = 0;
    i = 0;
    while(i < n)
    {
        k = 0;
        j = 0;
        while(j < n)
        {
            if(fabs(t[j] - t[i]) <= r * t[i] + 0.5)
            {
                k++;
            }
            j++;
        }
        if(k > b)
        {
            b = k;
            m = i;
        }
        i++;
    }
    if(b <= 0)
    {
        return 0;
    }
    s = 0;
    k = 0;
    j = 0;
    while(j < n)
    {
        if(fabs(t[j] - t[m]) <= r * t[m] + 0.5)
        {
            s += t[j];
            k++;
        }
        j++;
    }
    return s / k;
}

static double letter_height(struct comps *c)
{
    double *t;
    double m;
    int n;
    int i;
    struct comp *o;

    t = malloc(sizeof(double) * (c->n + 1));
    if(t == NULL)
    {
        return 0;
    }
    n = 0;
    i = 0;
    while(i < c->n)
    {
        o = &c->t[i];
        if(height(o) >= 6 && height(o) <= c->h / 4 && width(o) <= c->w / 4
            && o->area >= 12)
        {
            t[n] = height(o);
            n++;
        }
        i++;
    }
    m = mode(t, n, 0.1);
    free(t);
    return m;
}

static int is_letter(const struct comp *o, double m)
{
    double f;

    f = (double)o->area / (width(o) * height(o));
    return height(o) >= 0.6 * m && height(o) <= 1.6 * m && width(o) >= 2
        && width(o) >= 0.1 * m && width(o) <= 1.6 * m && f >= 0.1;
}

static double pitch(struct comps *c, double m, int vertical)
{
    double *t;
    double d;
    double b;
    double r;
    int n;
    int i;
    int j;
    struct comp *o;
    struct comp *p;

    t = malloc(sizeof(double) * (c->n + 1));
    if(t == NULL)
    {
        return 0;
    }
    n = 0;
    i = 0;
    while(i < c->n)
    {
        o = &c->t[i];
        b = -1;
        j = 0;
        while(o->flag && j < c->n)
        {
            p = &c->t[j];
            if(vertical)
            {
                d = p->cy - o->cy;
                r = fabs(p->cx - o->cx);
            }
            else
            {
                d = p->cx - o->cx;
                r = fabs(p->cy - o->cy);
            }
            if(p->flag && j != i && d > 0.5 * m && r < 0.35 * m
                && (b < 0 || d < b))
            {
                b = d;
            }
            j++;
        }
        if(b > 0)
        {
            t[n] = b;
            n++;
        }
        i++;
    }
    d = mode(t, n, 0.08);
    free(t);
    return d;
}

static int linked(const struct comp *o, const struct comp *p, double m,
    double px, double py)
{
    double x;
    double y;

    x = fabs(p->cx - o->cx);
    y = fabs(p->cy - o->cy);
    if(y < 0.35 * m && fabs(x - px) < 0.2 * px)
    {
        return 1;
    }
    if(x < 0.35 * m && fabs(y - py) < 0.2 * py)
    {
        return 2;
    }
    return 0;
}

static void lattice(struct comps *c, double m, double px, double py)
{
    int *s;
    int i;
    int j;
    int k;
    int n;
    int b;
    int g;
    int a;
    int e;

    i = 0;
    while(i < c->n)
    {
        a = 0;
        j = 0;
        while(c->t[i].flag && j < c->n && a != 3)
        {
            if(c->t[j].flag && j != i)
            {
                a = a | linked(&c->t[i], &c->t[j], m, px, py);
            }
            j++;
        }
        if(a != 3)
        {
            c->t[i].group = -2;
        }
        i++;
    }
    s = malloc(sizeof(int) * (c->n + 1));
    if(s == NULL)
    {
        return;
    }
    g = 0;
    b = -1;
    e = 0;
    i = 0;
    while(i < c->n)
    {
        if(c->t[i].flag && c->t[i].group == -1)
        {
            g++;
            c->t[i].group = 1000000 + g;
            s[0] = i;
            n = 1;
            k = 0;
            while(n > 0)
            {
                n--;
                k++;
                a = s[n];
                j = 0;
                while(j < c->n)
                {
                    if(c->t[j].flag && c->t[j].group == -1
                        && linked(&c->t[a], &c->t[j], m, px, py))
                    {
                        c->t[j].group = 1000000 + g;
                        s[n] = j;
                        n++;
                    }
                    j++;
                }
            }
            if(k > b)
            {
                b = k;
                e = 1000000 + g;
            }
        }
        i++;
    }
    free(s);
    i = 0;
    while(i < c->n)
    {
        c->t[i].flag = c->t[i].flag && c->t[i].group == e;
        c->t[i].group = -1;
        i++;
    }
}

static int cmp_double(const void *a, const void *b)
{
    double x;
    double y;

    x = *(const double *)a;
    y = *(const double *)b;
    if(x < y)
    {
        return -1;
    }
    if(x > y)
    {
        return 1;
    }
    return 0;
}

static double *clusters(struct comps *c, double p, int vertical, int *count)
{
    double *t;
    double *r;
    double s;
    int n;
    int i;
    int k;
    int q;

    t = malloc(sizeof(double) * (c->n + 1));
    r = malloc(sizeof(double) * (c->n + 1));
    if(t == NULL || r == NULL)
    {
        free(t);
        free(r);
        return NULL;
    }
    n = 0;
    i = 0;
    while(i < c->n)
    {
        if(c->t[i].flag)
        {
            if(vertical)
            {
                t[n] = c->t[i].cy;
            }
            else
            {
                t[n] = c->t[i].cx;
            }
            n++;
        }
        i++;
    }
    qsort(t, n, sizeof(double), cmp_double);
    q = 0;
    i = 0;
    while(i < n)
    {
        s = 0;
        k = 0;
        while(i + k < n && (k == 0 || t[i + k] - t[i + k - 1] < 0.5 * p))
        {
            s += t[i + k];
            k++;
        }
        r[q] = s / k;
        q++;
        i += k;
    }
    free(t);
    *count = q;
    return r;
}

static int nearest(const double *t, int n, double v, double p)
{
    int b;
    int i;

    b = -1;
    i = 0;
    while(i < n)
    {
        if(fabs(t[i] - v) < 0.4 * p
            && (b < 0 || fabs(t[i] - v) < fabs(t[b] - v)))
        {
            b = i;
        }
        i++;
    }
    return b;
}

static void render(struct comps *c, int g, int x0, int y0, int x1, int y1,
    double *input)
{
    double s;
    double u;
    double v;
    double x;
    double y;
    int r;
    int k;
    int a;
    int b;
    int n;
    int i;
    int j;
    int l;

    s = 19.0 / (x1 - x0 + 1);
    if(19.0 / (y1 - y0 + 1) < s)
    {
        s = 19.0 / (y1 - y0 + 1);
    }
    u = 13.5 - (x1 - x0 + 1) * s / 2;
    v = 13 - (y1 - y0 + 1) * s / 2;
    r = 0;
    while(r < 28)
    {
        k = 0;
        while(k < 28)
        {
            n = 0;
            b = 0;
            while(b < 4)
            {
                a = 0;
                while(a < 4)
                {
                    x = x0 + (k + (a + 0.5) / 4 - u) / s;
                    y = y0 + (r + (b + 0.5) / 4 - v) / s;
                    i = (int)floor(x);
                    j = (int)floor(y);
                    if(i >= x0 && i <= x1 && j >= y0 && j <= y1)
                    {
                        l = c->labels[j * c->w + i];
                        if(l >= 0 && c->t[l].group == g)
                        {
                            n++;
                        }
                    }
                    a++;
                }
                b++;
            }
            input[(27 - r) * 28 + k] = n / 16.0;
            k++;
        }
        r++;
    }
}

static void dilate(const double *t, double *d)
{
    int i;
    int x;
    int y;

    i = 0;
    while(i < 784)
    {
        x = i % 28;
        y = i / 28;
        d[i] = t[i];
        if(x > 0 && t[i - 1] > d[i])
        {
            d[i] = t[i - 1];
        }
        if(x < 27 && t[i + 1] > d[i])
        {
            d[i] = t[i + 1];
        }
        if(y > 0 && t[i - 28] > d[i])
        {
            d[i] = t[i - 28];
        }
        if(y < 27 && t[i + 28] > d[i])
        {
            d[i] = t[i + 28];
        }
        i++;
    }
}

static char read_box(struct comps *c, Network *net, int g, int x0, int y0,
    int x1, int y1, double *confidence)
{
    double t[784];
    double d[784];
    double o[NB_OUTPUTS];
    int i;
    int b;

    render(c, g, x0, y0, x1, y1, t);
    dilate(t, d);
    forward(net, t);
    i = 0;
    while(i < NB_OUTPUTS)
    {
        o[i] = net->output[i];
        i++;
    }
    forward(net, d);
    b = 0;
    i = 0;
    while(i < NB_OUTPUTS)
    {
        o[i] += net->output[i];
        if(o[i] > o[b])
        {
            b = i;
        }
        i++;
    }
    if(confidence != NULL)
    {
        *confidence = o[b] / 2;
    }
    return (char)('A' + b);
}

static void cells_assign(struct comps *c, struct segment *s, double m)
{
    double *b;
    int i;
    int x;
    int y;
    int n;
    struct comp *o;

    n = s->grid->w * s->grid->h;
    b = calloc(n, sizeof(double));
    if(b == NULL)
    {
        return;
    }
    i = 0;
    while(i < c->n)
    {
        o = &c->t[i];
        x = nearest(s->xs, s->grid->w, o->cx, s->pitch);
        y = nearest(s->ys, s->grid->h, o->cy, s->pitch);
        if(x >= 0 && y >= 0 && width(o) <= 1.6 * m && height(o) <= 1.6 * m)
        {
            o->flag = y * s->grid->w + x + 1;
            if(o->area > b[o->flag - 1])
            {
                b[o->flag - 1] = o->area;
            }
        }
        else
        {
            o->flag = 0;
        }
        i++;
    }
    i = 0;
    while(i < c->n)
    {
        o = &c->t[i];
        if(o->flag > 0 && o->area >= 0.15 * b[o->flag - 1])
        {
            o->group = o->flag - 1;
        }
        i++;
    }
    free(b);
}

static void cells_read(struct comps *c, struct segment *s, Network *net)
{
    int *r;
    int i;
    int g;
    int n;
    struct comp *o;

    n = s->grid->w * s->grid->h;
    r = malloc(sizeof(int) * 4 * n);
    if(r == NULL)
    {
        return;
    }
    i = 0;
    while(i < n)
    {
        r[4 * i] = -1;
        i++;
    }
    i = 0;
    while(i < c->n)
    {
        o = &c->t[i];
        g = o->group;
        if(g >= 0 && g < n && r[4 * g] < 0)
        {
            r[4 * g] = o->x0;
            r[4 * g + 1] = o->y0;
            r[4 * g + 2] = o->x1;
            r[4 * g + 3] = o->y1;
        }
        else if(g >= 0 && g < n)
        {
            if(o->x0 < r[4 * g])
            {
                r[4 * g] = o->x0;
            }
            if(o->y0 < r[4 * g + 1])
            {
                r[4 * g + 1] = o->y0;
            }
            if(o->x1 > r[4 * g + 2])
            {
                r[4 * g + 2] = o->x1;
            }
            if(o->y1 > r[4 * g + 3])
            {
                r[4 * g + 3] = o->y1;
            }
        }
        i++;
    }
    i = 0;
    while(i < n)
    {
        if(r[4 * i] < 0)
        {
            s->grid->cells[i / s->grid->w][i % s->grid->w] = '?';
        }
        else
        {
            s->grid->cells[i / s->grid->w][i % s->grid->w] = read_box(c, net,
                i, r[4 * i], r[4 * i + 1], r[4 * i + 2], r[4 * i + 3], NULL);
        }
        i++;
    }
    free(r);
}

static int find(int *t, int i)
{
    while(t[i] != i)
    {
        t[i] = t[t[i]];
        i = t[i];
    }
    return i;
}

static int near_word(const struct comp *o, const struct comp *p)
{
    int a;
    int b;
    int g;
    int h;

    a = height(o);
    b = height(p);
    if(a > 1.6 * b || b > 1.6 * a)
    {
        return 0;
    }
    h = a;
    if(b < h)
    {
        h = b;
    }
    if(o->y1 < p->y1)
    {
        g = o->y1;
    }
    else
    {
        g = p->y1;
    }
    if(o->y0 > p->y0)
    {
        g -= o->y0;
    }
    else
    {
        g -= p->y0;
    }
    if(g < 0.5 * h)
    {
        return 0;
    }
    if(o->x1 < p->x0)
    {
        g = p->x0 - o->x1;
    }
    else if(p->x1 < o->x0)
    {
        g = o->x0 - p->x1;
    }
    else
    {
        g = 0;
    }
    if(a > b)
    {
        h = a;
    }
    else
    {
        h = b;
    }
    return g < 0.6 * h && fabs(o->cx - p->cx) > 0.2 * h;
}

static int word_candidate(struct comps *c, const struct segment *s,
    const struct comp *o, double m)
{
    double a;
    double b;
    double f;

    a = s->pitch / 2;
    b = s->pitch / 2;
    if(o->group != -1 || (o->cx > s->xs[0] - a
        && o->cx < s->xs[s->grid->w - 1] + a && o->cy > s->ys[0] - b
        && o->cy < s->ys[s->grid->h - 1] + b))
    {
        return 0;
    }
    f = (double)o->area / (width(o) * height(o));
    return height(o) >= 0.4 * m && height(o) <= 3 * m
        && width(o) <= 4 * height(o) && f >= 0.22 && height(o) < c->h / 8;
}

static int cmp_item(const void *a, const void *b)
{
    return ((const struct item *)a)->x0 - ((const struct item *)b)->x0;
}

static int cmp_int(const void *a, const void *b)
{
    return *(const int *)a - *(const int *)b;
}

static int gap(const struct item *w, int i)
{
    return w[i + 1].x0 - w[i].x1 - 1;
}

static int word_trim(struct item *w, int q, int d)
{
    int *g;
    int m;
    int i;

    if(q < 4)
    {
        return q;
    }
    g = malloc(sizeof(int) * q);
    if(g == NULL)
    {
        return q;
    }
    i = 0;
    while(i < q - 1)
    {
        g[i] = gap(w, i);
        i++;
    }
    qsort(g, q - 1, sizeof(int), cmp_int);
    m = g[(q - 1) / 2];
    free(g);
    while(q >= 4 && gap(w, 0) > 2 * m + 0.15 * d)
    {
        memmove(w, w + 1, sizeof(struct item) * (q - 1));
        q--;
    }
    while(q >= 4 && gap(w, q - 2) > 2 * m + 0.15 * d)
    {
        q--;
    }
    return q;
}

static int word_items(struct comps *c, const int *t, int n, int r,
    struct item *w, int max)
{
    int *h;
    int q;
    int k;
    int i;
    int d;
    struct comp *o;

    h = malloc(sizeof(int) * (n + 1));
    if(h == NULL)
    {
        return 0;
    }
    k = 0;
    i = 0;
    while(i < n)
    {
        if(t[i] == r)
        {
            h[k] = height(&c->t[i]);
            k++;
        }
        i++;
    }
    qsort(h, k, sizeof(int), cmp_int);
    d = h[k / 2];
    free(h);
    q = 0;
    i = 0;
    while(i < n)
    {
        o = &c->t[i];
        if(t[i] == r)
        {
            if(height(o) < 0.7 * d || height(o) > 1.35 * d)
            {
                return 0;
            }
            if(q < max)
            {
                w[q].k = i;
                w[q].x0 = o->x0;
                w[q].x1 = o->x1;
                q++;
            }
        }
        i++;
    }
    qsort(w, q, sizeof(struct item), cmp_item);
    return word_trim(w, q, d);
}

static double read_parts(struct comps *c, Network *net, struct item *w,
    int e, char *r)
{
    struct comp *o;
    double s;
    double f;
    int j;

    o = &c->t[w->k];
    s = 0;
    j = 0;
    while(j < e)
    {
        r[j] = read_box(c, net, o->group, w->x0 + (w->x1 - w->x0 + 1) * j / e,
            o->y0, w->x0 + (w->x1 - w->x0 + 1) * (j + 1) / e - 1, o->y1, &f);
        s += f / e;
        j++;
    }
    return s;
}

static char *word_read(struct comps *c, Network *net, struct item *w, int q,
    double *confidence)
{
    char *r;
    char t[8];
    double a;
    double b;
    int i;
    int n;
    int e;
    struct comp *o;

    r = malloc(4 * q + 1);
    if(r == NULL)
    {
        return NULL;
    }
    *confidence = 0;
    n = 0;
    i = 0;
    while(i < q)
    {
        o = &c->t[w[i].k];
        o->group = -3 - w[i].k;
        a = read_parts(c, net, &w[i], 1, r + n);
        e = (int)floor(width(o) / (0.8 * height(o)) + 0.5);
        if(e > 4)
        {
            e = 4;
        }
        b = 0;
        if(width(o) > 1.3 * height(o) && e >= 2)
        {
            b = read_parts(c, net, &w[i], e, t);
        }
        if(b > a)
        {
            memcpy(r + n, t, e);
            n += e;
            *confidence += b / q;
        }
        else
        {
            n++;
            *confidence += a / q;
        }
        i++;
    }
    r[n] = '\0';
    return r;
}

static void words_find(struct comps *c, struct segment *s, Network *net,
    double m)
{
    struct item *w;
    int *t;
    int *f;
    int i;
    int j;
    int q;
    int l;
    char *r;
    double e;

    e = 0;
    t = malloc(sizeof(int) * (c->n + 1));
    f = malloc(sizeof(int) * (c->n + 1));
    l = s->grid->w;
    if(s->grid->h > l)
    {
        l = s->grid->h;
    }
    w = malloc(sizeof(struct item) * (4 * l + 4));
    s->words = malloc(sizeof(char *) * (c->n + 1));
    if(t == NULL || f == NULL || w == NULL || s->words == NULL)
    {
        free(t);
        free(f);
        free(w);
        return;
    }
    i = 0;
    while(i < c->n)
    {
        t[i] = i;
        f[i] = word_candidate(c, s, &c->t[i], m);
        i++;
    }
    i = 0;
    while(i < c->n)
    {
        j = i + 1;
        while(f[i] && j < c->n)
        {
            if(f[j] && near_word(&c->t[i], &c->t[j]))
            {
                t[find(t, i)] = find(t, j);
            }
            j++;
        }
        i++;
    }
    i = 0;
    while(i < c->n)
    {
        if(f[i])
        {
            f[i] = find(t, i);
        }
        else
        {
            f[i] = -1;
        }
        i++;
    }
    i = 0;
    while(i < c->n)
    {
        if(f[i] == i)
        {
            q = word_items(c, f, c->n, i, w, 4 * l + 4);
            if(q >= 3 && q <= 2 * l)
            {
                r = word_read(c, net, w, q, &e);
                if(r != NULL && (e < 0.9 || (int)strlen(r) > l))
                {
                    free(r);
                }
                else if(r != NULL)
                {
                    s->words[s->count] = r;
                    s->count++;
                }
            }
        }
        i++;
    }
    free(t);
    free(f);
    free(w);
}

static const int dirs[8][2] =
{
    {1, 0}, {-1, 0}, {0, 1}, {0, -1},
    {1, 1}, {-1, -1}, {1, -1}, {-1, 1}
};

static int distance(const char *a, int n, const char *b, int m, int *t)
{
    int i;
    int j;
    int x;
    int y;
    int z;

    j = 0;
    while(j <= m)
    {
        t[j] = j;
        j++;
    }
    i = 1;
    while(i <= n)
    {
        x = t[0];
        t[0] = i;
        j = 1;
        while(j <= m)
        {
            y = t[j];
            z = x;
            if(a[i - 1] != b[j - 1])
            {
                z++;
            }
            if(t[j] + 1 < z)
            {
                z = t[j] + 1;
            }
            if(t[j - 1] + 1 < z)
            {
                z = t[j - 1] + 1;
            }
            t[j] = z;
            x = y;
            j++;
        }
        i++;
    }
    return t[m];
}

static int line(const struct grid *g, int x, int y, int d, int m, char *b)
{
    int i;
    int u;
    int v;

    u = x + dirs[d][0] * (m - 1);
    v = y + dirs[d][1] * (m - 1);
    if(u < 0 || u >= g->w || v < 0 || v >= g->h)
    {
        return 0;
    }
    i = 0;
    while(i < m)
    {
        b[i] = g->cells[y + dirs[d][1] * i][x + dirs[d][0] * i];
        i++;
    }
    b[m] = '\0';
    return 1;
}

static void word_correct(const struct grid *g, char **word)
{
    struct match q;
    char *b;
    char *r;
    int *t;
    int n;
    int m;
    int k;
    int e;
    int x;
    int y;
    int d;

    n = (int)strlen(*word);
    if(n < 5 || solver(g, *word, &q))
    {
        return;
    }
    b = malloc(n + 3);
    r = malloc(n + 3);
    t = malloc(sizeof(int) * (n + 3));
    if(b == NULL || r == NULL || t == NULL)
    {
        free(b);
        free(r);
        free(t);
        return;
    }
    e = n / 4 + 1;
    m = n - 2;
    while(m <= n + 2)
    {
        y = 0;
        while(y < g->h)
        {
            x = 0;
            while(x < g->w)
            {
                d = 0;
                while(d < 8)
                {
                    if(line(g, x, y, d, m, b))
                    {
                        k = distance(*word, n, b, m, t);
                        if(k < e)
                        {
                            e = k;
                            memcpy(r, b, m + 1);
                        }
                    }
                    d++;
                }
                x++;
            }
            y++;
        }
        m++;
    }
    if(e <= n / 4)
    {
        free(*word);
        *word = r;
    }
    else
    {
        free(r);
    }
    free(b);
    free(t);
}

static struct grid *grid_new(int w, int h)
{
    struct grid *g;
    int i;

    g = calloc(1, sizeof(struct grid));
    if(g == NULL)
    {
        return NULL;
    }
    g->cells = calloc(h, sizeof(char *));
    if(g->cells == NULL)
    {
        free(g);
        return NULL;
    }
    g->w = w;
    i = 0;
    while(i < h)
    {
        g->cells[i] = calloc(w + 1, 1);
        if(g->cells[i] == NULL)
        {
            grid_free(g);
            return NULL;
        }
        g->h++;
        i++;
    }
    return g;
}

static struct segment *segment_grid(struct comps *c, double m)
{
    struct segment *s;
    double px;
    double py;
    int w;
    int h;
    int i;

    i = 0;
    while(i < c->n)
    {
        c->t[i].flag = is_letter(&c->t[i], m);
        i++;
    }
    px = pitch(c, m, 0);
    py = pitch(c, m, 1);
    if(px <= 0 || py <= 0)
    {
        return NULL;
    }
    lattice(c, m, px, py);
    s = calloc(1, sizeof(struct segment));
    if(s == NULL)
    {
        return NULL;
    }
    s->xs = clusters(c, px, 0, &w);
    s->ys = clusters(c, py, 1, &h);
    s->pitch = px;
    if(py < px)
    {
        s->pitch = py;
    }
    if(s->xs == NULL || s->ys == NULL || w < 2 || h < 2)
    {
        segment_free(s);
        return NULL;
    }
    s->grid = grid_new(w, h);
    if(s->grid == NULL)
    {
        segment_free(s);
        return NULL;
    }
    return s;
}

struct segment *segment_image(SDL_Surface *surface, Network *net)
{
    struct comps c;
    struct segment *s;
    double m;
    int i;

    if(surface == NULL || net == NULL
        || surface->format->format != SDL_PIXELFORMAT_RGBA32)
    {
        return NULL;
    }
    memset(&c, 0, sizeof(struct comps));
    s = NULL;
    if(comps_label(&c, surface))
    {
        m = letter_height(&c);
        if(m >= 6)
        {
            s = segment_grid(&c, m);
        }
        if(s != NULL)
        {
            cells_assign(&c, s, m);
            cells_read(&c, s, net);
            words_find(&c, s, net, m);
            i = 0;
            while(i < s->count)
            {
                word_correct(s->grid, &s->words[i]);
                i++;
            }
        }
    }
    free(c.t);
    free(c.labels);
    return s;
}

int segment_save(const struct segment *segment, const char *grid_path,
    const char *words_path)
{
    FILE *f;
    int i;

    f = fopen(grid_path, "w");
    if(f == NULL)
    {
        return 0;
    }
    i = 0;
    while(i < segment->grid->h)
    {
        fprintf(f, "%s\n", segment->grid->cells[i]);
        i++;
    }
    fclose(f);
    if(words_path == NULL)
    {
        return 1;
    }
    f = fopen(words_path, "w");
    if(f == NULL)
    {
        return 0;
    }
    i = 0;
    while(i < segment->count)
    {
        fprintf(f, "%s\n", segment->words[i]);
        i++;
    }
    fclose(f);
    return 1;
}

void segment_free(struct segment *segment)
{
    int i;

    if(segment == NULL)
    {
        return;
    }
    grid_free(segment->grid);
    free(segment->xs);
    free(segment->ys);
    i = 0;
    while(i < segment->count)
    {
        free(segment->words[i]);
        i++;
    }
    free(segment->words);
    free(segment);
}
