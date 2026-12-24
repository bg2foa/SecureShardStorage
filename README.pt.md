# SecureShardStorage (SSStorage)

[简体中文](README.md) | [繁體中文](README.zh-TW.md) | [English](README.en.md) | [Français](README.fr.md) | [Deutsch](README.de.md) | [日本語](README.ja.md) | [한국어](README.ko.md) | [Português](README.pt.md) | [Русский](README.ru.md) | [Español](README.es.md)

[![Version](https://img.shields.io/badge/version-0.5.1-blue.svg)](https://github.com/bg2foa/SecureShardStorage/releases)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64%20%2F%20x86-lightgrey.svg)](#)
[![Language](https://img.shields.io/badge/language-C%2B%2B17-00599C.svg)](#)
[![License](https://img.shields.io/badge/license-GPL--3.0-blue.svg)](LICENSE)

**SecureShardStorage (SSStorage)** é um utilitário minimalista para Windows voltado ao fracionamento seguro de arquivos, compactação, criptografia opcional e reconstrução tolerante a falhas com códigos Reed-Solomon. Compilado nativamente em C++17 e Win32 API com vinculação estática, funciona como um único executável independente sem dependências externas, oferecendo interface gráfica plana monocromática (GUI com alternância em tempo real entre 10 idiomas:简体中文, 繁體中文, English, Français, Deutsch, 日本語, 한국어, Português, Русский e Español), menu de contexto global do Windows no estilo 7-Zip (na versão instaladora) e uma interface de linha de comando (CLI) completa.

---

## Principais recursos

- **Pipeline de segurança de ponta a ponta**: `Arquivos / pastas → empacotamento TAR → compactação → criptografia opcional → transformação CSX-AONT (tudo ou nada) → fragmentação Cauchy Reed-Solomon K-de-N sobre GF(2^8)`
- **Compactação nativa sem bibliotecas externas**: utiliza o `cabinet.dll` nativo do Windows, com suporte a **Padrão (MSZIP / DEFLATE)**, **Rápida (XPRESS-Huffman)**, **Máxima (LZMS)** e **Sem compressão (somente TAR)**
- **Modos flexíveis de criptografia**:
  - **Nenhuma**: apenas CSX-AONT e fragmentação Reed-Solomon
  - **Senha**: **Argon2id** puro em C++17 (validado com os vetores oficiais da **RFC 9106**, com perfis Rápido / Padrão / Alto) + **AES-256-GCM** acelerado por hardware via Windows CNG, com metadados do cabeçalho do arquivo vinculados como AAD
  - **Arquivo de chave único (`*.ssskey`)**: chave AES aleatória de 256 bits vinculada a um Key Set UUID de 128 bits
  - **Chave fragmentada (`*.ssskey.001` .. `*.ssskey.064`, 2–64 partes)**: **Compartilhamento de Segredo de Shamir** sobre um campo independente $GF(2^8)$ (`0x11B`) com limite $K_k$-de-$N_k$ configurável de forma independente, restauração autônoma de chave e verificação de integridade por pasta
- **Proteção para fragmentos individuais acima de 4 GB**: verifica automaticamente o tamanho exato de cada fragmento antes da gravação em disco; se exceder 4 GB, solicita confirmação do usuário (na CLI, confirmação interativa ou `-y / --yes`)
- **Detecção inteligente e restauração tolerante a falhas**:
  - Agrupa automaticamente fragmentos `*.sss` vizinhos pelo Archive UUID de 128 bits, suporta múltiplos grupos e seleção entre pastas, ignora automaticamente fragmentos corrompidos e verifica integridade SHA-256
  - Proteção estrita contra travessia de caminho Zip-Slip na extração TAR e verificação SHA-256 interna autenticada
- **Distribuição dupla (compilação estática nativa x64 e x86)**:
  - **Instalador (`SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`)**: instala por padrão em `C:\Program Files\bg2foa-tools\SecureShardStorage` (32 bits: `Program Files (x86)\bg2foa-tools\SecureShardStorage`; ao escolher uma pasta em «Procurar...» adiciona automaticamente `\bg2foa-tools\SecureShardStorage`, enquanto digitar manualmente na caixa de caminho respeita o caminho exato), oferece instalador e desinstalador localizados em 10 idiomas que seguem automaticamente o idioma do sistema Windows (sem botão manual de troca de idioma), encerra automaticamente ao concluir a instalação, registra o menu de contexto em cascata do Windows **`SecureShardStorage`** (para arquivos, pastas e fundo de pastas inclui **Criar fragmentos**, **Iniciar restauração de arquivos** e **Iniciar restauração de chave**, que abrem a aba correspondente, importam o caminho na etapa 1 e verificam a pasta automaticamente; `.sss`, `.ssskey` e `.ssskey.*` também suportam clique duplo e ações diretas), **sincroniza silenciosamente os 10 idiomas do menu de contexto via `HKCU\Software\Classes\...` sem prompt de UAC** ao trocar o idioma no aplicativo instalado (com atualização imediata do Explorador) e inclui desinstalador padrão com avisos localizados que limpa HKLM, HKCU e atalhos
  - **Portátil (`SSStorage-x64.exe` / `SSStorage-x86.exe`)**: executáveis independentes de arquivo único com identificação de arquitetura no nome e sem registro de menu de contexto
- **GUI plana minimalista, 10 idiomas e CLI completa**: interface monocromática Win32 (proporção retrato 2:3, suporte a arrastar e soltar, troca em tempo real entre Idioma do sistema, 简体中文, 繁體中文, English, Français, Deutsch, 日本語, 한국어, Português, Русский e Español) além dos subcomandos `split` / `restore` / `verify` / `keygen` / `key-restore`

---

## Como funciona e modelo de segurança

Em vez de apenas cortar arquivos em partes simples, o SSStorage encadeia **arquivamento seguro, compactação, criptografia opcional, transformação tudo-ou-nada (AONT) e codificação de apagamento** em um fluxo único:

```text
Arquivos / Pastas
  --> 1. Empacotamento TAR seguro --> 2. Compactação nativa --> 3. Criptografia opcional
  --> 4. Transformação CSX-AONT --> 5. Fragmentação Cauchy Reed-Solomon (K-de-N)
```

### 1. Primeiro empacotar, depois compactar (TAR + `cabinet.dll`)
- **Eficiência em fluxo único**: arquivos individuais e pastas com múltiplos níveis são empacotados em um fluxo TAR determinístico antes da compactação integral, preservando o contexto sem quebras nos limites dos fragmentos.
- **Proteção contra adulteração e Zip-Slip**: antes de extrair, o SSStorage verifica um resumo SHA-256 interno autenticado do fluxo TAR e bloqueia caminhos absolutos ou entradas `..`.

### 2. Modos de proteção de chaves e dados
- **Senha (Argon2id + AES-256-GCM)**: a senha nunca é usada diretamente como chave; o **Argon2id** (validado pela RFC 9106; perfis Rápido `16 MB, t=2, p=2`, Padrão `64 MB, t=3, p=2`, Alto `256 MB, t=4, p=2`) deriva uma chave de 256 bits usada pelo **AES-256-GCM** (Windows CNG) com metadados do cabeçalho vinculados como **AAD**.
- **Arquivo de chave único (`*.ssskey`)**: gera uma chave AES de 256 bits diretamente do CSPRNG do sistema e a associa a um Key Set UUID de 128 bits, ideal para guardar a chave separada dos fragmentos de dados.
- **Chave fragmentada (Shamir's Secret Sharing, $K_k$-de-$N_k$)**: divide a chave mestra de 256 bits em até 64 partes sobre $GF(2^8)$ (`0x11B`). Qualquer conjunto de $\ge K_k$ partes reconstrói exatamente a chave original, enquanto menos de $K_k$ partes não revelam nenhuma informação em sentido teórico-informacional.

### 3. Por que CSX-AONT (tudo ou nada) antes de fragmentar
- A fragmentação Reed-Solomon simples ainda deixa trechos locais dos dados em cada fragmento; um atacante com parte deles poderia inspecionar cabeçalhos ou fragmentos de texto.
- O **CSX-AONT** aplica uma transformação reversível encadeada com bloco final SHA-256 sobre $GF(2^8)$. Como cada bloque depende dos anteriores, **faltar até mesmo 1 fragmento válido (apenas $K-1$) faz a inversão falhar em cascata**, impedindo extrair qualquer conteúdo utilizável abaixo do limite.

### 4. Fragmentação Cauchy Reed-Solomon $K$-de-$N$ e tolerância a falhas
- Após o CSX-AONT, os dados são divididos em $K$ blocos iguais e uma matriz de **Cauchy** $K \times N$ sobre $GF(2^8)$ (`0x11D`) gera $N$ fragmentos (`.sss.001` .. `.sss.NNN`): os $K$ primeiros são blocos de dados sistemáticos e os $N-K$ restantes são blocos de paridade linear.
- **Quaisquer $K$ fragmentos reconstroem tudo**: enquanto restarem ao menos $K$ fragmentos íntegros, o sistema linear recompõe todos os dados sem perdas, tolerando até $N-K$ fragmentos ausentes ou corrompidos.
- **Ignoração automática de fragmentos corrompidos**: cada fragmento possui um rodapé SHA-256 independente de 32 bytes; fragmentos danificados são ignorados automaticamente enquanto houver ao menos $K$ válidos.
- **Equilíbrio entre espaço e tamanho**: para uma carga útil compactada/criptografada de $S$ bytes:
  - O espaço total necessário é de aproximadamente $\frac{N}{K} \cdot S$ (por ex., `3 / 5` usa ~1,67× e tolera perder 2 fragmentos; `4 / 7` usa ~1,75× e tolera perder 3 fragmentos).
  - Cada fragmento ocupa cerca de $\frac{S}{K} + \text{cabeçalho/rodapé}$ — **aumentar $K$ reduz o tamanho de cada fragmento individual**, enquanto reduzir $K$ aumenta o tamanho individual e o pico de memória na restauração.

### 5. Limites duplos ($K$ para dados, $K_k$ para chaves) e uso recomendado
Ao ativar chaves fragmentadas, dados e chaves têm limites independentes:
- **Separação de fatores**: reunir $K$ fragmentos de dados sem $K_k$ fragmentos de chave não permite descriptografar o arquivo, e os fragmentos de chave isolados não expõem dados do usuário.
- **Dois caminhos de restauração**:
  1. **Restaurar chave separadamente**: reconstrua primeiro o `.ssskey` na aba **Rest. chave** (reutilizável em vários arquivos).
  2. **Restauração em etapa única**: informe a pasta de fragmentos `.ssskey.*` na aba **Restaurar** — o SSStorage reconstrói a chave na memória, descriptografa os arquivos e salva automaticamente o `.ssskey` reconstruído na pasta de saída.

---

## Formato dos arquivos

| Tipo | Extensão | Descrição |
| :--- | :--- | :--- |
| Fragmentos de dados | `<nome>.sss.001` .. `<nome>.sss.255` | Cabeçalho fixo de 128 B (versão do formato, Archive UUID de 128 bits, $K/N$, nonce, parâmetros KDF, nome UTF-8) + carga RS + rodapé SHA-256 de 32 B |
| Arquivo de chave único | `<nome>.ssskey` | Cabeçalho fixo de 64 B (Key Set UUID, rótulo) + chave AES de 32 B + soma de verificação SHA-256 |
| Fragmentos de chave | `<nome>.ssskey.001` .. `<nome>.ssskey.064` | Cabeçalho fixo de 64 B (Key Set UUID, $K_k / N_k$ (`2 ~ 64`), índice `share_x`) + parte de Shamir de 32 B + soma de verificação SHA-256 |

> **Observação**: a fragmentação de dados utiliza o formato privado Cauchy Reed-Solomon sobre $GF(2^8)$ (`0x11D`), enquanto o CSX-AONT e o compartilhamento de Shamir usam o polinômio AES (`0x11B`). O formato não é compatível com utilitários de terceiros. Para restaurar arquivos criptografados com chaves fragmentadas, é necessário atingir ambos os limites: $K$ para os dados e $K_k$ para a chave.

---

## Estrutura do projeto

```text
SecureShardStorage/
├── build.ps1                 # Script de testes e compilação x64/x86
├── LICENSE                   # Licença (GPL-3.0)
├── README.md                 # Documentação em chinês simplificado (padrão)
├── README.zh-TW.md           # Documentação em chinês tradicional
├── README.en.md              # Documentação em inglês
├── README.fr.md              # Documentação em francês
├── README.de.md              # Documentação em alemão
├── README.ja.md              # Documentação em japonês
├── README.ko.md              # Documentação em coreano
├── README.pt.md              # Documentação em português
├── README.ru.md              # Documentação em russo
├── README.es.md              # Documentação em espanhol
├── .gitignore                # Regras de ignorar do Git
├── src/
│   ├── main.cpp              # Ponto de entrada (GUI / CLI / instalador)
│   ├── core/                 # Núcleo e formatos (compress / crypto / gf256 / shard / format / pipeline)
│   ├── gui/                  # Interface plana Win32 (app / dialogs / i18n / theme)
│   ├── cli/                  # Subcomandos CLI (split / restore / verify / keygen / key-restore)
│   ├── shell/                # Menu de contexto HKLM/HKCU e sincronização em 10 idiomas (somente instalador)
│   ├── setup/                # Instalador autoextraível, desinstalador e textos em 10 idiomas (setup / setup_i18n / uninstall)
│   ├── tools/                # Empacotador de carga útil (pack_payload)
│   └── res/                  # Ícone, manifestos e recursos de versão (.rc)
├── tests/
│   └── test_core.cpp         # Suíte de testes unitários e ponta a ponta
└── build/
    ├── x64/                  # Binários 64 bits (SSStorage-x64.exe / SSStorage-Setup-x64.exe)
    └── x86/                  # Binários 32 bits (SSStorage-x86.exe / SSStorage-Setup-x86.exe)
```

---

## Compilação e testes

### Pré-requisitos

- Windows 10 / Windows 11
- Toolchain **LLVM-MinGW (UCRT)** (`x86_64-w64-mingw32-clang++.exe`, `i686-w64-mingw32-clang++.exe`, `windres` e `llvm-readobj`)
  - Instale `MartinStorsjo.LLVM-MinGW.UCRT` via WinGet ou defina `LLVM_MINGW_BIN` apontando para a pasta `bin`

### Comandos de compilação

Execute no PowerShell:

```powershell
# Executar todos os testes unitários e ponta a ponta e compilar x64/x86 e instaladores
.\build.ps1

# Recompilar sem executar os testes
.\build.ps1 -SkipTests
```

Os binários são gerados em `build/x64/` e `build/x86/`:
- `SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`: instaladores autoextraíveis (instalam em `C:\Program Files\bg2foa-tools\SecureShardStorage`; instalador e desinstalador localizados em 10 idiomas seguem automaticamente o idioma do sistema Windows; suportam modo silencioso `/S` e diretório personalizado `/D=<caminho>`)
- `SSStorage-x64.exe` / `SSStorage-x86.exe`: versões portáteis independentes sem registro de menu de contexto

---

## Uso da CLI

```powershell
# Exibir ajuda
SSStorage.exe --help

# 1. Dividir arquivo com criptografia por senha (Argon2id + AES-256-GCM)
SSStorage.exe split "D:\secret.pdf" -o "D:\out" -k 3 -n 5 --compress mszip --enc password --pass "YourStrongPass"

# Dividir pasta com chaves fragmentadas (2-de-3 independentes)
SSStorage.exe split "D:\folder" -o "D:\out" -k 4 -n 7 --compress lzms --enc keyshards --kk 2 --nk 3

# Se um fragmento exceder 4 GB, a CLI pede confirmação; use -y / --yes para pular
SSStorage.exe split "D:\huge.bin" -o "D:\out" -k 2 -n 3 --compress store -y

# 2. Restaurar verificando um diretório automaticamente
SSStorage.exe restore "D:\out" -o "D:\restored" --pass "YourStrongPass"

# Restauração em etapa única usando fragmentos de chave (.ssskey.*)
SSStorage.exe restore "D:\out" -o "D:\restored" --keys "D:\keys\folder.ssskey.001" "D:\keys\folder.ssskey.002"

# 3. Verificar integridade dos fragmentos e listar grupos encontrados
SSStorage.exe verify "D:\out"

# 4. Geração autônoma de chaves e reconstrução a partir de fragmentos
SSStorage.exe keygen --shards-dir "D:\keys" --label backup --kk 3 --nk 5
SSStorage.exe key-restore "D:\keys" -o "D:\keys\backup.ssskey"

# 5. Gerenciamento do menu de contexto e sincronização de idioma (edição instalada; --user só HKCU sem admin)
SSStorage.exe shell status
SSStorage.exe shell sync --lang ja-JP
SSStorage.exe shell install --user --lang en-US
SSStorage.exe shell uninstall --user
```

---

## Dicas de uso

- **Escolha de predefinições $K / N$**:
  - Backups locais ou em vários pendrives: `3 / 5` (tolera perder 2 fragmentos, ~1,67× de espaço) ou `4 / 7` (tolera perder 3 fragmentos, ~1,75× de espaço).
  - Separação física entre dados e chaves: use chaves fragmentadas (por ex., dados `4 / 7` + chave `2 / 3`) armazenadas em locais distintos.
  - Arquivos muito grandes (> 4 GB): prefira `10 / 16` ou `20 / 64` para manter cada fragmento abaixo do limite de 4 GiB do FAT32 e reduzir o pico de RAM na restauração.
- **Pré-requisito de restauração**: a pasta de saída escolhida deve existir previamente (o SSStorage não cria pastas ausentes automaticamente). Fragmentos corrompidos são ignorados automaticamente enquanto restarem ao menos $K$ válidos.
- **Compatibilidade de versões**: a `0.5.1` mantém a versão de formato `kFormatVersion = 1` e é totalmente compatível com arquivos `.sss` e `.ssskey` criados nas versões `v0.1.0`, `v0.2.0`, `v0.2.1`, `v0.2.2`, `0.3.0`, `0.3.1`, `0.3.2`, `0.4.0`, `0.4.1` e `0.5.0`.

---

## Licença e isenção de responsabilidade

Este projeto é um software livre licenciado sob a **GNU General Public License v3.0 (GPLv3)**. Consulte [LICENSE](LICENSE) para o texto legal completo.

- **Permitido**: uso, cópia, modificação e redistribuição livres, inclusive para fins comerciais.
- **Obrigatório**: ao distribuir versões originais ou modificadas, manter o aviso de direitos autorais e a licença GPLv3, disponibilizar o código-fonte completo correspondente e licenciar obras derivadas também sob **GPLv3**.

**Isenção de responsabilidade**: este software é fornecido "no estado em que se encontra" (AS-IS), sem garantias explícitas ou implícitas. Sempre teste a restauração em cópias antes de confiar dados críticos a arquivos fragmentados. O autor não se responsabiliza por perda de dados, extravio de chaves ou falhas de hardware.
