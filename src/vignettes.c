#include <stdlib.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <math.h>
#include "binarization.h"
#include "../include/solver/grid.h"
#include "../include/solver/solver.h"


/* allocate a tab of h lines of w */

unsigned char **tab_alloc(int w, int h)
{
	unsigned char **tab = malloc(h * sizeof (unsigned char *));

	if (tab == NULL)
	{
		printf("malloc error\n");
		return NULL;
	}

	for (int y = 0; y < h; y++)
	{
		tab[y] = malloc(w);

		/* If error, free the line already allocated*/

		if (tab[y] == NULL)
		{
			printf("malloc error\n");
			for (int i = 0; i < y; i++)
			{
				free(tab[i]);
			}

			free(tab);
			return NULL;
		}

	}

	return tab;
}

/* free a tab allocated with tab_alloc */

void free_tab(unsigned char **tab, int h)
{
	for  (int y = 0; y < h; y++)
	{
		free(tab[y]);
	}

	free(tab);
}

/* conv a black and white surface into a tab, 1 = ink, 0 = background */

unsigned char **surface_to_tab(SDL_Surface *surface)
{
	int w = surface->w;
	int h = surface->h;
	unsigned char **tab = tab_alloc(w, h);

	if (tab == NULL)
	{
		return NULL;
	}

	for (int y = 0; y < h; y++)
	{
		for (int x = 0; x < w; x++)
		{
			Uint8 *p = (Uint8 *)surface->pixels + y * surface->pitch + 4 * x;

			/* only black and white, so red is enough */

			tab[y][x] = (p[0] == 0);
		}

	}

	return tab;
}

/* find the middle of each ink line, return how many */

int find_lines(int *compte, int n, int min, int *sortie, int max)
{
	int k = 0;
	int i  = 0;

	while (i < n)
	{
		if (compte[i] >= min)
		{

			int depart  = i;

			while (i < n)
			{
				if (compte[i] < min)
				{
					break;
				}

				i++;
			}

			if (k < max)
			{
				sortie[k] = (depart + i - 1) / 2;
				k++;
			}

		}

		else
		{
			i++;
		}

	}

	return k;
}

/* find the start and the end of each ink group, return how many */

int find_runs(int *compte, int n, int min, int *start, int *end, int max)
{
	int k = 0;
	int i  = 0;

	while (i < n)
	{
		if (compte[i] >= min)
		{
			int depart = i;

			while (i < n)
			{
				if (compte[i] < min)
				{
					break;
				}

				i++;
			}

			if (k < max)
			{
				start[k] = depart;
				end[k] = i - 1;
				k++;
			}

		}
		else
		{
			i++;
		}

	}

	return k;
}

/* count the ink pixels in a zone */

int region_ink(unsigned char **bin, int x0, int y0, int x1, int y1)
{
	int total = 0;

	for (int y = y0; y < y1; y++)
	{
		for (int x = x0; x < x1; x++)
		{
			total += bin[y][x];
		}

	}

	return total;
}

/* 1 if the point is in the zone, else 0 */

int in_zone(int x, int y, int x0, int y0, int x1, int y1)
{
	if (x < x0)
	{
		return 0;
	}

	if (x >= x1)
	{
		return 0;
	}

	if (y < y0)
	{
		return 0;
	}

	if (y >= y1)
	{
		return 0;
	}

	return 1;
}

/* save the letter of a zone in a png, -1 if no ink */

