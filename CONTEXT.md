# Contexte projet — MiniNote

Fichier de memo pour les sessions de developpement assiste : objectif, choix
techniques, conventions et etat du projet. A mettre a jour apres chaque
evolution majeure.

## 1. Le projet

MiniNote = application de prise de notes hierarchique pour Windows, en **C pur
/ Win32** (inspiree de KeyNote). UI en **francais sans accents** (compatibilite
encodage source). Le depot s'appelle `UnCrevard/Keynote`.

- Onglets ; chaque onglet = un "book" contenant un arbre de notes ; chaque
  note = du RTF (RichEdit `RICHEDIT50W` via Msftedit.dll).
- Fonctions : styles (gras/italique/souligne/barre, encre/fond, police),
  alignement, palette de presets, recherche/remplacer globale (tous onglets,
  casse ignoree, liste de resultats cliquable, F3/Maj+F3 pour naviguer,
  remplacer a l'unite ou global), MRU (20 fichiers, greyes si introuvables,
  clic droit = retirer), mode
  sombre/clair (suivi systeme ou reglage), liens cliquables (clic + menu
  contextuel), auto-indentation, duplicate ligne (Ctrl+D), word wrap
  (Ctrl+W), sauvegardes versionnees dans un dossier choisi, import KeyNote
  1.x/2.0 (.knt, formats GFKNT, non chiffre),
  export/import d'onglet, drag & drop notes (dans l'arbre + vers un autre
  onglet avec bulle de titre accrochee au curseur), owner-draw partout.

## 2. Build et CI

- **Makefile** : un objet par module. `mingw32-make` sous Windows (gcc+windres),
  `make` sous Linux/macOS (cross-compile `x86_64-w64-mingw32-gcc`).
  `CFLAGS` = compile uniquement ; `LDFLAGS` = `-s -municode -mwindows`
  (link uniquement). Detecte l'OS automatiquement. Les sources `.c/.h` sont
  dans `src/`, les objets vont dans `obj/` (cree a la demande) ; Makefile,
  ressources et exe restent a la racine.
- **CI** : `.github/workflows/build.yml` — ubuntu-latest + mingw-w64, make
  cross-compile, artifact `mininote.exe` (push/PR/dispatch).
- L'utilisateur compile localement (`mingw32-make clean && mingw32-make`) et
  remonte les erreurs ; l'agent ne peut pas compiler du Win32 dans son sandbox
  (verification par lecture + script d'equilibre d'accolades + la CI).

## 3. Architecture (depuis le decoupage en modules)

Tous les fichiers de code sont dans `src/` :

- `mininote.h` — includes, #defines, enums IDM_*/IDT_*/IDP_*, structures
  (NOTE, BOOK avec treeBk/treeText, RTFBUF/INBUF/OUTBUF), 173+ prototypes,
  externes des globals. Toute nouvelle globale : definition dans `app.c`
  + `extern` dans le header.
- `app.c` — noyau : globals, theme (theme_apply, brushes g_hbrMain/g_hbrMenu
  unifies = bande neutre continue), fenetre principale, toolbar (boutons
  owner-draw sous-classés pour hover/pressed arrondis, coche = liseret accent,
  bulle de drag `DRAGTIP_CLASS`), layout, prompts, wWinMain.
- `doc.c` — format .notes (KNT1/KNT2/KNT3), MRU, import/export, knt_import,
  versionning, cmd_save/save_as, confirm_discard.
- `edit.c` — editeur, liens, recherche/remplacer globale (RichEdit cache
  `g_hFindEdit` pour lire les notes non affichees ; liste de resultats
  `g_results` ; textes lus via EM_GETTEXTRANGE pour rester dans le repere
  interne RichEdit `\r`, jamais GetWindowText qui convertit en `\r\n` et
  decale les indices de selection), palette, formatage fmt_*, clipboard,
  auto-indent.
- `tree.c` — notes/arbre/onglets, drag & drop interne, stream RTF
  (stream_in_cb/stream_out_cb), note_show/note_capture.
- `menus.c` — barre de menus custom (owner-draw, hot tracking, hook
  WH_MSGFILTER pour clic droit MRU), raccourcis.
