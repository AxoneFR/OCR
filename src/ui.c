#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL2/SDL_image.h>
#include "../include/ui.h"
#include "../include/image_proc/binarization.h"
#include "../include/image_proc/rotation.h"

static const double colors[6][3] =
{
    {0.90, 0.30, 0.25}, {0.20, 0.55, 0.90}, {0.25, 0.70, 0.35},
    {0.95, 0.65, 0.15}, {0.60, 0.35, 0.80}, {0.10, 0.70, 0.70}
};

static void ui_status(struct ui *ui, const char *format, ...)
{
    va_list a;
    char *s;

    va_start(a, format);
    s = g_strdup_vprintf(format, a);
    va_end(a);
    gtk_label_set_text(GTK_LABEL(ui->status), s);
    g_free(s);
}

static GdkPixbuf *ui_pixbuf(SDL_Surface *surface)
{
    GdkPixbuf *p;
    GdkPixbuf *c;

    p = gdk_pixbuf_new_from_data(surface->pixels, GDK_COLORSPACE_RGB, TRUE,
        8, surface->w, surface->h, surface->pitch, NULL, NULL);
    if(p == NULL)
    {
        return NULL;
    }
    c = gdk_pixbuf_copy(p);
    g_object_unref(p);
    return c;
}

static void ui_set_surface(struct ui *ui, SDL_Surface *surface, int stage)
{
    if(ui->surface != NULL && ui->surface != surface)
    {
        SDL_FreeSurface(ui->surface);
    }
    if(ui->pixbuf != NULL)
    {
        g_object_unref(ui->pixbuf);
    }
    ui->surface = surface;
    ui->pixbuf = ui_pixbuf(surface);
    ui->stage = stage;
    ui->ocr = 0;
    gtk_stack_set_visible_child_name(GTK_STACK(ui->stack), "image");
    gtk_widget_queue_draw(ui->image_area);
}

static SDL_Surface *ui_load(const char *path)
{
    SDL_Surface *l;
    SDL_Surface *s;

    l = IMG_Load(path);
    if(l == NULL)
    {
        return NULL;
    }
    s = SDL_ConvertSurfaceFormat(l, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(l);
    return s;
}

static char *ui_choose(struct ui *ui, const char *title,
    GtkFileChooserAction action, int images)
{
    GtkWidget *d;
    GtkFileFilter *f;
    const char *b;
    char *p;

    if(action == GTK_FILE_CHOOSER_ACTION_SAVE)
    {
        b = "_Enregistrer";
    }
    else
    {
        b = "_Ouvrir";
    }
    d = gtk_file_chooser_dialog_new(title, GTK_WINDOW(ui->window), action,
        "_Annuler", GTK_RESPONSE_CANCEL, b, GTK_RESPONSE_ACCEPT, NULL);
    if(images)
    {
        f = gtk_file_filter_new();
        gtk_file_filter_set_name(f, "Images");
        gtk_file_filter_add_pixbuf_formats(f);
        gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(d), f);
    }
    if(action == GTK_FILE_CHOOSER_ACTION_SAVE)
    {
        gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(d),
            TRUE);
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(d),
            "resultat.png");
    }
    p = NULL;
    if(gtk_dialog_run(GTK_DIALOG(d)) == GTK_RESPONSE_ACCEPT)
    {
        p = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
    }
    gtk_widget_destroy(d);
    return p;
}

static int ui_open_image(struct ui *ui, const char *path)
{
    SDL_Surface *s;
    char *n;

    s = ui_load(path);
    if(s == NULL)
    {
        ui_status(ui, "Impossible d'ouvrir l'image : %s", IMG_GetError());
        return 0;
    }
    g_free(ui->path);
    ui->path = g_strdup(path);
    ui_set_surface(ui, s, 0);
    n = g_path_get_basename(path);
    ui_status(ui, "Image chargée : %s (%dx%d).", n, s->w, s->h);
    g_free(n);
    return 1;
}