int save_vign(unsigned char **bin, int x0, int y0, int x1, int y1, char *paste)
{
	/* the box starts empty */

	int x_min  = x1;
	int y_min = y1;
	int x_max = x0 - 1;
	int y_max = y0 - 1;

	/* find the box around the ink */

	for (int y = y0; y < y1; y++)
	{
		for (int x = x0; x < x1; x++)
		{
			if (bin[y][x])
			{
				if (x < x_min)
				{
					x_min = x;
				}

				if (x > x_max)
				{
					x_max = x;
				}

				if (y < y_min)
				{
					y_min = y;
				}

				if (y > y_max)
				{
					y_max = y;
				}

			}

		}

	}

	/* no ink, so -1 */

	if (x_max < x_min)
	{
		return -1;
	}

	/* a square around the letter, with a white border */

	int w_box = x_max - x_min + 1;
	int h_box = y_max - y_min + 1;
	int cote = w_box + 4;

	if (h_box > w_box)
	{
		cote = h_box + 4;
	}

	int decal_x  = x_min - (cote - w_box) / 2;
	int decal_y = y_min - (cote - h_box) / 2;

	/* draw the letter, black on white */

	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, cote, cote, 32, SDL_PIXELFORMAT_RGBA32);
	if (s == NULL)
	{
		return -1;
	}

	Uint32 noir = SDL_MapRGBA(s->format, 0, 0, 0, 255);
	Uint32 blanc = SDL_MapRGBA(s->format, 255, 255, 255, 255);

	for (int y = 0; y < cote; y++)
	{
		Uint32 *ligne = (Uint32 *)((Uint8 *)s->pixels + y * s->pitch);

		for (int x = 0; x < cote; x++)
		{
			int sx = decal_x + x;
			int sy = decal_y + y;
			int ink = in_zone(sx, sy, x0, y0, x1, y1);

			if (ink == 1)
			{
				ink = bin[sy][sx];
			}

			ligne[x] = blanc;

			if (ink == 1)
			{
				ligne[x] = noir;
			}
		}

	}

	/* save */

	int res = IMG_SavePNG(s, paste);
	SDL_FreeSurface(s);
	if (res == 0)
	{
		return 0;
	}

	return -1;
}

/* put a pixel, nothing if it is outside */

void put_pixel(SDL_Surface *s, int x, int y, Uint32 couleur)
{
	if (in_zone(x, y, 0, 0, s->w, s->h) == 0)
	{
		return;
	}

	*(Uint32 *)((Uint8 *)s->pixels + y * s->pitch + 4 * x) = couleur;
}

/* draw the 4 sides of a rectangle */

void draw_rect(SDL_Surface *s, int x0, int y0, int x1, int y1, Uint32 couleur)
{
	for (int x = x0; x <= x1; x++)
	{
		put_pixel(s, x, y0, couleur);
		put_pixel(s, x, y1, couleur);
	}

	for (int y = y0; y <= y1; y++)
	{
		put_pixel(s, x0, y, couleur);
		put_pixel(s, x1, y, couleur);
	}

}

/* find the box around the ink (box = x0, y0, x1, y1), -1 if no ink */

int ink_box(unsigned char **bin, int x0, int y0, int x1, int y1, int *box)
{
	box[0] = x1;
	box[1] = y1;
	box[2] = x0 - 1;
	box[3] = y0 - 1;

	for  (int y = y0; y < y1; y++)
	{
		for (int x = x0; x < x1; x++)
		{
			if (bin[y][x])
			{
				if (x < box[0])
				{
					box[0] = x;
				}

				if (x > box[2])
				{
					box[2] = x;
				}

				if (y < box[1])
				{
					box[1] = y;
				}

				if (y > box[3])
				{
					box[3] = y;
				}

			}

		}

	}

	if (box[2] < box[0])
	{
		return -1;
	}

	return 0;
}

/* fill the 784 inputs of the network with the letter, 1.0 = ink. img = same picture for the png */

