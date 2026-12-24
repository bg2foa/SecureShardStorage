# SecureShardStorage (SSStorage)

[简体中文](README.md) | [繁體中文](README.zh-TW.md) | [English](README.en.md) | [Français](README.fr.md) | [Deutsch](README.de.md) | [日本語](README.ja.md) | [한국어](README.ko.md) | [Português](README.pt.md) | [Русский](README.ru.md) | [Español](README.es.md)

[![Version](https://img.shields.io/badge/version-0.5.1-blue.svg)](https://github.com/bg2foa/SecureShardStorage/releases)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64%20%2F%20x86-lightgrey.svg)](#)
[![Language](https://img.shields.io/badge/language-C%2B%2B17-00599C.svg)](#)
[![License](https://img.shields.io/badge/license-GPL--3.0-blue.svg)](LICENSE)

**SecureShardStorage (SSStorage)** est un utilitaire minimaliste pour Windows dédié au fractionnement sécurisé de fichiers, à la compression, au chiffrement facultatif et à la reconstruction tolérante aux pannes par codes Reed-Solomon. Compilé nativement en C++17 avec l'API Win32 et liaison statique, il s'exécute sous la forme d'un exécutable autonome unique sans dépendance externe, proposant une interface graphique plane monochrome (GUI commutable en direct parmi 10 langues :简体中文, 繁體中文, English, Français, Deutsch, 日本語, 한국어, Português, Русский et Español), un menu contextuel global Windows de type 7-Zip (édition installateur) et une interface en ligne de commande (CLI) complète.

---

## Fonctionnalités principales

- **Chaîne de sécurité complète de bout en bout** : `Fichiers / dossiers → empaquetage TAR → compression → chiffrement facultatif → transformation CSX-AONT (tout ou rien) → fractionnement Cauchy Reed-Solomon K-parmi-N sur GF(2^8)`
- **Compression native sans bibliothèque tierce** : s'appuie sur `cabinet.dll` intégré à Windows avec les modes **Standard (MSZIP / DEFLATE)**, **Rapide (XPRESS-Huffman)**, **Maximale (LZMS)** et **Sans compression (TAR seul)**
- **Modes de chiffrement flexibles** :
  - **Aucun** : transformation CSX-AONT et fractionnement Reed-Solomon uniquement
  - **Mot de passe** : implémentation pure C++17 d'**Argon2id** (validée par les vecteurs de test officiels **RFC 9106**, profils Rapide / Standard / Élevé) + **AES-256-GCM** accéléré matériellement via Windows CNG, avec métadonnées d'en-tête liées en tant qu'AAD
  - **Fichier de clé unique (`*.ssskey`)** : clé AES aléatoire de 256 bits liée à un Key Set UUID de 128 bits
  - **Clé fragmentée (`*.ssskey.001` .. `*.ssskey.064`, 2 à 64 parts)** : **partage de secret de Shamir** sur un corps fini indépendant $GF(2^8)$ (`0x11B`) avec seuil $K_k$-parmi-$N_k$ configurable indépendamment, restauration autonome de la clé et vérification d'intégrité par dossier
- **Protection des fragments dépassant 4 Go** : vérifie automatiquement la taille exacte de chaque fragment avant écriture sur disque ; si un fragment dépasse 4 Go, une confirmation est demandée (invite interactive ou `-y / --yes` en CLI)
- **Détection intelligente et restauration tolérante aux pannes** :
  - Regroupe automatiquement les fragments `*.sss` voisins selon leur Archive UUID de 128 bits, prend en charge plusieurs groupes et la sélection multi-dossiers, ignore automatiquement les fragments corrompus et vérifie l'intégrité SHA-256
  - Protection stricte contre la traversée de chemin Zip-Slip lors de l'extraction TAR et vérification SHA-256 interne authentifiée
- **Double distribution (compilation statique native x64 et x86)** :
  - **Installateur (`SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`)** : s'installe par défaut dans `C:\Program Files\bg2foa-tools\SecureShardStorage` (32 bits : `Program Files (x86)\bg2foa-tools\SecureShardStorage` ; choisir un dossier via « Parcourir... » ajoute automatiquement `\bg2foa-tools\SecureShardStorage`, tandis qu'une saisie manuelle dans le champ de chemin respecte le chemin exact), propose un installateur et un désinstallateur localisés en 10 langues qui suivent automatiquement la langue du système Windows (sans bouton de changement de langue), se ferme automatiquement après l'installation, enregistre le menu contextuel en cascade Windows **`SecureShardStorage`** (pour les fichiers, dossiers et arrière-plans de dossiers : **Créer des fragments**, **Lancer la restauration des fichiers** et **Lancer la restauration de la clé**, ouvrant directement l'onglet correspondant, important le chemin à l'étape 1 et analysant automatiquement le dossier ; `.sss`, `.ssskey` et `.ssskey.*` prennent aussi en charge le double-clic et les actions directes), **synchronise silencieusement les 10 langues du menu contextuel via `HKCU\Software\Classes\...` sans invite UAC** lors d'un changement de langue dans l'application installée (avec rafraîchissement immédiat de l'Explorateur) et inclut un désinstallateur standard aux invites localisées nettoyant HKLM, HKCU et les raccourcis
  - **Portable (`SSStorage-x64.exe` / `SSStorage-x86.exe`)** : exécutables autonomes à fichier unique avec architecture indiquée dans le nom et sans menu contextuel
- **GUI plate minimaliste, 10 langues et CLI complète** : interface monochrome Win32 (format portrait 2:3, glisser-déposer, changement en direct entre Langue du système, 简体中文, 繁體中文, English, Français, Deutsch, 日本語, 한국어, Português, Русский et Español) accompagnée des sous-commandes CLI `split` / `restore` / `verify` / `keygen` / `key-restore`

---

## Fonctionnement et modèle de sécurité

Plutôt que de simplement découper des fichiers en morceaux bruts, SSStorage enchaîne **archivage sécurisé, compression, chiffrement facultatif, transformation tout-ou-rien (AONT) et codage à effacement** au sein d'un pipeline complet :

```text
Fichiers / Dossiers
  --> 1. Empaquetage TAR sécurisé --> 2. Compression native --> 3. Chiffrement facultatif
  --> 4. Transformation CSX-AONT --> 5. Fractionnement Cauchy Reed-Solomon (K-parmi-N)
```

### 1. Empaqueter d'abord, compresser ensuite (TAR + `cabinet.dll`)
- **Efficacité en flux unique** : fichiers seuls et dossiers imbriqués sont réunis en un flux TAR déterministe avant compression globale, préservant le contexte de compression sans coupure aux limites des fragments.
- **Protection contre l'altération et Zip-Slip** : avant extraction, SSStorage vérifie une empreinte SHA-256 interne authentifiée du flux TAR et bloque les chemins absolus ou remontées `..`.

### 2. Modes de protection des clés et des données
- **Mot de passe (Argon2id + AES-256-GCM)** : le mot de passe n'est jamais utilisé directement comme clé ; **Argon2id** (validé selon la RFC 9106 ; profils Rapide `16 Mo, t=2, p=2`, Standard `64 Mo, t=3, p=2`, Élevé `256 Mo, t=4, p=2`) dérive une clé de 256 bits utilisée par **AES-256-GCM** (Windows CNG) avec les métadonnées d'en-tête liées en **AAD**.
- **Fichier de clé unique (`*.ssskey`)** : génère une clé AES de 256 bits directement depuis le CSPRNG système et la lie à un Key Set UUID de 128 bits, idéal pour conserver la clé séparément des fragments de données.
- **Clé fragmentée (partage de secret de Shamir, $K_k$-parmi-$N_k$)** : divise la clé maîtresse de 256 bits en jusqu'à 64 parts sur $GF(2^8)$ (`0x11B`). Toute collection d'au moins $K_k$ parts reconstitue exactement la clé, tandis qu'avec moins de $K_k$ parts aucune information n'est révélée au sens de la théorie de l'information.

### 3. Pourquoi CSX-AONT (tout ou rien) avant le fractionnement
- Un fractionnement Reed-Solomon seul laisse des fragments locaux des données d'origine dans chaque part ; un attaquant disposant d'un sous-ensemble pourrait lire des en-têtes ou extraits de texte.
- **CSX-AONT** applique un mélange réversible chaîné avec bloc final SHA-256 sur $GF(2^8)$. Chaque étape dépendant des précédentes, **l'absence d'un seul fragment valide (seulement $K-1$) provoque l'effondrement en cascade de la transformation inverse**, rendant impossible toute extraction exploitable sous le seuil.

### 4. Fractionnement Cauchy Reed-Solomon $K$-parmi-$N$ et tolérance aux pannes
- Après CSX-AONT, les données sont divisées en $K$ blocs égaux et une matrice de **Cauchy** $K \times N$ sur $GF(2^8)$ (`0x11D`) produit $N$ fragments (`.sss.001` .. `.sss.NNN`) : les $K$ premiers sont des blocs de données systématiques, les $N-K$ suivants des blocs de parité linéaire.
- **N'importe quels $K$ fragments restaurent l'ensemble** : tant qu'au moins $K$ fragments intacts subsistent, le système linéaire reconstruit l'intégralité des données sans perte, tolérant jusqu'à $N-K$ fragments manquants ou endommagés.
- **Ignoration automatique des fragments corrompus** : chaque fragment possède une empreinte SHA-256 finale indépendante de 32 octets ; les fragments endommagés sont écartés automatiquement tant qu'il reste au moins $K$ fragments valides.
- **Compromis espace et taille** : pour une charge compressée/chiffrée de $S$ octets :
  - Le stockage total avoisine $\frac{N}{K} \cdot S$ (p. ex. `3 / 5` occupe ~1,67× et tolère 2 pertes ; `4 / 7` occupe ~1,75× et tolère 3 pertes).
  - Chaque fragment pèse environ $\frac{S}{K} + \text{en-tête/pied}$ — **augmenter $K$ réduit la taille de chaque fragment**, tandis que réduire $K$ augmente la taille unitaire et la mémoire vive requise à la restauration.

### 5. Seuils doubles ($K$ pour les données, $K_k$ pour les clés) et déploiement type
Lorsque la clé fragmentée est activée, données et clés disposent de seuils distincts :
- **Séparation des facteurs** : réunir $K$ fragments de données sans $K_k$ fragments de clé ne permet pas le déchiffrement, et les fragments de clé seuls ne contiennent aucune donnée utilisateur.
- **Deux chemins de restauration** :
  1. **Restaurer la clé séparément** : reconstituez d'abord un fichier `.ssskey` dans l'onglet **Rest. clé** (réutilisable pour plusieurs archives).
  2. **Restauration en une étape** : indiquez le dossier de fragments `.ssskey.*` dans l'onglet **Restaurer** — SSStorage reconstruit la clé en mémoire, déchiffre l'archive et enregistre automatiquement le fichier `.ssskey` reconstitué dans le dossier de sortie.

---

## Format des fichiers

| Type de fichier | Extension | Description |
| :--- | :--- | :--- |
| Fragments de données | `<nom>.sss.001` .. `<nom>.sss.255` | En-tête fixe de 128 o (version, Archive UUID 128 bits, $K/N$, nonce, paramètres KDF, nom UTF-8) + charge RS + pied SHA-256 de 32 o |
| Fichier de clé unique | `<nom>.ssskey` | En-tête fixe de 64 o (Key Set UUID, libellé) + clé AES de 32 o + somme de contrôle SHA-256 |
| Fragments de clé | `<nom>.ssskey.001` .. `<nom>.ssskey.064` | En-tête fixe de 64 o (Key Set UUID, $K_k / N_k$ (`2 ~ 64`), indice `share_x`) + part de Shamir de 32 o + somme de contrôle SHA-256 |

> **Remarque** : le fractionnement de données emploie le format privé Cauchy Reed-Solomon sur $GF(2^8)$ (`0x11D`), tandis que CSX-AONT et le partage de Shamir utilisent le polynôme irréductible AES (`0x11B`). Ce format n'est pas compatible avec d'autres outils tiers. Pour restaurer une archive chiffrée par clé fragmentée, les deux seuils doivent être atteints : $K$ pour les données et $K_k$ pour la clé.

---

## Structure du projet

```text
SecureShardStorage/
├── build.ps1                 # Script de tests et compilation x64/x86
├── LICENSE                   # Licence (GPL-3.0)
├── README.md                 # Documentation en chinois simplifié (par défaut)
├── README.zh-TW.md           # Documentation en chinois traditionnel
├── README.en.md              # Documentation en anglais
├── README.fr.md              # Documentation en français
├── README.de.md              # Documentation en allemand
├── README.ja.md              # Documentation en japonais
├── README.ko.md              # Documentation en coréen
├── README.pt.md              # Documentation en portugais
├── README.ru.md              # Documentation en russe
├── README.es.md              # Documentation en espagnol
├── .gitignore                # Règles d'exclusion Git
├── src/
│   ├── main.cpp              # Point d'entrée (GUI / CLI / installateur)
│   ├── core/                 # Moteur et formats (compress / crypto / gf256 / shard / format / pipeline)
│   ├── gui/                  # Interface Win32 plate (app / dialogs / i18n / theme)
│   ├── cli/                  # Sous-commandes CLI (split / restore / verify / keygen / key-restore)
│   ├── shell/                # Menu contextuel HKLM/HKCU et synchronisation en 10 langues (installateur uniquement)
│   ├── setup/                # Installateur auto-extractible, désinstallateur et textes 10 langues (setup / setup_i18n / uninstall)
│   ├── tools/                # Compresseur de paquet d'installation (pack_payload)
│   └── res/                  # Icône, manifestes et ressources de version (.rc)
├── tests/
│   └── test_core.cpp         # Suite de tests unitaires et de bout en bout
└── build/
    ├── x64/                  # Binaires 64 bits (SSStorage-x64.exe / SSStorage-Setup-x64.exe)
    └── x86/                  # Binaires 32 bits (SSStorage-x86.exe / SSStorage-Setup-x86.exe)
```

---

## Compilation et tests

### Prérequis

- Windows 10 / Windows 11
- Chaîne d'outils **LLVM-MinGW (UCRT)** (`x86_64-w64-mingw32-clang++.exe`, `i686-w64-mingw32-clang++.exe`, `windres` et `llvm-readobj`)
  - Installez `MartinStorsjo.LLVM-MinGW.UCRT` via WinGet ou définissez `LLVM_MINGW_BIN` vers son dossier `bin`

### Commandes de compilation

Exécutez dans PowerShell :

```powershell
# Exécuter tous les tests unitaires et E2E, puis compiler x64/x86 et les installateurs
.\build.ps1

# Recompiler sans relancer les tests
.\build.ps1 -SkipTests
```

Les artefacts sont créés dans `build/x64/` et `build/x86/` :
- `SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe` : installateurs auto-extractibles (installés dans `C:\Program Files\bg2foa-tools\SecureShardStorage` ; installateur et désinstallateur localisés en 10 langues suivant automatiquement la langue du système Windows ; prennent en charge `/S` silencieux et `/D=<chemin>`)
- `SSStorage-x64.exe` / `SSStorage-x86.exe` : versions portables autonomes sans menu contextuel

---

## Utilisation de la CLI

```powershell
# Afficher l'aide
SSStorage.exe --help

# 1. Fractionner un fichier avec mot de passe (Argon2id + AES-256-GCM)
SSStorage.exe split "D:\secret.pdf" -o "D:\out" -k 3 -n 5 --compress mszip --enc password --pass "YourStrongPass"

# Fractionner un dossier avec clé fragmentée (2-sur-3 indépendante)
SSStorage.exe split "D:\folder" -o "D:\out" -k 4 -n 7 --compress lzms --enc keyshards --kk 2 --nk 3

# Si un fragment dépasse 4 Go, la CLI demande confirmation ; utilisez -y / --yes pour ignorer
SSStorage.exe split "D:\huge.bin" -o "D:\out" -k 2 -n 3 --compress store -y

# 2. Restaurer en analysant automatiquement un dossier
SSStorage.exe restore "D:\out" -o "D:\restored" --pass "YourStrongPass"

# Restauration en une étape via fragments de clé (.ssskey.*)
SSStorage.exe restore "D:\out" -o "D:\restored" --keys "D:\keys\folder.ssskey.001" "D:\keys\folder.ssskey.002"

# 3. Vérifier l'intégrité et lister les groupes d'archives détectés
SSStorage.exe verify "D:\out"

# 4. Génération autonome de clés et reconstruction depuis des fragments de clé
SSStorage.exe keygen --shards-dir "D:\keys" --label backup --kk 3 --nk 5
SSStorage.exe key-restore "D:\keys" -o "D:\keys\backup.ssskey"

# 5. Gestion du menu contextuel et synchronisation linguistique (édition installée ; --user cible HKCU sans droits admin)
SSStorage.exe shell status
SSStorage.exe shell sync --lang ja-JP
SSStorage.exe shell install --user --lang en-US
SSStorage.exe shell uninstall --user
```

---

## Conseils d'utilisation

- **Choix des schémas $K / N$** :
  - Sauvegardes courantes sur plusieurs clés USB : `3 / 5` (tolère 2 pertes, ~1,67× d'espace) ou `4 / 7` (tolère 3 pertes, ~1,75× d'espace).
  - Séparation physique données / clés : utilisez une clé fragmentée (p. ex. données `4 / 7` + clé `2 / 3`) stockée en des lieux distincts.
  - Fichiers volumineux (> 4 Go) : préférez `10 / 16` ou `20 / 64` afin de garder chaque fragment sous la limite FAT32 de 4 Gio et de réduire la mémoire vive lors de la restauration.
- **Prérequis de restauration** : le dossier de sortie choisi doit déjà exister (SSStorage ne crée pas de dossier manquant automatiquement). Les fragments corrompus sont ignorés automatiquement tant qu'il reste au moins $K$ fragments valides.
- **Compatibilité des versions** : la version `0.5.1` conserve le format binaire `kFormatVersion = 1` et reste entièrement compatible avec les fichiers `.sss` et `.ssskey` créés avec `v0.1.0`, `v0.2.0`, `v0.2.1`, `v0.2.2`, `0.3.0`, `0.3.1`, `0.3.2`, `0.4.0`, `0.4.1` et `0.5.0`.

---

## Licence et avertissement

Ce projet est un logiciel libre publié sous licence **GNU General Public License v3.0 (GPLv3)**. Consultez [LICENSE](LICENSE) pour le texte complet.

- **Autorisé** : utilisation, copie, modification et redistribution libres, y compris à des fins commerciales.
- **Exigé** : lors de la distribution de versions originales ou dérivées, conserver la mention de copyright et la licence GPLv3, fournir le code source complet correspondant et placer les œuvres dérivées sous licence **GPLv3**.

**Avertissement** : ce logiciel est fourni « en l'état » (AS-IS), sans garantie expresse ou implicite. Vérifiez toujours la restauration sur des copies avant de lui confier des données critiques. L'auteur décline toute responsabilité en cas de perte de données, de perte de clé ou de panne matérielle.