static int ui_open_grid(struct ui *ui, const char *path)
{
    struct grid *g;

    g = grid_load(path);
    if(g == NULL)
    {
        ui_status(ui, "Grille invalide : toutes les lignes doivent avoir "
            "la même longueur.");
        return 0;
    }
    grid_free(ui->grid);
    ui->grid = g;
    ui->count = 0;
    ui->ocr = 0;
    gtk_widget_queue_draw(ui->image_area);
    gtk_label_set_text(GTK_LABEL(ui->results), "");
    gtk_stack_set_visible_child_name(GTK_STACK(ui->stack), "grid");
    gtk_widget_queue_draw(ui->grid_area);
    ui_status(ui, "Grille chargée : %d colonnes, %d lignes.", g->w, g->h);
    return 1;
}

static void ui_open_segment(struct ui *ui, struct segment *segment)
{
    segment_free(ui->segment);
    grid_free(ui->grid);
    ui->segment = segment;
    ui->grid = segment->grid;
    segment->grid = NULL;
    ui->count = 0;
    ui->ocr = 1;
    gtk_widget_queue_draw(ui->grid_area);
    gtk_widget_queue_draw(ui->image_area);
}

static int ui_count_found(struct ui *ui)
{
    int n;
    int i;

    n = 0;
    i = 0;
    while(i < ui->count)
    {
        if(ui->found[i].ok)
        {
            n++;
        }
        i++;
    }
    return n;
}

static int ui_gray(struct ui *ui)
{
    SDL_Surface *s;

    if(ui->path == NULL)
    {
        ui_status(ui, "Ouvrez d'abord une image.");
        return 0;
    }
    s = load_grayscale(ui->path);
    if(s == NULL)
    {
        ui_status(ui, "Conversion en niveaux de gris impossible.");
        return 0;
    }
    ui_set_surface(ui, s, 1);
    ui_status(ui, "Niveaux de gris appliqués.");
    return 1;
}

static int ui_binarize(struct ui *ui)
{
    int t;

    if(ui->stage < 1 && !ui_gray(ui))
    {
        return 0;
    }
    t = otsu_threshold(ui->surface);
    apply_threshold(ui->surface, t);
    if(ui->stage < 2)
    {
        ui_set_surface(ui, ui->surface, 2);
    }
    else
    {
        ui_set_surface(ui, ui->surface, ui->stage);
    }
    ui_status(ui, "Binarisation (Otsu) : seuil %d.", t);
    return 1;
}

static int ui_clean(struct ui *ui)
{
    if(ui->stage < 2 && !ui_binarize(ui))
    {
        return 0;
    }
    remove_isolated(ui->surface);
    if(ui->stage < 3)
    {
        ui_set_surface(ui, ui->surface, 3);
    }
    else
    {
        ui_set_surface(ui, ui->surface, ui->stage);
    }
    ui_status(ui, "Pixels isolés supprimés.");
    return 1;
}

static int ui_auto(struct ui *ui)
{
    SDL_Surface *s;
    double a;

    if(ui->stage >= 4)
    {
        ui_status(ui, "L'image est déjà redressée.");
        return 1;
    }
    if(ui->stage < 3 && !ui_clean(ui))
    {
        return 0;
    }
    a = calculate_angle(ui->surface);
    s = auto_rotate_image(ui->surface, ui->path);
    if(s == NULL)
    {
        ui_status(ui, "Rotation automatique impossible.");
        return 0;
    }
    ui_set_surface(ui, s, 4);
    ui_status(ui, "Rotation automatique : inclinaison de %.1f°.", a);
    return 1;
}

static void on_open(GtkWidget *widget, gpointer data)
{
    struct ui *u;
    char *p;

    (void)widget;
    u = data;
    p = ui_choose(u, "Ouvrir une image", GTK_FILE_CHOOSER_ACTION_OPEN, 1);
    if(p != NULL)
    {
        ui_open_image(u, p);
        g_free(p);
    }
}

static void on_reset(GtkWidget *widget, gpointer data)
{
    struct ui *u;
    char *p;

    (void)widget;
    u = data;
    if(u->path == NULL)
    {
        ui_status(u, "Ouvrez d'abord une image.");
        return;
    }
    p = g_strdup(u->path);
    ui_open_image(u, p);
    g_free(p);
}

static void on_gray(GtkWidget *widget, gpointer data)
{
    (void)widget;
    ui_gray(data);
}

static void on_binarize(GtkWidget *widget, gpointer data)
{
    (void)widget;
    ui_binarize(data);
}

static void on_clean(GtkWidget *widget, gpointer data)
{
    (void)widget;
    ui_clean(data);
}