int vign_28(unsigned char **bin, int x0, int y0, int x1, int y1, double *entree, unsigned char *image)
{
	int box[4];

	if (ink_box(bin, x0, y0, x1, y1, box) != 0)
	{
		return -1;
	}

	int bx0 = box[0];
	int by0 = box[1];
	int bx1 = box[2];
	int by1 = box[3];

	/* the big side of the letter = 19 pixels */

	double w_box = bx1 - bx0 + 1;
	double h_box = by1 - by0 + 1;
	double echelle = 19.0 / w_box;

	if (19.0 / h_box < echelle)
	{
		echelle = 19.0 / h_box;
	}

	/* put the letter in the middle of the 28 x 28 */

	double decal_x = 13.5 - w_box * echelle / 2;
	double decal_y = 13.0 - h_box * echelle / 2;

	for (int r = 0; r < 28; r++)
	{
		for (int k = 0; k < 28; k++)
		{
			/* 4 x 4 points per pixel, we count the ones with ink */

			int n = 0;

			for (int b = 0; b < 4; b++)
			{
				for (int a = 0; a < 4; a++)
				{
					int sx = (int)floor(bx0 + (k + (a + 0.5) / 4 - decal_x) / echelle);
					int sy = (int)floor(by0 + (r + (b + 0.5) / 4 - decal_y) / echelle);

					if (in_zone(sx, sy, bx0, by0, bx1 + 1, by1 + 1))
					{
						if (bin[sy][sx])
						{
							n++;
						}

					}

				}

			}

			entree[(27 - r) * 28 + k] = n / 16.0;
			image[r * 28 + k] = (unsigned char)(n * 255 / 16);
		}

	}

	return 0;
}

/* save the 28 x 28 letter in a png (white on black) */

int save_vign_28(unsigned char **bin, int x0, int y0, int x1, int y1, char *paste)
{
	double entree[784];
	unsigned char image[784];

	if (vign_28(bin, x0, y0, x1, y1, entree, image) != 0)
	{
		return -1;
	}

	SDL_Surface *s  = SDL_CreateRGBSurfaceWithFormat(0, 28, 28, 32, SDL_PIXELFORMAT_RGBA32);
	if (s == NULL)
	{
		return -1;
	}

	for (int y = 0; y < 28; y++)
	{
		for (int x = 0; x < 28; x++)
		{
			Uint8 v = image[y * 28 + x];

			put_pixel(s, x, y, SDL_MapRGBA(s->format, v, v, v, 255));
		}

	}

	int res = IMG_SavePNG(s, paste);
	SDL_FreeSurface(s);
	if (res == 0)
	{
		return 0;
	}

	return -1;
}

/* level 1 = straight grid, same space between lines, vign almost square */

int is_level_1(int *line_h, int nb_line_h, int *line_v, int nb_line_v)
{
	if (nb_line_h < 3)
	{
		return 0;
	}

	if (nb_line_v < 3)
	{
		return 0;
	}

	double vign_h = (line_h[nb_line_h - 1] - line_h[0]) / (double)(nb_line_h - 1);
	double vign_w = (line_v[nb_line_v - 1] - line_v[0]) / (double)(nb_line_v - 1);
	double ratio = vign_w / vign_h;

	if (ratio < 0.8)
	{
		return 0;
	}

	if (ratio > 1.25)
	{
		return 0;
	}

	for (int i = 0; i + 1 < nb_line_h; i++)
	{
		double gap  = line_h[i + 1] - line_h[i];

		if (gap < vign_h * 0.75)
		{
			return 0;
		}

		if (gap > vign_h * 1.25)
		{
			return 0;
		}

	}

	for (int j = 0; j + 1 < nb_line_v; j++)
	{
		double gap = line_v[j + 1] - line_v[j];

		if (gap < vign_w * 0.75)
		{
			return 0;
		}

		if (gap > vign_w * 1.25)
		{
			return 0;
		}

	}

	return 1;
}

/* save the letter of every vign in out/grid, return how many */

int save_grid_vign(unsigned char **bin, int *line_h, int nb_line_h, int *line_v, int nb_line_v, SDL_Surface *annot)
{
	int nb_save = 0;
	char paste[128];
	Uint32 vert = SDL_MapRGBA(annot->format, 0, 160, 0, 255);

	for (int i = 0; i + 1 < nb_line_h; i++)
	{
		for (int j = 0; j + 1 < nb_line_v; j++)
		{
			/* don't touch the borders */

			int marge  = (line_v[j + 1] - line_v[j]) / 8;
			int x0 = line_v[j] + marge;
			int y0 = line_h[i] + marge;
			int x1 = line_v[j + 1] - marge;
			int y1 = line_h[i + 1] - marge;

			snprintf(paste, sizeof paste, "out/grid/vign_%d_%d.png", i, j);
			if (save_vign(bin, x0, y0, x1, y1, paste) == 0)
			{
				nb_save++;
			}

			/* same letter in 28 x 28 for the network */

			snprintf(paste, sizeof paste, "out/grid28/vign_%d_%d.png", i, j);
			save_vign_28(bin, x0, y0, x1, y1, paste);
			draw_rect(annot, x0, y0, x1 - 1, y1 - 1, vert);
		}

	}

	return nb_save;
}

