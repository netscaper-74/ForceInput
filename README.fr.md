![ForceInput V2 : manette ou clavier et souris, sur tout launcher avec VISE](docs/logo-v2-fr.png)

# ForceInput V2

**Manette ou clavier-souris. Jamais les deux.**

Enfin, les deux si tu veux : « jamais les deux », c'est juste l'accroche. En mode **Automatique**, tu peux utiliser la manette et le clavier-souris, et le jeu suit le dernier que tu as touché.

Un petit plugin pour GTA VI sur PC pour tous les launchers qui ont le chargeur de mods VISE : VODKA, Vodka Continued, LarpMoreBetter, Clancy, Tequila et d'autres. Il coupe l'appareil que tu n'utilises pas, et le jeu arrête de sauter de l'un à l'autre : plus de curseur qui surgit au milieu de l'écran, plus de touches affichées qui changent parce que le bureau a bougé.

**[Télécharger la V2](https://github.com/netscaper-74/ForceInput/releases/latest)** · [English](README.md)

## Nouveau dans la V2

- **20 langues**, dans le menu et dans l'installateur (2.1.0).
- **Tous les launchers qui ont VISE** : VODKA, Vodka Continued, LarpMoreBetter, Tequila et d'autres. L'installateur cherche VISE, et plus le nom du launcher.
- **Clancy aussi**, avec ou sans VISE : l'installateur connaît ses dossiers (2.1.1).
- **L'installateur trouve ton launcher tout seul**, et te dit si VISE manque.
- **Le zip ne touche plus aux fichiers du launcher** : il ne remplace plus son README, son CHANGELOG et sa LICENSE.

Tu viens de la 1.0.0 ? Ferme le jeu et réinstalle : tes presets et tes réglages sont gardés. Tout est dans le [changelog](CHANGELOG.md).

## Ce que ça fait

![Menu principal](docs/main-fr.png)

| | |
|---|---|
| **Automatique** | Le jeu suit le dernier appareil utilisé, comme sans le mod. |
| **Manette seulement** | Le clavier et la souris ne font plus rien dans le jeu. |
| **Clavier et souris seulement** | La manette reste branchée, mais ne fait plus rien dans le jeu. |

- **Autonome.** Il ne modifie aucun fichier du jeu, du launcher ou d'un autre mod.
- **Débranche, rebranche, continue.** La manette est retrouvée et le mode est gardé. Rien à relancer.
- **Presets.** Nomme-les, charge-les, partage-les en fichier ou en texte.
- **Manettes PlayStation et Xbox**, et celles que le launcher lit par SDL.
- **20 langues**, selon la langue de Windows ou celle que tu choisis dans **Options > Langue**.

## Il te faut

- Windows 10 ou 11, 64 bits
- Un launcher avec le chargeur de mods VISE. LarpMoreBetter l'installe depuis son onglet **Mods** > **Install VISE**
- VODKA, Vodka Continued et Clancy marchent aussi sans VISE

## Installer

**Avec l'installateur.** Ferme le jeu, lance `ForceInput-Setup.exe`, coche ton launcher, clique sur **Installer**. S'il n'est pas dans la liste, ouvre le launcher et relance l'installateur, ou passe par **Ajouter un dossier...**

**À la main.** Extrais le zip dans le dossier du launcher, celui qui contient `vise_core.dll` (pour LarpMoreBetter, c'est `bin`). Le fichier doit se retrouver dans `plugins\ForceInput.asi`. Avec VODKA ou Vodka Continued sans VISE, mets plutôt `ForceInput.asi` dans le dossier `mods`.

**Clancy**, à la main : `mods\vise\plugins` si tu as VISE, `mods` sinon. Jamais les deux.

**Victory Bogdy** utilise ViceHook à la place de VISE, et l'installateur ne le gère pas : mets `ForceInput.asi` à la main dans son dossier `mods`. Si F3 y est déjà pris, choisis une autre touche dans Options.

**LarpMoreBetter** peut aussi le faire lui-même : glisse `ForceInput.asi` dans son onglet **Mods**.

## Utiliser

| | Clavier | Manette |
|---|---|---|
| Ouvrir le menu | **F3** | DualSense : **bouton micro**. Toutes : maintenir **L3 + R3** |
| Mode suivant | **F3** encore | pareil, encore une fois |
| Bouger, changer | Flèches | Croix directionnelle ou stick gauche |
| Choisir / retour | Entrée / Échap | A ou Croix / B ou Rond |

Tant que le menu est ouvert, rien de ce que tu presses n'arrive au jeu.

### Presets

![Presets](docs/presets-fr.png)

**Presets > Enregistrer les réglages actuels** en crée un, et tu tapes son nom. À la manette : haut et bas changent la lettre, droite en ajoute une, gauche en enlève une.

Ouvre un preset pour le charger, le remplacer, le renommer, le copier, l'exporter ou le supprimer.

- **Exporter sur le Bureau** écrit un fichier `.forceinput`.
- **Copier en texte** le met dans le presse-papiers, prêt à coller dans une discussion.
- **Importer** prend le texte copié, ou un fichier `.forceinput` placé dans Téléchargements ou sur le Bureau.

Les presets sont dans `Documents\ForceInput\Presets`, communs à tous tes launchers. Ils contiennent le mode, les zones mortes, ce qui se passe si la manette se débranche, et les options du curseur, des touches F, de la souris et des notifications. La touche du menu, la langue et la taille du menu restent les tiennes.

### Manette

![Manette](docs/controller-fr.png)

- **Redétecter la manette**, si elle ne répond plus.
- **Si elle se débranche** : l'attendre, ou autoriser le clavier en attendant.
- **Zones mortes** pour chaque stick, avec sa position en direct. Contre le drift.

### Options

![Options](docs/options-fr.png)

### Langues

![Anglais, français, espagnol, allemand, italien, portugais, néerlandais, polonais, russe, ukrainien, turc, arabe, hindi, thaï, vietnamien, indonésien, chinois simplifié et traditionnel, japonais, coréen](docs/languages-fr.png)

Le menu s'ouvre dans la langue de Windows. Pour en changer : **Options > Langue**, où chacune est écrite dans ses propres mots. En arabe, le menu se lit de droite à gauche.

Sauf l'anglais et le français, les traductions ont été écrites par une IA et n'ont pas encore été relues par des personnes dont c'est la langue. Si quelque chose sonne faux dans la tienne, dis-le dans les Issues, ou corrige-le dans [`src/lang`](src/lang).

Limite connue : les noms de presets ne peuvent pas être tapés avec un clavier de saisie chinois, japonais ou coréen. Les lettres latines marchent, et les noms qui viennent d'un preset importé aussi.

## Fichier de réglages

`ForceInput\ForceInput.ini`, à côté du plugin. Au même endroit, `ForceInput.log` note ce qui a été détecté et chaque changement de mode ou de preset. Il ne contient jamais ce que tu tapes.

## Désinstaller

`ForceInput-Setup.exe` > **Retirer**, ou supprime `ForceInput.asi` et le dossier `ForceInput` à côté. Tes presets restent dans `Documents\ForceInput`.

## Ce qui a été testé

| | |
|---|---|
| VODKA, Vodka Continued, LarpMoreBetter, Clancy, Tequila | En jeu, avec une DualSense en USB |
| Victory Bogdy (ViceHook) | En jeu, avec une DualSense en USB, installé à la main |
| Autres launchers avec VISE | Installateur essayé sur des copies de leurs dossiers, **pas encore joué avec : tes retours sont les bienvenus** |
| Clavier et souris | Vraies entrées |
| DualSense en USB | Vraie manette : coupée, rendue, fermée et rouverte |
| Xbox | Manette simulée, y compris à travers VISE. **Pas encore une vraie : tes retours sont les bienvenus** |
| DualShock 4, Bluetooth | Seulement des données fabriquées |

Limite connue : un mod qui lit la manette par Microsoft GameInput la voit encore en mode clavier et souris. Le jeu, lui, ne la voit plus.

## En cas de problème

- **F3 ne fait rien.** Regarde `ForceInput.log`. Pas de fichier : le plugin n'est pas chargé, vérifie le dossier. Si un autre outil utilise F3, change la touche dans Options.
- **La manette n'est pas trouvée.** Manette > Redétecter la manette. Le message dit si Windows la voit. Sinon, c'est le câble, le port ou le Bluetooth.
- **Je suis bloqué.** F3 marche toujours, dans tous les modes. Alt+Tab et Alt+F4 aussi.

## Alerte antivirus

ForceInput lit et filtre les entrées à l'intérieur du jeu, ce que font aussi certains logiciels malveillants, et il n'est pas signé. Un antivirus peut donc réagir. Le code est ici, les versions sont fabriquées par GitHub à partir de lui, et `SHA256SUMS.txt` permet de vérifier ton téléchargement. En cas de doute, compile-le toi-même.

**Vie privée.** Aucun accès au réseau, aucune touche enregistrée. Rien ne change en dehors du jeu : ton clavier, ta souris et ta manette marchent normalement partout ailleurs.

## Open source, pour tout le monde

ForceInput est libre et gratuit. Tu peux l'utiliser, regarder comment il marche, le modifier, le reprendre dans ton propre mod et le redistribuer, sans demander la permission. La seule condition est de garder le texte de la licence avec le code. Idées, corrections et retours sont les bienvenus dans les Issues et les Pull requests : voir [CONTRIBUTING.md](CONTRIBUTING.md).

**Fait avec une IA.** Le code, les tests et cette page ont été écrits surtout par [Claude](https://claude.com/claude-code), l'IA d'Anthropic. L'idée, les choix et les essais en jeu viennent d'un joueur qui en avait marre de voir son curseur surgir en pleine partie. Anthropic n'a pas participé au projet et ne le cautionne pas.

## Ce qu'il n'y a pas dedans

Aucun fichier du jeu ni du launcher, aucun code ni image pris chez eux ou dans un autre mod : seulement le code de ForceInput et MinHook. Il ne télécharge, ne débloque et ne modifie pas le jeu, et n'y donne aucun avantage. Il est gratuit et prévu pour le solo uniquement. Ne l'utilise pas en ligne.

## Licence

[MIT](LICENSE). Contient [MinHook](https://github.com/TsudaKageyu/minhook) : voir [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). Le fonctionnement et la compilation sont expliqués dans le [README anglais](README.md#how-it-works).

Projet de fan non officiel, sans lien avec Rockstar Games, Take-Two, Sony, Microsoft ou les launchers cités.