static void on_auto(GtkWidget *widget, gpointer data)
{
    (void)widget;
    ui_auto(data);
}

static void on_all(GtkWidget *widget, gpointer data)
{
    struct ui *u;

    (void)widget;
    u = data;
    if(ui_gray(u) && ui_binarize(u) && ui_clean(u))
    {
        ui_auto(u);
    }
}

static void on_rotate(GtkWidget *widget, gpointer data)
{
    struct ui *u;
    SDL_Surface *s;
    double a;

    (void)widget;
    u = data;
    if(u->surface == NULL)
    {
        ui_status(u, "Ouvrez d'abord une image.");
        return;
    }
    a = gtk_spin_button_get_value(GTK_SPIN_BUTTON(u->angle));
    s = rotate_image(u->surface, a);
    if(s == NULL)
    {
        ui_status(u, "Rotation impossible.");
        return;
    }
    ui_set_surface(u, s, u->stage);
    ui_status(u, "Rotation manuelle de %.1f°.", a);
}

static void on_grid_open(GtkWidget *widget, gpointer data)
{
    struct ui *u;
    char *p;

    (void)widget;
    u = data;
    p = ui_choose(u, "Ouvrir une grille", GTK_FILE_CHOOSER_ACTION_OPEN, 0);
    if(p != NULL)
    {
        ui_open_grid(u, p);
        g_free(p);
    }
}

static void ui_results(struct ui *ui)
{
    GString *r;
    struct found *f;
    int i;

    r = g_string_new(NULL);
    i = 0;
    while(i < ui->count)
    {
        f = &ui->found[i];
        if(f->ok)
        {
            g_string_append_printf(r, "%s  (%d,%d)(%d,%d)\n", f->word,
                f->match.x0, f->match.y0, f->match.x1, f->match.y1);
        }
        else
        {
            g_string_append_printf(r, "%s  Not Found\n", f->word);
        }
        i++;
    }
    gtk_label_set_text(GTK_LABEL(ui->results), r->str);
    g_string_free(r, TRUE);
}

static void on_solve(GtkWidget *widget, gpointer data)
{
    struct ui *u;
    struct found *f;
    char *t;
    char *w;
    int n;

    (void)widget;
    u = data;
    if(u->grid == NULL)
    {
        ui_status(u, "Ouvrez d'abord une grille.");
        return;
    }
    t = g_strdup(gtk_entry_get_text(GTK_ENTRY(u->entry)));
    u->count = 0;
    n = 0;
    w = strtok(t, " ,;\t\n");
    while(w != NULL && u->count < UI_MAX_WORDS)
    {
        f = &u->found[u->count];
        g_strlcpy(f->word, w, UI_WORD_LEN);
        word_upper(f->word);
        f->ok = solver(u->grid, f->word, &f->match);
        if(f->ok)
        {
            n++;
        }
        u->count++;
        w = strtok(NULL, " ,;\t\n");
    }
    g_free(t);
    ui_results(u);
    if(u->ocr)
    {
        gtk_stack_set_visible_child_name(GTK_STACK(u->stack), "image");
    }
    else
    {
        gtk_stack_set_visible_child_name(GTK_STACK(u->stack), "grid");
    }
    gtk_widget_queue_draw(u->grid_area);
    gtk_widget_queue_draw(u->image_area);
    ui_status(u, "%d mot(s) trouvé(s) sur %d.", n, u->count);
}

static void ui_message(cairo_t *cr, double width, double height,
    const char *text)
{
    cairo_text_extents_t e;

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
        CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 16);
    cairo_set_source_rgb(cr, 0.60, 0.60, 0.62);
    cairo_text_extents(cr, text, &e);
    cairo_move_to(cr, (width - e.width) / 2 - e.x_bearing,
        (height - e.height) / 2 - e.y_bearing);
    cairo_show_text(cr, text);
}

static void ui_draw_overlay(struct ui *ui, cairo_t *cr)
{
    struct match *m;
    const double *c;
    double *x;
    double *y;
    int i;

    if(!ui->ocr || ui->segment == NULL)
    {
        return;
    }
    x = ui->segment->xs;
    y = ui->segment->ys;
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    i = 0;
    while(i < ui->count)
    {
        if(ui->found[i].ok)
        {
            m = &ui->found[i].match;
            c = colors[i % 6];
            cairo_set_line_width(cr, ui->segment->pitch * 0.8);
            cairo_set_source_rgba(cr, c[0], c[1], c[2], 0.3);
            cairo_move_to(cr, x[m->x0], y[m->y0]);
            cairo_line_to(cr, x[m->x1], y[m->y1]);
            cairo_stroke(cr);
        }
        i++;
    }
}