/* cut the list : each word, then each letter, return how many letters */

int save_list(unsigned char **bin, int x0, int y0, int x1, int y1, SDL_Surface *annot)
{
	int nb_save = 0;
	int mots = 0;
	int mot_start[256];
	int mot_end[256];
	int lettre_start[256];
	int lettre_end[256];
	char paste[128];
	Uint32 rouge = SDL_MapRGBA(annot->format, 255, 0, 0, 255);
	Uint32 bleu = SDL_MapRGBA(annot->format, 0, 0, 255, 255);

	int *ink_lignes = calloc(y1 - y0, sizeof *ink_lignes);
	int *ink_colonnes = calloc(x1 - x0, sizeof *ink_colonnes);
	if (ink_lignes == NULL)
	{
		free(ink_lignes);
		free(ink_colonnes);
		return 0;
	}

	if (ink_colonnes == NULL)
	{
		free(ink_lignes);
		free(ink_colonnes);
		return 0;
	}

	/* rows with ink = words */

	for (int y = y0; y < y1; y++)
	{
		ink_lignes[y - y0] = region_ink(bin, x0, y, x1, y + 1);
	}

	int nb_m = find_runs(ink_lignes, y1 - y0, 1, mot_start, mot_end, 256);

	for (int b = 0; b < nb_m; b++)
	{
		int my0 = y0 + mot_start[b];
		int my1 = y0 + mot_end[b] + 1;

		/* columns with ink = letters */

		for (int x = x0; x < x1; x++)
		{
			ink_colonnes[x - x0] = region_ink(bin, x, my0, x + 1, my1);
		}

		int nb_lettres = find_runs(ink_colonnes, x1 - x0, 1, lettre_start, lettre_end, 256);
		if (nb_lettres == 0)
		{
			continue;
		}

		snprintf(paste, sizeof paste, "out/list/word_%d", mots);
		mkdir(paste, 0755);
		snprintf(paste, sizeof paste, "out/list28/word_%d", mots);
		mkdir(paste, 0755);
		for (int c = 0; c < nb_lettres; c++)
		{
			int lx0 = x0 + lettre_start[c];
			int lx1 = x0 + lettre_end[c] + 1;

			snprintf(paste, sizeof paste, "out/list/word_%d/letter_%d.png", mots, c);
			if (save_vign(bin, lx0, my0, lx1, my1, paste) == 0)
			{
				nb_save++;
			}

			snprintf(paste, sizeof paste, "out/list28/word_%d/letter_%d.png", mots, c);
			save_vign_28(bin, lx0, my0, lx1, my1, paste);
			draw_rect(annot, lx0, my0, lx1 - 1, my1 - 1, bleu);
		}

		draw_rect(annot, x0 + lettre_start[0] - 2, my0 - 2, x0 + lettre_end[nb_lettres - 1] + 2, my1 + 1, rouge);
		mots++;
	}

	free(ink_lignes);
	free(ink_colonnes);
	return nb_save;
}

/* arg = nb arg, arglist = list of arg*/

