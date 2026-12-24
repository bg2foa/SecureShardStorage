# SecureShardStorage (SSStorage)

[简体中文](README.md) | [繁體中文](README.zh-TW.md) | [English](README.en.md) | [Français](README.fr.md) | [Deutsch](README.de.md) | [日本語](README.ja.md) | [한국어](README.ko.md) | [Português](README.pt.md) | [Русский](README.ru.md) | [Español](README.es.md)

[![Version](https://img.shields.io/badge/version-0.5.1-blue.svg)](https://github.com/bg2foa/SecureShardStorage/releases)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64%20%2F%20x86-lightgrey.svg)](#)
[![Language](https://img.shields.io/badge/language-C%2B%2B17-00599C.svg)](#)
[![License](https://img.shields.io/badge/license-GPL--3.0-blue.svg)](LICENSE)

**SecureShardStorage (SSStorage)** es una utilidad minimalista para Windows orientada al troceado seguro de archivos, compresión, cifrado opcional y reconstrucción tolerante a fallos mediante códigos Reed-Solomon. Compilada de forma nativa en C++17 con Win32 API y enlace estático, funciona como un único ejecutable autónomo sin dependencias externas, ofreciendo una interfaz gráfica plana monocroma (GUI con cambio en vivo entre 10 idiomas:简体中文, 繁體中文, English, Français, Deutsch, 日本語, 한국어, Português, Русский y Español), un menú contextual global de Windows al estilo 7-Zip (en la edición instaladora) y una interfaz de línea de comandos (CLI) completa.

---

## Características principales

- **Canalización segura de extremo a extremo**: `Archivos / carpetas → empaquetado TAR → compresión → cifrado opcional → transformación CSX-AONT (todo o nada) → fragmentación Cauchy Reed-Solomon K-de-N sobre GF(2^8)`
- **Compresión nativa sin bibliotecas externas**: utiliza `cabinet.dll` integrado en Windows, compatible con **Estándar (MSZIP / DEFLATE)**, **Rápida (XPRESS-Huffman)**, **Máxima (LZMS)** y **Sin compresión (solo TAR)**
- **Modos de cifrado flexibles**:
  - **Ninguno**: solo transformación CSX-AONT y fragmentación Reed-Solomon
  - **Contraseña**: implementación pura en C++17 de **Argon2id** (verificada con los vectores oficiales de **RFC 9106**, con perfiles Rápido / Estándar / Alto) + **AES-256-GCM** acelerado por hardware mediante Windows CNG, con los metadatos del archivo vinculados como AAD
  - **Archivo de clave único (`*.ssskey`)**: clave AES aleatoria de 256 bits vinculada a un UUID de 128 bits (Key Set UUID)
  - **Clave fragmentada (`*.ssskey.001` .. `*.ssskey.064`, 2–64 partes)**: **secreto compartido de Shamir** sobre un campo independiente $GF(2^8)$ (`0x11B`) con umbral $K_k$-de-$N_k$ configurable de forma independiente, reconstrucción de clave independiente y verificación de integridad por carpeta
- **Protección para fragmentos individuales de más de 4 GB**: comprueba automáticamente el tamaño exacto de cada fragmento antes de escribirlo en disco; si un fragmento supera los 4 GB, solicita confirmación al usuario (en CLI con confirmación interactiva o `-y / --yes`)
- **Detección inteligente y restauración tolerante a fallos**:
  - Agrupa automáticamente fragmentos `*.sss` vecinos por su Archive UUID de 128 bits, admite múltiples grupos y selección entre carpetas, omite automáticamente fragmentos dañados y verifica la integridad SHA-256
  - Protección estricta contra recorrido de rutas Zip-Slip durante la extracción TAR más verificación interna autenticada SHA-256
- **Doble distribución (compilación estática nativa x64 y x86)**:
  - **Instalador (`SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`)**: se instala de forma predeterminada en `C:\Program Files\bg2foa-tools\SecureShardStorage` (32 bits: `Program Files (x86)\bg2foa-tools\SecureShardStorage`; al elegir una carpeta con «Examinar...» añade automáticamente `\bg2foa-tools\SecureShardStorage`, mientras que escribir manualmente en el cuadro de ruta respeta la ruta exacta), ofrece instalador y desinstalador localizados en 10 idiomas que siguen automáticamente el idioma del sistema Windows (sin botón manual de cambio de idioma), finaliza automáticamente al completar la instalación, registra el menú contextual en cascada de Windows **`SecureShardStorage`** (para archivos, carpetas y fondo de carpetas incluye **Crear fragmentos**, **Iniciar restauración de archivos** e **Iniciar restauración de clave**, que abren la pestaña correspondiente, importan la ruta en el paso 1 y buscan automáticamente en la carpeta; `.sss`, `.ssskey` y `.ssskey.*` admiten además doble clic y acciones directas), **sincroniza silenciosamente los 10 idiomas del menú contextual mediante `HKCU\Software\Classes\...` sin avisos UAC** al cambiar el idioma en la aplicación instalada (actualizando el Explorador al instante) e incluye desinstalador estándar con avisos localizados que limpia HKLM, HKCU y accesos directos
  - **Portátil (`SSStorage-x64.exe` / `SSStorage-x86.exe`)**: ejecutables autónomos de un solo archivo con la arquitectura en el nombre y sin registro de menú contextual
- **GUI plana minimalista, 10 idiomas y CLI completa**: interfaz monocroma Win32 (proporción vertical 2:3, soporte de arrastrar y soltar, cambio en vivo entre Idioma del sistema, 简体中文, 繁體中文, English, Français, Deutsch, 日本語, 한국어, Português, Русский y Español) junto con subcomandos CLI `split` / `restore` / `verify` / `keygen` / `key-restore`

---

## Cómo funciona y modelo de seguridad

En lugar de limitarse a cortar archivos en trozos simples, SSStorage encadena **archivado seguro, compresión, cifrado opcional, transformación de todo o nada (AONT) y codificación de borrado** en un único flujo integral:

```text
Archivos / Carpetas
  --> 1. Empaquetado TAR seguro --> 2. Compresión nativa --> 3. Cifrado opcional
  --> 4. Transformación CSX-AONT --> 5. Fragmentación Cauchy Reed-Solomon (K-de-N)
```

### 1. Primero empaquetar, luego comprimir (TAR + `cabinet.dll`)
- **Eficiencia en un solo flujo**: tanto archivos individuales como carpetas anidadas se empaquetan en un flujo TAR determinista antes de comprimirse por completo, preservando el contexto de compresión sin reiniciarlo en los límites de los fragmentos.
- **Protección contra manipulaciones y Zip-Slip**: antes de extraer, SSStorage verifica un resumen SHA-256 interno autenticado del flujo TAR y bloquea rutas absolutas o entradas con `..`.

### 2. Modos de protección de claves y datos
- **Contraseña (Argon2id + AES-256-GCM)**: la contraseña nunca se usa directamente como clave; **Argon2id** (verificado según RFC 9106; perfiles Rápido `16 MB, t=2, p=2`, Estándar `64 MB, t=3, p=2`, Alto `256 MB, t=4, p=2`) deriva una clave de 256 bits que cifra los datos con **AES-256-GCM** (Windows CNG) vinculando los metadatos de cabecera como **AAD**.
- **Archivo de clave único (`*.ssskey`)**: genera una clave AES de 256 bits directamente desde el CSPRNG del sistema y la vincula a un Key Set UUID de 128 bits, ideal para guardar la clave por separado de los fragmentos de datos.
- **Clave fragmentada (secreto compartido de Shamir, $K_k$-de-$N_k$)**: divide la clave maestra de 256 bits en hasta 64 partes sobre $GF(2^8)$ (`0x11B`). Cualquier conjunto de $\ge K_k$ partes reconstruye exactamente la clave original, mientras que con menos de $K_k$ partes no se revela ninguna información en sentido teórico de la información.

### 3. Por qué CSX-AONT (todo o nada) antes de fragmentar
- La fragmentación Reed-Solomon por sí sola deja fragmentos locales del contenido original en cada parte; un atacante con un subconjunto podría inspeccionar cabeceras o texto parcial.
- **CSX-AONT** aplica una mezcla reversible encadenada con bloque final SHA-256 sobre $GF(2^8)$. Al depender cada bloque del anterior, **faltar incluso un solo fragmento válido (solo $K-1$) hace colapsar toda la transformación inversa**, impidiendo extraer ninguna parte utilizable por debajo del umbral.

### 4. Fragmentación Cauchy Reed-Solomon $K$-de-$N$ y tolerancia a fallos
- Tras CSX-AONT, los datos se dividen en $K$ bloques iguales y una matriz de **Cauchy** $K \times N$ sobre $GF(2^8)$ (`0x11D`) genera $N$ fragmentos (`.sss.001` .. `.sss.NNN`): los primeros $K$ son bloques sistemáticos de datos y los $N-K$ restantes son bloques de paridad lineal.
- **Cualquier $K$ fragmentos reconstruyen todo**: mientras sobrevivan al menos $K$ fragmentos intactos, el sistema lineal reconstruye los datos sin pérdidas, tolerando hasta $N-K$ fragmentos perdidos o dañados.
- **Omisión automática de fragmentos dañados**: cada fragmento incluye un tráiler SHA-256 independiente de 32 bytes; los fragmentos dañados fallan la verificación y se omiten automáticamente si quedan al menos $K$ válidos.
- **Equilibrio de espacio y tamaño**: si la carga útil comprimida/cifrada es $S$ bytes:
  - El almacenamiento total es aprox. $\frac{N}{K} \cdot S$ (p. ej., `3 / 5` ocupa ~1,67× y tolera perder 2 fragmentos; `4 / 7` ocupa ~1,75× y tolera perder 3 fragmentos).
  - Cada fragmento mide aprox. $\frac{S}{K} + \text{cabecera/tráiler}$ — **aumentar $K$ reduce el tamaño de cada fragmento individual**, mientras que reducir $K$ aumenta el tamaño por fragmento y la memoria necesaria al restaurar.

### 5. Umbrales duales ($K$ para datos, $K_k$ para claves) y uso habitual
Al activar la clave fragmentada, los datos y las claves tienen umbrales independientes:
- **Separación de factores**: reunir $K$ fragmentos de datos sin $K_k$ fragmentos de clave no permite descifrar el archivo, y los fragmentos de clave por sí solos no contienen datos del usuario.
- **Dos vías de restauración**:
  1. **Restaurar la clave por separado**: reconstruya primero un archivo `.ssskey` en la pestaña **Rest. clave** (reutilizable en varios archivos).
  2. **Restauración en un paso**: indique la carpeta de fragmentos `.ssskey.*` en la pestaña **Restaurar** — SSStorage reconstruye la clave en memoria, descifra los archivos y guarda automáticamente el `.ssskey` reconstruido en la carpeta de salida.

---

## Formato de archivos

| Tipo de archivo | Extensión | Descripción |
| :--- | :--- | :--- |
| Fragmentos de datos | `<nombre>.sss.001` .. `<nombre>.sss.255` | Cabecera fija de 128 B (versión de formato, Archive UUID de 128 bits, $K/N$, nonce, parámetros KDF, nombre UTF-8) + carga RS + tráiler SHA-256 de 32 B |
| Archivo de clave único | `<nombre>.ssskey` | Cabecera fija de 64 B (Key Set UUID, etiqueta) + clave AES de 32 B + suma de comprobación SHA-256 |
| Fragmentos de clave | `<nombre>.ssskey.001` .. `<nombre>.ssskey.064` | Cabecera fija de 64 B (Key Set UUID, $K_k / N_k$ (`2 ~ 64`), índice `share_x`) + parte de Shamir de 32 B + suma de comprobación SHA-256 |

> **Nota**: la fragmentación de datos utiliza el formato privado Cauchy Reed-Solomon sobre $GF(2^8)$ (`0x11D`), mientras que CSX-AONT y el secreto compartido de Shamir emplean el polinomio irreducible AES (`0x11B`). No es compatible con otras herramientas externas de fragmentación. Para restaurar un archivo cifrado con claves fragmentadas deben cumplirse ambos umbrales: $K$ para los datos y $K_k$ para la clave.

---

## Estructura del proyecto

```text
SecureShardStorage/
├── build.ps1                 # Script de pruebas y compilación x64/x86
├── LICENSE                   # Licencia (GPL-3.0)
├── README.md                 # Documentación en chino simplificado (por defecto)
├── README.zh-TW.md           # Documentación en chino tradicional
├── README.en.md              # Documentación en inglés
├── README.fr.md              # Documentación en francés
├── README.de.md              # Documentación en alemán
├── README.ja.md              # Documentación en japonés
├── README.ko.md              # Documentación en coreano
├── README.pt.md              # Documentación en portugués
├── README.ru.md              # Documentación en ruso
├── README.es.md              # Documentación en español
├── .gitignore                # Reglas de exclusión de Git
├── src/
│   ├── main.cpp              # Punto de entrada (GUI / CLI / instalador)
│   ├── core/                 # Motor criptográfico y formatos (compress / crypto / gf256 / shard / format / pipeline)
│   ├── gui/                  # Interfaz plana Win32 (app / dialogs / i18n / theme)
│   ├── cli/                  # Subcomandos CLI (split / restore / verify / keygen / key-restore)
│   ├── shell/                # Menú contextual HKLM/HKCU y sincronización en 10 idiomas (solo instalador)
│   ├── setup/                # Instalador autoextraíble, desinstalador y textos en 10 idiomas (setup / setup_i18n / uninstall)
│   ├── tools/                # Empaquetador de carga útil (pack_payload)
│   └── res/                  # Icono, manifiestos y recursos de versión (.rc)
├── tests/
│   └── test_core.cpp         # Pruebas unitarias, criptográficas y de extremo a extremo
└── build/
    ├── x64/                  # Binarios de 64 bits (SSStorage-x64.exe / SSStorage-Setup-x64.exe)
    └── x86/                  # Binarios de 32 bits (SSStorage-x86.exe / SSStorage-Setup-x86.exe)
```

---

## Compilación y pruebas

### Requisitos

- Windows 10 / Windows 11
- Cadena de herramientas **LLVM-MinGW (UCRT)** (`x86_64-w64-mingw32-clang++.exe`, `i686-w64-mingw32-clang++.exe`, `windres` y `llvm-readobj`)
  - Instale `MartinStorsjo.LLVM-MinGW.UCRT` mediante WinGet o defina la variable de entorno `LLVM_MINGW_BIN` apuntando a su carpeta `bin`

### Comandos de compilación

Ejecute en PowerShell:

```powershell
# Ejecutar todas las pruebas unitarias y de extremo a extremo y compilar x64/x86 e instaladores
.\build.ps1

# Recompilar sin ejecutar pruebas
.\build.ps1 -SkipTests
```

Los resultados se generan en `build/x64/` y `build/x86/`:
- `SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`: instaladores autoextraíbles (en `C:\Program Files\bg2foa-tools\SecureShardStorage`; instalador y desinstalador localizados en 10 idiomas siguen automáticamente el idioma del sistema Windows; admiten modo silencioso `/S` y carpeta personalizada `/D=<ruta>`)
- `SSStorage-x64.exe` / `SSStorage-x86.exe`: versiones portátiles autónomas sin registro de menú contextual

---

## Uso de la CLI

```powershell
# Mostrar ayuda
SSStorage.exe --help

# 1. Dividir archivo con cifrado por contraseña (Argon2id + AES-256-GCM)
SSStorage.exe split "D:\secret.pdf" -o "D:\out" -k 3 -n 5 --compress mszip --enc password --pass "YourStrongPass"

# Dividir carpeta con claves fragmentadas (2-de-3 independientes)
SSStorage.exe split "D:\folder" -o "D:\out" -k 4 -n 7 --compress lzms --enc keyshards --kk 2 --nk 3

# Si un fragmento supera 4 GB, la CLI pregunta interactivamente; use -y / --yes para omitir
SSStorage.exe split "D:\huge.bin" -o "D:\out" -k 2 -n 3 --compress store -y

# 2. Restaurar escaneando automáticamente un directorio
SSStorage.exe restore "D:\out" -o "D:\restored" --pass "YourStrongPass"

# Restauración en un paso usando fragmentos de clave (.ssskey.*)
SSStorage.exe restore "D:\out" -o "D:\restored" --keys "D:\keys\folder.ssskey.001" "D:\keys\folder.ssskey.002"

# 3. Verificar integridad de fragmentos y listar grupos de archivos
SSStorage.exe verify "D:\out"

# 4. Generar claves independientes y reconstruir desde fragmentos de clave
SSStorage.exe keygen --shards-dir "D:\keys" --label backup --kk 3 --nk 5
SSStorage.exe key-restore "D:\keys" -o "D:\keys\backup.ssskey"

# 5. Gestión del menú contextual y sincronización de idioma (edición instalada; --user solo HKCU sin admin)
SSStorage.exe shell status
SSStorage.exe shell sync --lang ja-JP
SSStorage.exe shell install --user --lang en-US
SSStorage.exe shell uninstall --user
```

---

## Consejos de uso

- **Elección de preajustes $K / N$**:
  - Copias de seguridad cotidianas en varias unidades USB: `3 / 5` (tolera perder 2 fragmentos, ~1,67× de tamaño) o `4 / 7` (tolera perder 3 fragmentos, ~1,75× de tamaño).
  - Separación física de datos y claves: use claves fragmentadas (p. ej., datos `4 / 7` + clave `2 / 3`) guardadas en lugares distintos.
  - Archivos muy grandes (> 4 GB): prefiera `10 / 16` o `20 / 64` para mantener cada fragmento por debajo del límite de 4 GiB de FAT32 y reducir el uso de memoria al restaurar.
- **Requisito de restauración**: la carpeta de salida elegida debe existir previamente (SSStorage no crea carpetas inexistentes automáticamente). Los fragmentos dañados se omiten automáticamente mientras queden al menos $K$ válidos.
- **Compatibilidad de versiones**: `0.5.1` mantiene la versión binaria `kFormatVersion = 1` y es totalmente compatible con los archivos `.sss` y `.ssskey` creados en `v0.1.0`, `v0.2.0`, `v0.2.1`, `v0.2.2`, `0.3.0`, `0.3.1`, `0.3.2`, `0.4.0`, `0.4.1` y `0.5.0`.

---

## Licencia y descargo de responsabilidad

Este proyecto es software libre publicado bajo la **GNU General Public License v3.0 (GPLv3)**. Consulte [LICENSE](LICENSE) para ver el texto legal completo.

- **Permitido**: uso, copia, modificación y redistribución libres, incluso con fines comerciales.
- **Requerido**: al distribuir obras originales o derivadas se debe conservar el aviso de copyright y la licencia GPLv3, proporcionar el código fuente correspondiente completo y publicar las obras derivadas también bajo **GPLv3**.

**Descargo de responsabilidad**: este software se proporciona «tal cual» (AS-IS), sin garantías de ningún tipo, expresas o implícitas, incluidas las de comerciabilidad o idoneidad para un fin concreto. Verifique siempre la restauración con copias antes de depender de archivos fragmentados para datos críticos. El autor no asume responsabilidad alguna por pérdida de datos, extravío de claves o fallos de hardware.