static gboolean on_draw_image(GtkWidget *widget, cairo_t *cr, gpointer data)
{
    struct ui *u;
    double a;
    double b;
    double w;
    double h;
    double k;

    u = data;
    a = gtk_widget_get_allocated_width(widget);
    b = gtk_widget_get_allocated_height(widget);
    cairo_set_source_rgb(cr, 0.118, 0.122, 0.133);
    cairo_paint(cr);
    if(u->pixbuf == NULL)
    {
        ui_message(cr, a, b, "Ouvrez une image pour commencer.");
        return FALSE;
    }
    w = gdk_pixbuf_get_width(u->pixbuf);
    h = gdk_pixbuf_get_height(u->pixbuf);
    k = (a - 20) / w;
    if((b - 20) / h < k)
    {
        k = (b - 20) / h;
    }
    if(k <= 0)
    {
        return FALSE;
    }
    cairo_translate(cr, (a - w * k) / 2, (b - h * k) / 2);
    cairo_scale(cr, k, k);
    gdk_cairo_set_source_pixbuf(cr, u->pixbuf, 0, 0);
    cairo_paint(cr);
    ui_draw_overlay(u, cr);
    return FALSE;
}

static void ui_draw_matches(struct ui *ui, cairo_t *cr, double x, double y,
    double k)
{
    struct match *m;
    const double *c;
    int i;

    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_width(cr, k * 0.75);
    i = 0;
    while(i < ui->count)
    {
        if(ui->found[i].ok)
        {
            m = &ui->found[i].match;
            c = colors[i % 6];
            cairo_set_source_rgba(cr, c[0], c[1], c[2], 0.55);
            cairo_move_to(cr, x + (m->x0 + 0.5) * k, y + (m->y0 + 0.5) * k);
            cairo_line_to(cr, x + (m->x1 + 0.5) * k, y + (m->y1 + 0.5) * k);
            cairo_stroke(cr);
        }
        i++;
    }
}

static void ui_draw_letters(struct ui *ui, cairo_t *cr, double x, double y,
    double k)
{
    cairo_text_extents_t e;
    char s[2];
    int i;
    int j;

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL,
        CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, k * 0.5);
    cairo_set_source_rgb(cr, 0.92, 0.92, 0.92);
    s[1] = '\0';
    j = 0;
    while(j < ui->grid->h)
    {
        i = 0;
        while(i < ui->grid->w)
        {
            s[0] = ui->grid->cells[j][i];
            cairo_text_extents(cr, s, &e);
            cairo_move_to(cr, x + (i + 0.5) * k - e.width / 2 - e.x_bearing,
                y + (j + 0.5) * k - e.height / 2 - e.y_bearing);
            cairo_show_text(cr, s);
            i++;
        }
        j++;
    }
}

static gboolean on_draw_grid(GtkWidget *widget, cairo_t *cr, gpointer data)
{
    struct ui *u;
    double a;
    double b;
    double k;
    double x;
    double y;

    u = data;
    a = gtk_widget_get_allocated_width(widget);
    b = gtk_widget_get_allocated_height(widget);
    cairo_set_source_rgb(cr, 0.118, 0.122, 0.133);
    cairo_paint(cr);
    if(u->grid == NULL)
    {
        ui_message(cr, a, b, "Ouvrez une grille (fichier texte).");
        return FALSE;
    }
    k = (a - 40) / u->grid->w;
    if((b - 40) / u->grid->h < k)
    {
        k = (b - 40) / u->grid->h;
    }
    if(k <= 0)
    {
        return FALSE;
    }
    x = (a - k * u->grid->w) / 2;
    y = (b - k * u->grid->h) / 2;
    cairo_set_source_rgb(cr, 0.35, 0.35, 0.37);
    cairo_set_line_width(cr, 1);
    cairo_rectangle(cr, x, y, k * u->grid->w, k * u->grid->h);
    cairo_stroke(cr);
    ui_draw_matches(u, cr, x, y, k);
    ui_draw_letters(u, cr, x, y, k);
    return FALSE;
}