int main(int arg, char **arglist)
{
	/* arg = program name + grid path = 2 arguments, or 4 with a text grid and a word */
	if (arg != 2)
	{
		if (arg != 4)
		{
			printf("nombre d'argument dans la fonction illégal\n");
			return 1;
		}

	}

	/* load grille , NULL => fail */
	SDL_Surface *grille = load_grayscale(arglist[1]);
	if (grille == NULL)
	{
		printf("erreur chargement grille\n");
		return 1;
	}

	/* clean and convert in black and white the image  with fonction of anh khoa */

	int threshold  = otsu_threshold(grille);
	apply_threshold(grille, threshold);
	remove_isolated(grille);

	int w = grille->w;
	int h = grille->h;

	/* conv grille into bin_tab, 1 = ink (dark), 0 = background (light)*/

	unsigned char **bin_tab = surface_to_tab(grille);
	if (bin_tab == NULL)
	{
		SDL_FreeSurface(grille);
		return 1;
	}

	/* We will count the number of line and collums */

	int *line_count = calloc(h, sizeof *line_count);
	if (line_count == NULL)
	{
		printf("calloc error\n");
		free_tab(bin_tab, h);
		SDL_FreeSurface(grille);
		return 1;
	}

	int *col_count = calloc(w, sizeof *col_count);
	if (col_count == NULL)
	{
		printf("calloc error\n");
		free(line_count);
		free_tab(bin_tab, h);
		SDL_FreeSurface(grille);
		return 1;
	}

	/*fill line_count and col_count with bin_tab data's*/

	for (int y = 0; y < h; y++)
	{
		for (int x = 0; x < w; x++)
		{
			line_count[y] += bin_tab[y][x];
			col_count[x] += bin_tab[y][x];
		}

	}

	/*find the border of the grid, with the inkest lines and collums*/

	int max_line  = 0;

	for (int y = 0; y < h; y++)
	{
		if (line_count[y] > max_line)
		{
			max_line = line_count[y];
		}

	}

	int max_col = 0;

	for  (int x = 0; x < w; x++)
	{
		if (col_count[x] > max_col)
		{
			max_col = col_count[x];
		}

	}

	int line_h[256];
	int line_v[256];
	int nb_line_h = find_lines(line_count, h, max_line * 6 / 10, line_h, 256);
	int nb_line_v = find_lines(col_count, w, max_col * 6 / 10, line_v, 256);

	/* only level 1 grids */

	if (!is_level_1(line_h, nb_line_h, line_v, nb_line_v))
	{
		printf("image non supportée\n");
		free(line_count);
		free(col_count);
		free_tab(bin_tab, h);
		SDL_FreeSurface(grille);
		return 1;
	}

	/* cut the grid and the list */

	{
		mkdir("out", 0755);
		mkdir("out/grid", 0755);
		mkdir("out/grid28", 0755);
		mkdir("out/list", 0755);
		mkdir("out/list28", 0755);

		save_grid_vign(bin_tab, line_h, nb_line_h, line_v, nb_line_v, grille);

		/* the list is on the side with more ink */

		int left_x1 = line_v[0] - 3;
		int right_x0 = line_v[nb_line_v - 1] + 4;
		int ink_left = region_ink(bin_tab, 0, 0, left_x1, h);
		int ink_right = region_ink(bin_tab, right_x0, 0, w, h);

		int list_x0 = 0;
		int list_x1 = left_x1;

		if (ink_right > ink_left)
		{
			list_x0 = right_x0;
			list_x1 = w;
		}

		int ink_list = ink_left + ink_right;

		if (ink_list == 0)
		{
			printf("liste introuvable\n");
		}
		else
		{
			save_list(bin_tab, list_x0, 0, list_x1, h, grille);
		}

		if (IMG_SavePNG(grille, "out/annotated.png") != 0)
		{
			printf("erreur sauvegarde\n");
		}

		/* with 4 arguments, find the word with the solver */

		if (arg == 4)
		{
			struct grid *grille_txt = grid_load(arglist[2]);

			if (grille_txt == NULL)
			{
				printf("erreur chargement grille texte\n");
			}
			else
			{
				struct match *m = malloc(sizeof *m);

				if (m == NULL)
				{
					printf("malloc error\n");
				}
				else
				{
					word_upper(arglist[3]);
					if (solver(grille_txt, arglist[3], m))
					{
						printf("(%d,%d)(%d,%d)\n", m->x0, m->y0, m->x1, m->y1);
					}
					else
					{
						printf("Not Found\n");
					}

					free(m);
				}

				grid_free(grille_txt);
			}

		}

	}

	free(line_count);
	free(col_count);
	free_tab(bin_tab, h);
	SDL_FreeSurface(grille);
	return 0;
}
