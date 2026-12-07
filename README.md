# Projet OCR - Résolution de Mots Croisés

**Équipe :** PA2_G1 — **Promotion :** 2030

---

## 1. Compilation

Dépendances (macOS) :

```bash
brew install pkg-config sdl2 sdl2_image libexif gtk+3
```

Pour compiler l'ensemble des modules du projet, exécutez à la racine :

```bash
make
```

Pour nettoyer les fichiers objets et binaires :

```bash
make clean
```

---

## 2. Utilisation des Modules

### A. Solveur de grille (Solver)
Recherche un mot dans une grille fournie sous forme de fichier texte.

* **Syntaxe :**
  ```bash
  ./solver <fichier_grille> <mot>
  ```
* **Exemple :**
  ```bash
  ./solver tests/grid.txt HELLO
  ```

---

### B. Réseau de neurones (OCR / MLP)
Lance l'entraînement et le test du réseau sur la porte non-linéaire XNOR, puis sauvegarde et charge le modèle entraîné.

* **Syntaxe :**
  ```bash
  ./nn
  ```

---

### C. Traitement d'image (Image Processing)
Exécute le prétraitement visuel complet sur une image (niveaux de gris, binarisation par Otsu et suppression des bruits parasites).

* **Syntaxe :**
  ```bash
  ./test_binarization <chemin_image>
  ```
* **Exemple :**
  ```bash
  ./test_binarization tests/image.png
  ```

---

### D. Chaîne complète en ligne de commande (OCR)
Prétraite l'image (niveaux de gris, Otsu, nettoyage, redressement), découpe la grille et la liste de mots, reconnaît chaque lettre avec le réseau, écrit la grille et la liste dans deux fichiers texte puis lance le solver sur chaque mot.

* **Syntaxe :**
  ```bash
  ./ocr_cli <image> [grille_sortie] [mots_sortie]
  ```
* **Exemple :**
  ```bash
  ./ocr_cli tests/level_1_image_1.png grid.txt words.txt
  ```

---

### E. Interface graphique
Charge une image, applique chaque étape du prétraitement (ou rotation manuelle), lit la grille avec « Lire la grille (OCR) » et entoure les mots trouvés sur l'image. Une grille texte peut aussi être ouverte directement.

* **Syntaxe :** (à lancer depuis la racine du projet pour trouver le réseau)
  ```bash
  ./ocr [image] [grille]
  ```