static void on_save(GtkWidget *widget, gpointer data)
{
    struct ui *u;
    cairo_surface_t *s;
    cairo_t *cr;
    char *p;

    (void)widget;
    u = data;
    if(u->pixbuf == NULL)
    {
        ui_status(u, "Aucune image à enregistrer.");
        return;
    }
    p = ui_choose(u, "Enregistrer l'image", GTK_FILE_CHOOSER_ACTION_SAVE, 0);
    if(p == NULL)
    {
        return;
    }
    s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
        gdk_pixbuf_get_width(u->pixbuf), gdk_pixbuf_get_height(u->pixbuf));
    cr = cairo_create(s);
    gdk_cairo_set_source_pixbuf(cr, u->pixbuf, 0, 0);
    cairo_paint(cr);
    ui_draw_overlay(u, cr);
    cairo_destroy(cr);
    if(cairo_surface_write_to_png(s, p) == CAIRO_STATUS_SUCCESS)
    {
        ui_status(u, "Image enregistrée.");
    }
    else
    {
        ui_status(u, "Échec de l'enregistrement.");
    }
    cairo_surface_destroy(s);
    g_free(p);
}

static void on_ocr(GtkWidget *widget, gpointer data)
{
    struct ui *u;
    struct segment *s;
    GString *t;
    int i;

    (void)widget;
    u = data;
    if(u->path == NULL)
    {
        ui_status(u, "Ouvrez d'abord une image.");
        return;
    }
    if(u->stage < 4
        && !(ui_gray(u) && ui_binarize(u) && ui_clean(u) && ui_auto(u)))
    {
        return;
    }
    if(u->net == NULL)
    {
        u->net = load_network(SAVED_N_DIR "net_letters");
    }
    if(u->net == NULL)
    {
        ui_status(u, "Réseau introuvable : " SAVED_N_DIR "net_letters "
            "(lancez ./ocr depuis la racine du projet).");
        return;
    }
    s = segment_image(u->surface, u->net);
    if(s == NULL)
    {
        ui_status(u, "Aucune grille détectée dans l'image.");
        return;
    }
    ui_open_segment(u, s);
    t = g_string_new(NULL);
    i = 0;
    while(i < s->count)
    {
        if(i > 0)
        {
            g_string_append_c(t, ' ');
        }
        g_string_append(t, s->words[i]);
        i++;
    }
    gtk_entry_set_text(GTK_ENTRY(u->entry), t->str);
    g_string_free(t, TRUE);
    on_solve(NULL, u);
    ui_status(u, "Grille lue : %d x %d, %d mot(s) trouvé(s) sur %d.",
        u->grid->w, u->grid->h, ui_count_found(u), u->count);
}

static void on_grid_save(GtkWidget *widget, gpointer data)
{
    struct ui *u;
    char *p;
    char *d;
    char *w;
    FILE *f;
    int i;

    (void)widget;
    u = data;
    if(u->grid == NULL)
    {
        ui_status(u, "Aucune grille à enregistrer.");
        return;
    }
    p = ui_choose(u, "Enregistrer la grille", GTK_FILE_CHOOSER_ACTION_SAVE, 0);
    if(p == NULL)
    {
        return;
    }
    f = fopen(p, "w");
    if(f == NULL)
    {
        ui_status(u, "Impossible d'écrire la grille.");
        g_free(p);
        return;
    }
    i = 0;
    while(i < u->grid->h)
    {
        fprintf(f, "%s\n", u->grid->cells[i]);
        i++;
    }
    fclose(f);
    d = g_path_get_dirname(p);
    w = g_build_filename(d, "words.txt", NULL);
    f = fopen(w, "w");
    i = 0;
    while(f != NULL && i < u->count)
    {
        fprintf(f, "%s\n", u->found[i].word);
        i++;
    }
    if(f != NULL)
    {
        fclose(f);
    }
    ui_status(u, "Grille enregistrée (liste des mots dans words.txt).");
    g_free(w);
    g_free(d);
    g_free(p);
}

static GtkWidget *ui_button(GtkWidget *box, const char *label,
    GCallback callback, struct ui *ui)
{
    GtkWidget *b;

    b = gtk_button_new_with_label(label);
    g_signal_connect(b, "clicked", callback, ui);
    gtk_box_pack_start(GTK_BOX(box), b, FALSE, FALSE, 0);
    return b;
}

