# MiniNote

Petit logiciel de prise de notes hierarchique pour Windows, ecrit en **C / Win32** pur
(aucune dependance externe). Inspire de l'ancien *KeyNote* :

- **Onglets** : chaque onglet est un "carnet" independant.
- **Arbre** : dans chaque carnet, les notes sont organisees en arborescence
  (notes et sous-notes, renommage en place avec F2, menu contextuel clic droit).
- **Editeur RTF** (RichEdit) : gras, italique, souligne, couleurs, polices...
- **Recherche globale** : toutes les occurrences dans tous les onglets
  (casse ignoree), affichees dans une liste ; clic ou F3 / Maj+F3 pour
  naviguer ; remplacement a l'unite ou global (tous onglets).
- **Barre d'outils** : police et taille en cours, styles (gras/italique/souligne/
  barre), alignement gauche/centre/droite et boutons de couleur (encre et fond
  du texte selectionne), synchronises avec la selection.
- **Styles visuels** : manifeste Common Controls v6 (boutons, listes et dialogues
  thematises) et gestion de la densite de pixels (DPI aware).
- **Parametres** : couleur de fond, couleur du texte et police par defaut
  appliquees aux nouvelles notes ; meme chose pour l'arbre de notes
  (persistees dans `mininote.ini`, cree a cote de l'executable).
- **Fichier .notes** : tout le carnet (onglets + arbres + contenu RTF de chaque note
  + couleurs du document) dans un seul fichier binaire
  (les anciens fichiers .knt restent ouvrables).
- **Fichiers recents** : ajoutes a la suite dans le menu Fichier (8 derniers
  fichiers ouverts ou enregistres, persistes dans `mininote.ini`).
- **Theme Windows** : barre de titre et couleurs suivent le mode sombre/clair du
  systeme (et ses changements a chaud) ; les couleurs explicites de `mininote.ini`
  restent prioritaires.

## Compilation

### MinGW (recommande)

```sh
make
```

Le Makefile choisit automatiquement le compilateur : `gcc` + `windres` sous
Windows (MinGW/MSYS2, via `mingw32-make`), `x86_64-w64-mingw32-gcc` +
`x86_64-w64-mingw32-windres` sous Linux/macOS (cross-compilation ; requiert le
paquet `gcc-mingw-w64-x86-64`). Pour forcer un compilateur : `make CC=...`.

Organisation : les sources (`app.c`, `doc.c`, `edit.c`, `tree.c`, `menus.c`,
`prefs.c`, tous incluant `mininote.h`) sont dans `src/`, les objets dans
`obj/`, le Makefile et les ressources a la racine.

Compilation manuelle : un objet par module depuis `src/`, plus `resources.o`,
puis edition de liens avec `-lcomctl32 -lcomdlg32 -lgdi32 -lshell32 -lole32
-ldwmapi`.

La compilation est verifiee a chaque push par une GitHub Action
(`.github/workflows/build.yml`), qui publie `mininote.exe` en artifact.

### MSVC (Visual Studio)

Lancer `build-msvc.bat` depuis un *Developer Command Prompt*.

## Raccourcis

| Action                | Raccourci     |
|-----------------------|---------------|
| Nouvelle note         | Ctrl+N        |
| Nouvelle sous-note    | Ctrl+Maj+N    |
| Nouvel onglet         | Ctrl+T        |
| Enregistrer           | Ctrl+S        |
| Ouvrir                | Ctrl+O        |
| Gras / Italique / Souligne | Ctrl+B / Ctrl+I / Ctrl+U |
| Renommer une note     | F2            |
| Supprimer une note    | Suppr         |
| Supprimer la ligne en cours | Ctrl+Suppr |
| Rechercher / Remplacer | Ctrl+F / Ctrl+H |
| Occurrence suivante / precedente (recherche) | F3 / Maj+F3 |
| Trier les lignes selectionnees | Ctrl+Maj+S |
| Renommer un onglet    | double-clic sur l'onglet |

## Format .notes

Binaire petit-boutiste :

```
"KNT4"                     magique (4 octets ; lecture KNT1/KNT2/KNT3 aussi)
u32                        nombre d'onglets
par onglet :
  u32 len + octets         nom de l'onglet (UTF-8, terminateur inclus)
  u32                      nombre de notes (preordre)
  par note :
    u32                    index du parent dans l'ordre de serialisation
                           (0xFFFFFFFF = racine de l'onglet)
    u32 len + octets       titre (UTF-8, terminateur inclus)
    u32                    flags (bit0 = deroule, bit3 = fond propre)
    u32 len + octets       contenu RTF brut de la note
    u32                    couleur de fond de la note (COLORREF)
    u32                    position du curseur debut (selStart)
    u32                    position du curseur fin (selEnd)
  u32                      index de la note active (0xFFFFFFFF = aucune)
  u32                      couleur de fond de l'arbre (COLORREF)
  u32                      couleur du texte de l'arbre (COLORREF)
"SET1"                     bloc optionnel de couleurs par defaut (20 octets)
u32                        couleur de fond des notes (COLORREF)
u32                        couleur du texte des notes (COLORREF)
u32                        couleur de fond de l'arbre (COLORREF)
u32                        couleur du texte de l'arbre (COLORREF)
```

## Limitations connues

- Pas de glisser-deposer dans l'arbre (a venir).
- Une seule fenetre / un seul document .notes a la fois.