- `prefs.c` — reglages (boite de dialogue), fichier INI (`mininote.ini` a
  cote de l'exe, PAS le registre), police UI/onglets/arbre, couleurs par
  defaut notes/arbre, dossier de sauvegarde, dark mode.

## 4. Formats de donnees

- **`.notes`** (binaire) : magic `KNT1`/`KNT2`/`KNT3`/`KNT4`. Par note :
  parentIdx u32, titre UTF-8, flags u32 (bit0=expanded, bit2=lecture seule,
  ignore depuis la suppression de la fonction, bit3=hasBg), rtfLen+RTF,
  bg u32 (fmt2+), selStart/selEnd u32 (KNT4+). `KNT3` ajoute treeBk/treeText
  u32 par book ; `KNT4` ajoute selIdx u32 (note active) par book après les
  notes. Section `SET_MAGIC` (defBk, defText, treeBk, treeText).
  Ecrire toujours en KNT4 ; lire les 4 versions.
- **Import `.knt`** (KeyNote 1.6.5) : fichier texte GFKNT (`GFKNT 1`/`2`),
  refuse si chiffre (`GFKNE`).
- **`mininote.ini`** : tous les reglages (dossier courant de l'exe), dont
  MRU, couleurs par defaut notes/arbre, police UI/onglets/arbre, dark mode
  (-1 = suit le systeme), dossier de sauvegarde des versions (illimitees).

## 5. Portee des styles (decisions)

- Styles par defaut (encre/fond/police) : globaux, reglables via Parametres,
  persists dans l'INI.
- Fond de note et couleurs d'arbre : **par onglet** (stocke dans le .notes,
  KNT3) ; fond de note individuel possible (`hasBg`).
- Police/styles par segment : RTF par note ; `Ctrl+R` remet les defauts de la
  note (encre `g_defText` explicite, jamais AUTOCOLOR).

## 6. Conventions de code

- Chaines FR **sans accents** ; helpers `xmalloc/xrealloc/xwcsdup` ; params
  WndProc `w`/`l` ; pas de commentaires superflus (les commentaires existants
  sont en FR).
- IDs : menu Fichier IDM_*, toolbar IDT_* (IDT_PAL0..9 palette), recherche
  IDF_FIND 520 / IDF_REPL 521 / IDF_NEXT 524 (Rechercher) / IDF_PREV 525
  (Suivant) / IDF_REPL1 526 / IDF_REPLALL 527 / IDF_LIST 529 (liste de
  resultats) / IDF_PREV2 530 (Precedent) ; IDM_FIND_NEXT/PREV pour F3/Maj+F3
  (accelerateurs menus.c). Prochains libres : 522/523/528, 531+.
- IDs ad-hoc menus contextuels : 9001/9002 (liens), 9201-9203 (arbre).
- UI moderne : owner-draw + hover/pressed arrondis (tb_btn_proc, g_tbHot),
  accent Windows (`ui_accent_color` via registre DWM), DWM dark titlebar,
  SetWindowTheme DarkMode_* sur les controles.

## 7. Workflow git (tous les deux)

- L'utilisateur travaille **directement sur `main`** : chaque changement =
  commit **une ligne, sans corps**, puis `git push origin main`.
- Verifier avant commit : lecture attentive + equilibre d'accolades
  (script Python mono-passe) + laisser la CI valider (elle compile avec
  -Wall -Wextra : viser **zero warning**).
- Apres push : surveiller la CI (`gh run watch`), corriger si rouge.

## 8. Etat / reste a faire

- Derniers ajouts : onglets compacts (NM_CUSTOMDRAW plein repaint,
  TCM_SETMINTABWIDTH 0 + TCS_RAGGEDRIGHT, barre d'accent en haut de
  l'onglet actif), position/taille fenetre sauvees a la fermeture (INI
  `[window]`, restore valide par MonitorFromRect) + instance unique
  (mutex `MiniNote.Instance`), lecture seule supprimee (bit2 du format
  lu/preserve pour compat, plus jamais applique), padding interieur
  editeur (EM_SETRECT) et arbre (indent 24 + hauteur de ligne), boites
  de police pre-remplies avec la police en cours (defaut notes via
  EM_GETCHARFORMAT, arbre/onglets via police active, fallback UI),
  reglage "Hauteur de ligne arbre" (combo 0-16 px, INI `[tree] RowPad`,
  applique en direct via tree_prefs_apply).
- Idees non faites : impression/export PDF, recherche multi-onglets,
  undo sur l'arbre, liens inter-notes, auto-save periodique, chiffrement.
- Tradeoffs connus : mnemoniques Alt perdus (menubar custom) ; menu Fermer
  = effet Nouveau ; EM_CHARFROMPOS approximatif aux bords (gardes en place).