static void ui_title(GtkWidget *box, const char *text)
{
    GtkWidget *l;
    char *m;

    l = gtk_label_new(NULL);
    m = g_markup_printf_escaped("<b>%s</b>", text);
    gtk_label_set_markup(GTK_LABEL(l), m);
    g_free(m);
    gtk_label_set_xalign(GTK_LABEL(l), 0);
    gtk_widget_set_margin_top(l, 6);
    gtk_box_pack_start(GTK_BOX(box), l, FALSE, FALSE, 0);
}

static void ui_build_image(struct ui *ui, GtkWidget *box)
{
    GtkWidget *r;
    GtkWidget *b;

    ui_title(box, "Image");
    ui_button(box, "Ouvrir une image…", G_CALLBACK(on_open), ui);
    ui_button(box, "Niveaux de gris", G_CALLBACK(on_gray), ui);
    ui_button(box, "Binarisation (Otsu)", G_CALLBACK(on_binarize), ui);
    ui_button(box, "Suppression du bruit", G_CALLBACK(on_clean), ui);
    ui_button(box, "Rotation automatique", G_CALLBACK(on_auto), ui);
    r = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    ui->angle = gtk_spin_button_new_with_range(-180, 180, 0.5);
    gtk_spin_button_set_digits(GTK_SPIN_BUTTON(ui->angle), 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(ui->angle), 0);
    gtk_box_pack_start(GTK_BOX(r), ui->angle, TRUE, TRUE, 0);
    b = gtk_button_new_with_label("Pivoter");
    g_signal_connect(b, "clicked", G_CALLBACK(on_rotate), ui);
    gtk_box_pack_start(GTK_BOX(r), b, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), r, FALSE, FALSE, 0);
    ui_button(box, "Tout appliquer", G_CALLBACK(on_all), ui);
    ui_button(box, "Réinitialiser", G_CALLBACK(on_reset), ui);
    ui_button(box, "Enregistrer l'image…", G_CALLBACK(on_save), ui);
}

static void ui_build_grid(struct ui *ui, GtkWidget *box)
{
    GtkWidget *s;
    GtkWidget *b;

    ui_title(box, "Grille");
    b = ui_button(box, "Lire la grille (OCR)", G_CALLBACK(on_ocr), ui);
    gtk_style_context_add_class(gtk_widget_get_style_context(b),
        "suggested-action");
    ui_button(box, "Ouvrir une grille…", G_CALLBACK(on_grid_open), ui);
    ui_button(box, "Enregistrer la grille…", G_CALLBACK(on_grid_save), ui);
    ui->entry = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(ui->entry), 1);
    gtk_entry_set_placeholder_text(GTK_ENTRY(ui->entry),
        "Mots séparés par des espaces");
    g_signal_connect(ui->entry, "activate", G_CALLBACK(on_solve), ui);
    gtk_box_pack_start(GTK_BOX(box), ui->entry, FALSE, FALSE, 0);
    ui_button(box, "Chercher", G_CALLBACK(on_solve), ui);
    s = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(s),
        GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    ui->results = gtk_label_new("");
    gtk_label_set_selectable(GTK_LABEL(ui->results), TRUE);
    gtk_label_set_xalign(GTK_LABEL(ui->results), 0);
    gtk_label_set_yalign(GTK_LABEL(ui->results), 0);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(s), 100);
    gtk_container_add(GTK_CONTAINER(s), ui->results);
    gtk_box_pack_start(GTK_BOX(box), s, TRUE, TRUE, 0);
    ui->status = gtk_label_new("Ouvrez une image ou une grille.");
    gtk_label_set_line_wrap(GTK_LABEL(ui->status), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(ui->status), 24);
    gtk_label_set_xalign(GTK_LABEL(ui->status), 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->status),
        "status");
    gtk_box_pack_end(GTK_BOX(box), ui->status, FALSE, FALSE, 0);
}

