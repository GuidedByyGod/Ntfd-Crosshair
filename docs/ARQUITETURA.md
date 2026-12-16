# Arquitetura — Ntfd Crosshair

Este documento descreve a arquitetura do **Ntfd Crosshair** e o que o
aplicativo toca no Windows. Ele acompanha o código parcial publicado neste
repositório; a implementação do overlay e o launcher do modo Fullscreen/UIAccess
foram omitidos de propósito (veja [O que foi omitido](#o-que-foi-omitido)).

## 1. Visão geral

O Ntfd Crosshair é um aplicativo nativo Win32 (`wWinMain`) com duas janelas
principais:

1. **Painel de configuração** — janela própria sem moldura (`WS_POPUP`),
   desenhada inteiramente com GDI+, com navegação por abas, sliders, paleta de
   cores, toggles, perfis e importação de imagens.
2. **Overlay da mira** — janela em camadas, transparente e *click-through*, que
   desenha apenas a mira no centro do monitor do jogo.

Não há injeção de DLL, hooks, threads remotas, leitura/escrita de memória de
outros processos, captura de tela ou registro do Windows. A única conexão de
rede é a verificação automática de atualizações via HTTPS (manifesto
`version.json` (em repositório privado de releases) e, quando há versão nova, o
instalador. A detecção do
FiveM é somente leitura da lista de processos.

### Modos de execução

- **Normal (`asInvoker`)** — é o app distribuído para uso em janela/borderless.
  O executável tem manifesto `asInvoker`, DPI Per-Monitor V2 e não pede
  elevação.
- **Fullscreen/UIAccess (opcional, não incluído neste repositório)** — o app
  original também tem um launcher separado, elevado, que inicia um "Core" com
  token UIAccess; o Core cria o overlay na banda 2 do DWM
  (`CreateWindowInBand`) para ficar acima de fullscreen real. O launcher, seus
  manifests e o recurso embutido do Core estão fora deste repositório.

## 2. Mapa de módulos

```
src/
├── app.h              # Contrato compartilhado: tipos, constantes, globais, declarações
├── app.cpp            # Estado/config/perfis, GDI+, mira, caminhos, detecção do FiveM
├── main.cpp           # wWinMain: bootstrap, DPI, instância única, GDI+/COM, loop
├── main_window.cpp    # Painel principal custom-drawn, páginas, input, timers
├── dialogs.cpp        # Splash animado e janela de perfis
├── overlay.cpp        # [OMITIDO] janela de overlay em camadas e composição
└── uiaccess_launcher.cpp # [OMITIDO] launcher elevado do modo Fullscreen
```

### `app.h` — modelo compartilhado

Define:

- Constantes de identidade e janelas: `kAppName`, `kAppVersion`, classes
  `NtfdCrosshair.Main`, `NtfdCrosshair.Splash`, `NtfdCrosshair.Profiles`.
- Dimensões lógicas do painel (`kWinW = 1010`, `kWinH = 648`), timers
  (`kTimerWorld = 1` a cada 500 ms, `kTimerMouse = 3` a cada 16 ms,
  `kTimerSplash = 2`), `kMsgSplashDone = WM_APP + 1` e
  `kMsgUpdateChanged = WM_APP + 2`.
- Enums `CrosshairType` (`kTypeDot = 0`, `kTypeCross = 1`, `kTypeImage = 2`) e
  `Page` (`Mira`, `Banner`, `Resetar`, `Sobre`).
- Constantes de atualização: `kAppVersion`, `kRepoUrl`, `kUpdateManifestUrl`,
  `UpdateStatus` e `UpdateInfo`.
- Tema de cores fixo (`namespace Rgb`).
- Estrutura `Settings`: flags de comportamento, dados da mira (tipo, cor, borda,
  contorno, tamanho, largura, altura, opacidade, offsets, caminho da imagem) e
  caminho do wallpaper.
- Estrutura `Fonts`: fontes GDI+ por papel (título, navegação, corpo, valores,
  splash, diálogo).
- Globais de estado (`g_settings`, `g_fonts`, `g_page`, `g_fiveMRunning`,
  `g_overlayVisible`, `g_scale`, imagens carregadas etc.).
- Declarações das funções de configuração, desenho, overlay e janelas.

### `app.cpp` — estado, persistência e desenho da mira

Responsabilidades:

- **Configuração**: lê/grava INI via APIs de perfil do Windows
  (`GetPrivateProfileStringW`, `GetPrivateProfileIntW`,
  `WritePrivateProfileStringW`). Cores são salvas como `#RRGGBB`.
- **Perfis**: lista `profiles\*.ini` com `FindFirstFileW`/`FindNextFileW`, cria
  nomes saneados (remove `<>:"/\|?*` e caracteres de controle, faz trim e limita
  a 40 caracteres), salva/carrega/exclui perfis.
- **Caminhos**: `AppDataDir()` usa `SHGetKnownFolderPath(FOLDERID_LocalAppData)`
  (com fallback para `%LOCALAPPDATA%` e pasta do exe); configuração em
  `%LOCALAPPDATA%\NotFound\NtfdCrosshair\settings.ini` e perfis em
  `%LOCALAPPDATA%\NotFound\NtfdCrosshair\profiles\`.
- **Imagens**: `EnsureImages()` recarrega o wallpaper e a imagem da mira somente
  quando o caminho salvo muda; usa `Gdiplus::Image` diretamente do arquivo
  escolhido pelo usuário.
- **Branding**: `LoadBrandAssets()` carrega o logo embutido no executável
  (recurso `RCDATA` ID 100) via `FindResourceW`/`LoadResource` e
  `SHCreateMemStream` para um `Gdiplus::Image`. O ícone (ID 1) é recurso do
  executável. Esses assets não estão neste repositório.
- **Desenho**: utilitários GDI+ (`FillRound`, `StrokeRound`, `DrawTextUi`,
  `DrawMark`, `DrawBrandLogo`) e `DrawCrosshair(g, center, settings, alphaMul,
  previewScale)`.
  - **Ponto**: elipse com raio base `4.6 * size`, escalada por `width`/`height`,
    com contorno opcional.
  - **Cruz**: polígono em cruz com braços `17 * size * width/height` e espessura
    mínima derivada de `1.7 * size`; contorno opcional com junta mitre.
  - **Imagem**: desenha a imagem carregada escalada por `size * width/height`
    com matriz de opacidade.
  - O mesmo `DrawCrosshair` é usado na prévia do painel (com `previewScale`
    maior) e no overlay real.
- **Aplicação**: `ApplySettings(save)` recarrega imagens, chama
  `UpdateOverlayNow()`, invalida o painel para repintar e, opcionalmente, salva o
  INI.
- **Detecção do FiveM**: `IsFiveMRunning()` tira um snapshot de processos
  (`CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)`), percorre com
  `Process32FirstW`/`Process32NextW`, converte o nome para minúsculas e procura
  a substring `fivem`. Não abre o processo nem lê memória.
- **Atualizações**: `StartUpdateCheck()` dispara uma thread que faz GET HTTPS via
  WinHTTP do `version.json`, compara a versão com `kAppVersion` (semântica
  `major.minor.patch`), baixa o instalador indicado, confere o SHA-256 com
  BCrypt e salva em `%LOCALAPPDATA%\NotFound\NtfdCrosshair\updates`. O estado
  fica em `g_updateInfo` (protegido por mutex) e a UI é notificada por
  `PostMessageW(kMsgUpdateChanged)`. `InstallDownloadedUpdate()` executa o
  instalador baixado e fecha o app; `OpenRepository()` abre `kRepoUrl` no
  navegador via `ShellExecuteW`.

### `main.cpp` — bootstrap

Fluxo de `wWinMain`:

1. `SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2)` e
   `SetCurrentProcessExplicitAppUserModelID(L"NotFound.NtfdCrosshair")`.
2. Instância única com mutex `Local\NtfdCrosshair.Instance`; se já existir,
   restaura e foca a janela principal existente.
3. `CoInitializeEx(COINIT_APARTMENTTHREADED)` e `GdiplusStartup`.
4. `LoadSettings()`, `CreateFonts()`, `LoadBrandAssets()`, `CreateMainWindow()`.
5. `CreateOverlayWindow()` e `StartUpdateCheck()` (verificação automática de
   atualizações).
6. Se `introAnimation` estiver ligado, `PlayIntro()` (splash em janela em
   camadas); senão mostra a janela principal e chama `UpdateOverlayNow()`.
7. Loop `GetMessageW`/`TranslateMessage`/`DispatchMessageW` até a janela ser
   fechada.
8. Libera fontes, desliga GDI+ e COM e libera o mutex.

### `main_window.cpp` — painel principal

- Janela `WS_POPUP` com classe `NtfdCrosshair.Main`, tamanho lógico 1010×648
  escalado por DPI (`g_scale = GetDpiForWindow / 96`).
- Pintura em `PaintMain`: cria DC de memória + bitmap GDI, desenha um bitmap
  GDI+ 32bpp (fundo com gradiente ou wallpaper, sidebar, header, página atual,
  popover de paleta, toast, editor de valor quando ativo) e copia para a tela.
- Cantos arredondados/tema escuro via `DwmSetWindowAttribute` (atributos 20, 33
  e 34) quando a versão do Windows suporta; versão obtida com
  `RtlGetVersion` de `ntdll.dll` apenas para decidir se aplica os atributos.
- **Páginas** (enum `Page`):
  - **Mira**: toggle "Mira personalizada", prévia ao vivo, tipo (Ponto/Cruz/
    Imagem), importar/remover imagem, cor da mira (paleta), contorno e cor da
    borda, sliders de tamanho, largura, altura, borda, opacidade, offsets X/Y,
    toggles de comportamento.
  - **Banner**: importar/remover wallpaper do fundo do painel.
  - **Resetar**: `ResetAllSettings()` restaura tudo aos padrões.
  - **Sobre**: nome e versão (`kAppVersion`), link/botão do repositório,
    status da atualização automática e botões para verificar novamente ou
    instalar/baixar uma atualização quando disponível.
- Interação própria: cada controle se registra como *hotspot* retangular
  (`AddHotspot`), com hit-test em coordenadas lógicas; hover/pressed; arrastar
  sliders (limitado a ~120 Hz); botão de valor abre um `EDIT` filho temporário
  para digitar número; `IFileOpenDialog` escolhe imagens com filtro
  `*.png;*.jpg;*.jpeg;*.bmp;*.gif`.
- Cabeçalho com botões Perfis (abre `ShowProfilesDialog`) e Minimizar; arrastar
  a janela pelos 92 px superiores (`WM_NCHITTEST` devolve `HTCAPTION` fora de
  controles).
- **Timers**:
  - `kTimerMouse` (16 ms): chama `RefreshOverlayVisibility()` para atualizar
    visibilidade da mira (M1/M2, FiveM etc.) sem redesenhar o painel inteiro.
  - `kTimerWorld` (500 ms): consulta `IsFiveMRunning()`, atualiza
    `g_fiveMRunning`, chama `RefreshOverlayVisibility()` e limpa toasts
    expirados.
- `WM_CLOSE` salva configurações; `WM_DESTROY` mata timers, fecha perfis,
  destrói o overlay (`DestroyOverlayWindow`) e posta `WM_QUIT`.
- `kMsgUpdateChanged` (custom `WM_APP + 2`) apenas invalida o painel para
  mostrar o novo estado da atualização.
- `WM_DPICHANGED` atualiza escala e tamanho da janela.

### `dialogs.cpp` — splash e perfis

- **Splash**: janela em camadas `NtfdCrosshair.Splash` (`WS_EX_LAYERED |
  WS_EX_TOOLWINDOW | WS_EX_TOPMOST`) desenhada com GDI+ e apresentada com
  `UpdateLayeredWindow`; animação por timer (`kTimerSplash`) até
  `kMsgSplashDone`; ao terminar, mostra a janela principal e atualiza o overlay.
- **Perfis**: janela `NtfdCrosshair.Profiles` com lista de perfis
  (`ListProfiles()`), resumo do perfil selecionado, botões salvar/carregar/
  excluir, campo de nome (`EDIT`) e validação via `SaveProfile`/
  `LoadProfile`/`DeleteProfile`. Também usa `DwmSetWindowAttribute` para cantos
  arredondados/escuro.

### `overlay.cpp` (omitido neste repositório)

O comportamento documentado da implementação original:

- **Janela**: classe `NtfdCrosshair.Overlay`; estilos estendidos
  `WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW |
  WS_EX_NOACTIVATE` — transparente, click-through, sempre no topo, fora do
  Alt+Tab e sem roubar foco. `WM_MOUSEACTIVATE` retorna `MA_NOACTIVATE`,
  `WM_NCHITTEST` retorna `HTTRANSPARENT`, `WM_ERASEBKGND` retorna 1.
- **Composição**: calcula o tamanho da camada ao redor da mira (margem de 6 px
  em `kPad`), desenha `DrawCrosshair` em um `Gdiplus::Bitmap` 32bpp ARGB com
  fundo transparente, converte o alpha reto para **pré-multiplicado**, copia
  para uma DIB section de 32 bits e apresenta com `UpdateLayeredWindow`
  (`ULW_ALPHA`, `AC_SRC_ALPHA`).
- **Posição**: escolhe o monitor com `MonitorFromWindow` (a janela em primeiro
  plano quando o FiveM está rodando; senão a janela principal), usa
  `GetMonitorInfoW().rcMonitor` como retângulo físico, centraliza e soma
  `offsetX`/`offsetY`.
- **Visibilidade**:
  - `BaseOverlayVisible`: `enabled`, imagem necessária para o tipo Imagem,
    `showOnlyWithFiveM` exige `g_fiveMRunning`.
  - `OverlayShouldBeVisible`: se `hideWhenAiming`, esconde enquanto
    `GetAsyncKeyState(VK_LBUTTON | VK_RBUTTON)` estiver pressionado e mantém um
    atraso de retorno de 200 ms (`kReturnDelayMs`) depois de soltar.
  - `RefreshOverlayVisibility` (chamado pelo timer de 16 ms e 500 ms) transita
    entre mostrar/ocultar sem reconstruir o bitmap a cada frame; quando precisa
    mostrar, chama `UpdateOverlayNow()` e reafirma topmost.
  - `EnsureOverlayTopmost` reafirma `HWND_TOPMOST` a cada 2 s quando não está na
    banda 2 do DWM.
- **Modo UIAccess** (`#ifdef NTFD_UIACCESS`): se o processo tem token UIAccess,
  tenta criar a janela com `CreateWindowInBand` na banda 2
  (`kZbidUIAccess = 2`); nesse modo não usa `HWND_TOPMOST` forçado.
- **Destruição**: `DestroyOverlayWindow` destrói a janela e zera
  `g_overlayVisible`.

### `uiaccess_launcher.cpp` (omitido neste repositório)

Resumo do modo Fullscreen/UIAccess do app original:

- Executável separado com manifesto `requireAdministrator`, mesma marca do app.
- Verifica se o app já está aberto (lista de processos por nome).
- Habilita privilégios no token atual (`SeDebugPrivilege`,
  `SeAssignPrimaryTokenPrivilege`, `SeIncreaseQuotaPrivilege`), localiza o
  processo `winlogon.exe` da sessão, duplica/empresta o token para definir
  `TokenUIAccess = TRUE` em um token primário do próprio launcher e inicia o
  Core com `CreateProcessAsUserW` (fallback `CreateProcessWithTokenW`).
- O Core (`Ntfd Crosshair Core.exe`, marcado com `uiAccess=true` no manifesto) é
  embutido como `RCDATA 101` no launcher, extraído para
  `%LOCALAPPDATA%\NotFound\NtfdCrosshair\Ntfd Crosshair Core.exe` e executado.
- O Core detecta o token UIAccess e usa a banda 2 do DWM para ficar acima de
  fullscreen real.

O launcher e o Core não fazem parte deste repositório.

## 3. Fluxo de dados

```
Usuário interage com o painel
        │
        ▼
main_window.cpp (hotspots, sliders, botões, typos, file dialog)
        │  altera g_settings em memória
        ▼
ApplySettings(save)
        ├── EnsureImages() ── carrega wallpaper/imagem via GDI+ se caminho mudou
        ├── UpdateOverlayNow() ── overlay.cpp recalcula tamanho/bitmap/posição
        │                          └── DrawCrosshair() (app.cpp)
        ├── InvalidateRect(g_main) ── repinta o painel
        └── SaveSettings() ── settings.ini via WritePrivateProfileStringW

Timer 16 ms ──► RefreshOverlayVisibility()
                  ├── BaseOverlayVisible(): enabled, imagem, FiveM
                  ├── hideWhenAiming? GetAsyncKeyState(M1/M2)
                  └── UpdateOverlayNow() ou ShowWindow(SW_HIDE)

Timer 500 ms ──► IsFiveMRunning()
                  └── CreateToolhelp32Snapshot → nomes de processos com "fivem"
                  └── atualiza g_fiveMRunning → RefreshOverlayVisibility()

StartUpdateCheck (thread) ──► GET HTTPS version.json (WinHTTP)
                  ├── compara com kAppVersion
                  ├── se nova: baixa instalador + verifica SHA-256 (BCrypt)
                  └── salva em updates\ e notifica kMsgUpdateChanged
```

## 3.1. Atualização automática e instalador

- **Manifesto**: `version.json` no repositório privado de releases, com
  `version`, `url`, `sha256` e `notes`. O app faz a verificação automaticamente
  ao abrir.
- **Fluxo**: se a versão remota for maior e houver `url` + `sha256`, baixa o
  instalador, valida o SHA-256 e deixa pronto para instalar na aba **Sobre**.
  Se só houver versão maior sem URL, mostra "nova versão disponível" e o botão
  abre o link.
- **Instalador (fora deste repositório público)**: Inno Setup, instalação por
  usuário em `%LOCALAPPDATA%\Programs\Ntfd Crosshair`, com atalhos, desinstalador
  e verificação do Visual C++ Redistributable 2015-2022 x64 (baixa e instala se
  faltar) e checagem de Windows 10/11 x64.

## 4. Dados persistidos

### `settings.ini`

Local: `%LOCALAPPDATA%\NotFound\NtfdCrosshair\settings.ini`

| Seção | Chave | Padrão | Faixa / observação |
|---|---|---|---|
| General | `ShowOnlyWithFiveM` | `1` | 0/1 |
| General | `IntroAnimation` | `1` | 0/1 |
| General | `HideWhenAiming` | `0` | 0/1 |
| Crosshair | `Enabled` | `1` | 0/1 |
| Crosshair | `Type` | `1` (Cruz) | 0=Ponto, 1=Cruz, 2=Imagem |
| Crosshair | `Color` | `#FFFFFF` | `#RRGGBB` |
| Crosshair | `Outline` | `1` | 0/1 |
| Crosshair | `OutlineColor` | `#000000` | `#RRGGBB` |
| Crosshair | `Size` | `1.0` | 0.5–2.0 |
| Crosshair | `Width` | `1.0` | 0.5–2.0 |
| Crosshair | `Height` | `1.0` | 0.5–2.0 |
| Crosshair | `Border` | `1` | 0–6 px |
| Crosshair | `Opacity` | `100` | 10–100 % |
| Crosshair | `OffsetX` | `0` | -300–300 |
| Crosshair | `OffsetY` | `0` | -300–300 |
| Crosshair | `ImagePath` | vazio | caminho local escolhido pelo usuário |
| Banner | `Wallpaper` | vazio | caminho local escolhido pelo usuário |

### Perfis

Local: `%LOCALAPPDATA%\NotFound\NtfdCrosshair\profiles\*.ini`

Cada perfil usa o mesmo formato de `WriteSettingsTo`/`ReadSettingsFrom`, com o
nome do arquivo sendo o nome do perfil saneado + `.ini`.

## 5. O que o app toca no Windows (detalhado)

### Processos

- `CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)`
- `Process32FirstW` / `Process32NextW`
- `CloseHandle`
- `CharLowerBuffW` apenas para comparação do nome.

Não há `OpenProcess`, `ReadProcessMemory`, `WriteProcessMemory`,
`CreateRemoteThread` ou `VirtualAllocEx` no app normal.

### Entrada

- `GetAsyncKeyState(VK_LBUTTON)` e `GetAsyncKeyState(VK_RBUTTON)` no overlay
  (somente leitura do estado dos botões do mouse; usado apenas quando
  `hideWhenAiming` está ligado).
- Mensagens de mouse/teclado das próprias janelas (painel, perfis, splash).
- Nenhum `SetWindowsHookEx`, `SendInput`, `keybd_event` ou `mouse_event`.

### Janelas e desenho

- `RegisterClassExW`, `CreateWindowExW`, `ShowWindow`, `SetWindowPos`,
  `DestroyWindow`, `DefWindowProcW`.
- `UpdateLayeredWindow` (overlay e splash), `CreateDIBSection`,
  `CreateCompatibleDC`, `GetDC`/`ReleaseDC`, `SelectObject`, `DeleteObject`.
- GDI+ (`GdiplusStartup`, `Graphics`, `Bitmap`, `Image`, `ImageAttributes`,
  `Font`, `Pen`, `SolidBrush`, `LinearGradientBrush`, `GraphicsPath`).
- `MonitorFromWindow`, `GetMonitorInfoW`, `GetForegroundWindow`.
- `DwmSetWindowAttribute` (próprias janelas) e `RtlGetVersion` (consulta de
  versão do Windows para decidir recursos visuais).
- `SetProcessDpiAwarenessContext`, `GetDpiForSystem`, `GetDpiForWindow`,
  `WM_DPICHANGED`.

### Arquivos e pastas

- `SHGetKnownFolderPath(FOLDERID_LocalAppData)` e
  `GetEnvironmentVariableW(L"LOCALAPPDATA")` (fallback).
- `GetModuleFileNameW` (fallback).
- `CreateDirectoryW`, `GetFileAttributesW`, `FindFirstFileW`, `FindNextFileW`,
  `FindClose`, `DeleteFileW`.
- `GetPrivateProfileStringW`, `GetPrivateProfileIntW`,
  `WritePrivateProfileStringW` para INI.
- `Gdiplus::Image` para abrir imagens locais escolhidas via `IFileOpenDialog`.
- `GetModuleHandleW(L"ntdll.dll")` + `GetProcAddress("RtlGetVersion")` apenas
  para versão do Windows.

### Recursos e branding

- O app original embute o ícone (recurso `ICON` ID 1) e o logo (recurso `RCDATA`
  ID 100) no executável, carregados por `LoadIconW`, `FindResourceW`,
  `LoadResource`, `LockResource` e `SHCreateMemStream`.
- Esses assets e os arquivos `.rc` não estão neste repositório.

### Rede e Registro

- `WinHttpOpen`, `WinHttpConnect`, `WinHttpOpenRequest`, `WinHttpSendRequest`,
  `WinHttpReceiveResponse`, `WinHttpReadData`, `WinHttpSetTimeouts` para GET
  HTTPS do `version.json` (e do instalador quando há versão nova).
- `BCryptOpenAlgorithmProvider`, `BCryptHashData`, `BCryptFinishHash` para o
  SHA-256 do instalador baixado.
- `ShellExecuteW` para abrir o repositório no navegador e executar o instalador
  baixado.
- Nenhuma API de Registro no app (o instalador registra a desinstalação).
- Sem telemetria, analytics ou envio de dados de uso.

## 6. O que foi omitido

| Omitido | Motivo |
|---|---|
| `src/overlay.cpp` | Implementação do overlay (parte central do app); sem ela os símbolos `CreateOverlayWindow`, `DestroyOverlayWindow`, `UpdateOverlayNow`, `RefreshOverlayVisibility` ficam indefinidos e o build não linka. |
| `src/uiaccess_launcher.cpp` + manifests/rc do modo Fullscreen | Launcher elevado e artefatos do modo UIAccess não fazem parte da versão pública de leitura. |
| `build.bat` | Script de build com compilador, bibliotecas e etapas de geração do executável. |
| `NtfdCrosshair.rc`, `src/*.manifest`, `src/uiaccess.rc` | Recursos e manifestos de build. |
| `installer/` (script Inno Setup), `dist/` | Gerador do instalador e instaladores gerados; não fazem parte deste repositório público. |
| `version.json`, releases/instaladores | Ficam em repositório privado separado; não são versionados neste repositório público. |
| `assets/` (`ntfd-logo.png`, `ntfd-app.ico`, README de marca) | Assets de marca, não licenciados com o código. |
| `build/`, `dist/` | Artefatos de compilação/distribuição; ignorados no `.gitignore`. |

Por isso, os arquivos deste repositório **não constituem um projeto
compilável**. Eles servem para estudo de arquitetura e entendimento do
comportamento do app.

## 7. Limitações e decisões de design

- **Single instance** via mutex nomeado `Local\NtfdCrosshair.Instance`.
- **Sem seletor de monitor**: a mira aparece no centro do monitor da janela
  principal (ou da janela em primeiro plano quando o FiveM está rodando),
  somando os offsets configurados.
- **Detecção do FiveM por nome de processo**: qualquer processo com `fivem` no
  nome conta; é uma leitura leve (timer de 500 ms), sem abrir processos.
- **DPI**: painel escala por DPI (`PerMonitorV2`); overlay usa o retângulo
  físico do monitor (`rcMonitor`) para não deslocar em monitores com escala
  diferente.
- **Modo normal vs fullscreen**: o overlay em camadas comum fica acima de
  janelas borderless/janela, mas não de fullscreen exclusivo; para fullscreen
  real o app original usa o modo UIAccess/banda 2 (não incluído aqui).
- **Sem persistência de imagens**: o INI guarda apenas o caminho local; os
  arquivos originais ficam onde o usuário escolheu.
- **Sem telemetria**. A única rede é a verificação automática de atualizações
  via HTTPS no repositório privado de releases e o download do instalador quando
  houver versão nova (acesso ao GitHub privado exige autenticação/token).
- **Não compilável por design**: a ausência de `overlay.cpp` e dos arquivos de
  build/recursos é intencional.

## 8. Licença

Veja [../LICENSE.md](../LICENSE.md). O código é disponibilizado como
**source-available** para leitura e estudo; compilar, redistribuir ou vender não
é permitido sem autorização. A marca NotFound/NTFD e seus assets não estão
incluídos nem licenciados por este repositório.