static void ui_build_view(struct ui *ui, GtkWidget *box)
{
    GtkWidget *w;

    ui->stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(ui->stack),
        GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    ui->image_area = gtk_drawing_area_new();
    g_signal_connect(ui->image_area, "draw", G_CALLBACK(on_draw_image), ui);
    ui->grid_area = gtk_drawing_area_new();
    g_signal_connect(ui->grid_area, "draw", G_CALLBACK(on_draw_grid), ui);
    gtk_stack_add_titled(GTK_STACK(ui->stack), ui->image_area, "image",
        "Image");
    gtk_stack_add_titled(GTK_STACK(ui->stack), ui->grid_area, "grid",
        "Grille");
    w = gtk_stack_switcher_new();
    gtk_stack_switcher_set_stack(GTK_STACK_SWITCHER(w), GTK_STACK(ui->stack));
    gtk_widget_set_halign(w, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(w, 6);
    gtk_widget_set_margin_bottom(w, 6);
    gtk_box_pack_start(GTK_BOX(box), w, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ui->stack, TRUE, TRUE, 0);
}

static const char *css =
    "window { background-color: #1e1f22; color: #e4e4e6; }"
    ".sidebar { background-color: #26272b; padding: 12px; }"
    "label { color: #e4e4e6; }"
    ".status { color: #9a9ba1; }"
    "separator { background-color: #3a3b40; min-width: 1px; min-height: 1px; }"
    "button { background-image: none; background-color: #34353a;"
    " color: #e4e4e6; border: 1px solid #45464c; border-radius: 6px;"
    " box-shadow: none; text-shadow: none; -gtk-icon-shadow: none; }"
    "button label { color: #e4e4e6; }"
    "button:hover { background-color: #3f4046; }"
    "button:active, button:checked { background-color: #4b4c53; }"
    "button.suggested-action { background-color: #3d6fd8;"
    " border-color: #3d6fd8; }"
    "button.suggested-action:hover { background-color: #4a7be0; }"
    "button.suggested-action label { color: #ffffff; }"
    "entry, spinbutton { background-image: none; background-color: #2c2d31;"
    " color: #e4e4e6; border: 1px solid #45464c; box-shadow: none;"
    " caret-color: #e4e4e6; }"
    "spinbutton entry { border: none; background-color: transparent; }"
    "spinbutton button { border: none; border-left: 1px solid #45464c;"
    " border-radius: 0; background-color: transparent; color: #e4e4e6; }"
    "entry selection, label selection { background-color: #3d6fd8;"
    " color: #ffffff; }"
    "scrolledwindow, viewport { background-color: transparent; }";

static void ui_theme(void)
{
    GtkCssProvider *p;

    g_object_set(gtk_settings_get_default(),
        "gtk-application-prefer-dark-theme", TRUE, NULL);
    p = gtk_css_provider_new();
    gtk_css_provider_load_from_data(p, css, -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(p), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(p);
}

static void ui_free(struct ui *ui)
{
    if(ui->surface != NULL)
    {
        SDL_FreeSurface(ui->surface);
    }
    if(ui->pixbuf != NULL)
    {
        g_object_unref(ui->pixbuf);
    }
    grid_free(ui->grid);
    segment_free(ui->segment);
    free(ui->net);
    g_free(ui->path);
    free(ui);
}

int ui_run(int argc, char **argv)
{
    struct ui *u;
    GtkWidget *p;
    GtkWidget *l;
    GtkWidget *r;

    gtk_init(&argc, &argv);
    ui_theme();
    u = calloc(1, sizeof(struct ui));
    if(u == NULL)
    {
        return 1;
    }
    u->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(u->window), "OCR Word Search Solver");
    gtk_window_set_default_size(GTK_WINDOW(u->window), 1100, 720);
    g_signal_connect(u->window, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    p = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_container_add(GTK_CONTAINER(u->window), p);
    l = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_size_request(l, 280, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(l), "sidebar");
    gtk_box_pack_end(GTK_BOX(p), l, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(p),
        gtk_separator_new(GTK_ORIENTATION_VERTICAL), FALSE, FALSE, 0);
    r = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_pack_start(GTK_BOX(p), r, TRUE, TRUE, 0);
    ui_build_image(u, l);
    gtk_box_pack_start(GTK_BOX(l),
        gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 6);
    ui_build_grid(u, l);
    ui_build_view(u, r);
    gtk_widget_show_all(u->window);
    if(argc > 1)
    {
        ui_open_image(u, argv[1]);
    }
    if(argc > 2)
    {
        ui_open_grid(u, argv[2]);
    }
    gtk_main();
    ui_free(u);
    return 0;
}
