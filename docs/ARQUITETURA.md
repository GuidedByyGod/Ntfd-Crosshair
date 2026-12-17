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
outros processos, captura de tela, registro do Windows nem conexões de rede.
A detecção do FiveM é somente leitura da lista de processos.

### Modos de execução

- **Modo instalado (UIAccess/Fullscreen)**: o instalador distribui o launcher
  `Ntfd Crosshair.exe` (arquivo único com o Core `uiAccess="true"` embutido).
  Os atalhos do Menu Iniciar e da Área de Trabalho (tarefa marcada por padrão no
  instalador) apontam para ele; não há app separado sem UIAccess instalado.
  - **Build normal (`asInvoker`)** — continua sendo compilado no projeto para
    uso em janela/borderless (não é instalado).
- **Fullscreen/UIAccess (não incluído neste repositório)** — o launcher
  separado, elevado, inicia o Core com token UIAccess; o Core cria o overlay na
  banda 2 do DWM (`CreateWindowInBand`) para ficar acima de fullscreen real. O
  launcher, seus manifests e o recurso do Core estão fora deste repositório; o
  Core embutido é compactado (LZMS via Windows Compression API, fallback
  XPRESS_HUFF) e extraído em memória para
  `%LOCALAPPDATA%\NotFound\NtfdCrosshair\Ntfd Crosshair Core.exe`.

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

- Constantes de identidade e janelas: `kAppName`, `kAppVersion`, `kRepoUrl` e
  classes `NtfdCrosshair.Main`, `NtfdCrosshair.Splash`, `NtfdCrosshair.Profiles`.
- Dimensões lógicas do painel (`kWinW = 900`, `kWinH = 580`), timers
  (`kTimerWorld = 1` a cada 500 ms, `kTimerMouse = 3` a cada 16 ms,
  `kTimerSplash = 2`) e `kMsgSplashDone = WM_APP + 1`.
- Enums `CrosshairType` (`kTypeDot = 0`, `kTypeCross = 1`, `kTypeImage = 2`) e
  `Page` (`Mira`, `Banner`, `Resetar`, `Sobre`).
- Tema de cores fixo (`namespace Rgb`).
- Estrutura `Settings`: flags de comportamento, dados da mira (tipo, cor, borda,
  contorno, tamanho, largura, altura, opacidade, offsets, caminho da imagem),
  caminho do wallpaper, `dim` (0–90), `blur` (0–24) e `language` (padrão
  `pt-BR`). Padrões da mira: Cruz, `#FFFFFF`, sem contorno, tamanho `2.00`,
  largura `0.57`, altura `0.52`, borda `0`, opacidade `100%`.
- Estrutura `Fonts`: fontes GDI+ por papel (título, navegação, corpo, valores,
  splash, diálogo).
- Globais de estado (`g_settings`, `g_fonts`, `g_page`, `g_fiveMRunning`,
  `g_overlayVisible`, `g_scale`, `g_currentProfile`, imagens carregadas etc.).
- Declarações das funções de configuração, desenho, overlay, janelas,
  `IsFiveMRunning`, `OpenRepository` e `UiText`.

### `app.cpp` — estado, persistência e desenho da mira

Responsabilidades:

- **Configuração**: lê/grava INI via APIs de perfil do Windows
  (`GetPrivateProfileStringW`, `GetPrivateProfileIntW`,
  `WritePrivateProfileStringW`). Cores são salvas como `#RRGGBB` (ou
  `#RRGGBBAA` quando há transparência); o idioma é validado contra a lista
  suportada (`pt-BR`, `en-US`, `es`, `fr`, `pt-PT`, `zh`, `ja`). A leitura
  aplica limites (`dim` 0–90, `blur` 0–24 etc.). `DrawCrosshair` multiplica o
  alpha da própria cor pela opacidade global (`opacity`).
- **Perfis**: lista `profiles\*.ini` com `FindFirstFileW`/`FindNextFileW`, cria
  nomes saneados (remove `<>:"/\|?*` e caracteres de controle, faz trim e limita
  a 40 caracteres), salva/carrega/exclui perfis. `g_currentProfile` guarda o
  perfil ativo; `SaveSettings()` grava também o perfil ativo, então qualquer
  alteração feita na interface é persistida nele automaticamente.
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
- **Traduções**: `UiText(pt)` procura o literal em português na tabela
  `kUiTexts` e retorna o texto no idioma atual (`g_settings.language`);
  português é o idioma padrão e chaves sem tradução caem no próprio texto em
  português. A tabela cobre 7 idiomas: `pt-BR`, `en-US`, `es`, `fr`, `pt-PT`,
  `zh` e `ja`.
- **Repositório**: `OpenRepository()` abre `kRepoUrl` no navegador via
  `ShellExecuteW` (somente por ação do usuário na aba Sobre). Não há verificação
  de atualizações.

### `main.cpp` — bootstrap

Fluxo de `wWinMain`:

1. `SetProcessDpiAwarenessContext(PER_MONITOR_AWARE_V2)` e
   `SetCurrentProcessExplicitAppUserModelID(L"NotFound.NtfdCrosshair")`.
2. Instância única com mutex `Local\NtfdCrosshair.Instance`; se já existir,
   restaura e foca a janela principal existente.
3. `CoInitializeEx(COINIT_APARTMENTTHREADED)` e `GdiplusStartup`.
4. `LoadSettings()`, `CreateFonts()`, `LoadBrandAssets()`, `CreateMainWindow()`.
5. `CreateOverlayWindow()`.
6. Se `introAnimation` estiver ligado, `PlayIntro()` (splash em janela em
   camadas); senão mostra a janela principal e chama `UpdateOverlayNow()`.
7. Loop `GetMessageW`/`TranslateMessage`/`DispatchMessageW` até a janela ser
   fechada.
8. Libera fontes, desliga GDI+ e COM e libera o mutex.

### `main_window.cpp` — painel principal

- Janela `WS_POPUP` com classe `NtfdCrosshair.Main`, tamanho lógico 900×580
  escalado por DPI (`g_scale = GetDpiForWindow / 96`).
- Pintura em `PaintMain`: cria DC de memória + bitmap GDI, desenha um bitmap
  GDI+ 32bpp (fundo com wallpaper/gradiente, sidebar, cabeçalho, página atual com
  scroll, popovers, toast e editor inline) e copia para a tela.
- Cantos arredondados/tema escuro via `DwmSetWindowAttribute` (atributos 20, 33
  e 34) quando a versão do Windows suporta; versão obtida com
  `RtlGetVersion` de `ntdll.dll` apenas para decidir se aplica os atributos.
- **Layout**:
  - **Sidebar** (204 px lógicos): logo + nome, itens **Mira**, **Banner**,
    **Resetar** e **Sobre** com ícones vetoriais desenhados com `GraphicsPath`.
  - **Cabeçalho**: título/subtítulo da página; pílula de idioma com bandeira
    vetorial e menu de 7 idiomas; pílula de perfis (nome do perfil ativo ou
    "Perfis") com menu inline (lista de perfis com botão × para excluir, campo
    "Nome do perfil" e botão "+ Criar perfil"); botões minimizar e fechar.
  - **Conteúdo rolável** com clip em `kPageTop..kMainBottom`; rolagem por roda
    do mouse (54 px por passo) ou arrastando a barra de rolagem à direita.
- **Páginas** (enum `Page`):
  - **Mira**: card superior com toggle "Mira personalizada", tipo (Ponto/Cruz/
    Imagem), campo de cor em hex, toggle de borda, paleta (abre o seletor de
    cor) e prévia ao vivo; seção "Tamanho e posição" com cards **Dimensões**
    (tamanho, largura, altura, borda) e **Aparência e posição** (opacidade,
    horizontal, vertical, cor da borda/paleta); seção **Comportamento** com
    toggles "Ocultar ao mirar/atirar" e "Mostrar somente no FiveM".
  - **Banner**: importar/remover wallpaper do painel, nome da imagem atual e
    sliders de escurecer/blur.
  - **Resetar**: `ResetAllSettings()` restaura a mira e o fundo aos padrões
    (preservando o idioma).
  - **Sobre**: nome, versão (`kAppVersion`), botão/link do repositório. Sem
    seção de atualizações.
- **Popovers**: seletor de cor (para a mira ou para a borda) com roda de
  cores (matiz pelo ângulo, saturação pelo raio, renderizada em bitmap ARGB),
  sliders de matiz, brilho e opacidade (xadrez), campo hex `#RRGGBBAA` e botão
  copiar (grava `CF_UNICODETEXT` via `OpenClipboard`/`SetClipboardData`); menu
  de idiomas; menu de perfis. Posicionados em coordenadas de janela, fecham ao
  clicar fora e ficam acima da página. A borda branca do DWM é removida com
  `DWMWA_BORDER_COLOR = DWMWA_COLOR_NONE`.
- Interação própria: cada controle se registra como *hotspot* retangular
  (`AddHotspot`, respeitando o clip do scroll), com hit-test em coordenadas
  lógicas; hover/pressed; arrastar sliders (limitado a ~120 Hz); botão de valor
  e campo hex abrem um `EDIT` filho temporário para digitar; o campo de nome do
  perfil usa outro `EDIT` filho; `IFileOpenDialog` escolhe imagens com filtro
  `*.png;*.jpg;*.jpeg;*.bmp;*.gif`.
- **Fundo**: wallpaper local em modo *cover* com escurecimento (`dim`) e blur
  aproximado (downscale/upscale em cache por caminho+nível) ou gradiente radial
  padrão quando não há wallpaper; sidebar semitransparente.
- Arrastar a janela pelos 92 px superiores (`WM_NCHITTEST` devolve `HTCAPTION`
  fora de controles).
- **Timers**:
  - `kTimerMouse` (16 ms): chama `RefreshOverlayVisibility()` para atualizar
    visibilidade da mira (M1/M2, FiveM etc.) sem redesenhar o painel inteiro.
  - `kTimerWorld` (500 ms): consulta `IsFiveMRunning()`, atualiza
    `g_fiveMRunning`, chama `RefreshOverlayVisibility()` e limpa toasts
    expirados.
- `WM_CLOSE` salva configurações; `WM_DESTROY` mata timers, fecha editores e
  menu de perfis, destrói o overlay (`DestroyOverlayWindow`) e posta `WM_QUIT`.
- `WM_DPICHANGED` atualiza escala e tamanho da janela e recria os recursos de
  edição (`EDIT`).

### `dialogs.cpp` — splash e perfis

- **Splash**: janela em camadas `NtfdCrosshair.Splash` (`WS_EX_LAYERED |
  WS_EX_TOOLWINDOW | WS_EX_TOPMOST`) desenhada com GDI+ e apresentada com
  `UpdateLayeredWindow`; animação por timer (`kTimerSplash`) até
  `kMsgSplashDone`; ao terminar, mostra a janela principal e atualiza o overlay.
- **Perfis (legado)**: a janela `NtfdCrosshair.Profiles` e seu código continuam
  compilados em `dialogs.cpp`, mas não são abertos pela interface nova — os
  perfis são gerenciados inline no cabeçalho.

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
- **Mudança de resolução/modo (fullscreen exclusivo)**: `UpdateOverlayNow`
  guarda o último `rcMonitor` usado; `RefreshOverlayGeometryIfChanged` (no
  timer de 16 ms, limitado a ~8 checagens/s) compara com o retângulo atual e
  reconstrói/reposiciona a camada quando muda. A janela do overlay e a janela
  principal também tratam `WM_DISPLAYCHANGE`/`WM_DPICHANGED` chamando
  `UpdateOverlayNow()`. Assim a mira continua centralizada no Windows 10
  quando o jogo entra/sai de fullscreen exclusivo ou troca de resolução.
- **Centralização subpixel**: a camada é sempre par (largura/altura arredondadas
  para par) e o `dstPoint` usa `lround` do centro do monitor; evita o desvio de
  0,5 px que deixava a mira levemente deslocada em relação à mira padrão do jogo.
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
  embutido como `RCDATA 101` no launcher (compactado com LZMS/XPRESS_HUFF via
  Windows Compression API, `cabinet.dll`), extraído em memória para
  `%LOCALAPPDATA%\NotFound\NtfdCrosshair\Ntfd Crosshair Core.exe` e executado.
  O launcher gera um executável único (`build\Fullscreen\Ntfd Crosshair.exe`).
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

Aba Sobre ──► OpenRepository() → ShellExecuteW(kRepoUrl) (somente ao clicar)
```

## 3.1. Instalador e distribuição

- O app **não** faz verificação de atualizações nem conexões de rede; a aba
  **Sobre** mostra apenas a versão e o link do repositório.
- **Instalador (fora deste repositório público)**: executável próprio em
  C++/Win32/GDI+ (sem Inno Setup/NSIS), com o launcher UIAccess embutido
  compactado em LZMS (Windows Compression API). Instala por usuário em
  `%LOCALAPPDATA%\Programs\Ntfd Crosshair` apenas o launcher UIAccess como
  `Ntfd Crosshair.exe` (não instala cópia separada sem UIAccess), cria atalho no
  Menu Iniciar e atalho na Área de Trabalho com a opção "Criar atalho na Área de
  Trabalho" marcada por padrão (pode ser desmarcada), copia a si mesmo como
  `uninstall.exe`, grava a entrada de desinstalação em
  `HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\NtfdCrosshair`
  (com `EstimatedSize`) e remove restos de versões antigas (pasta `Fullscreen`,
  `unins000.*`, Core extraído). Verifica Windows 10 1809+ x64 e o Visual C++
  Redistributable 2015-2022 x64 (baixa de
  `https://aka.ms/vs/17/release/vc_redist.x64.exe` via `URLDownloadToFileW` e
  instala elevado com `ShellExecuteExW`/`runas` se faltar). Aceita instalação
  silenciosa (`/S`) e desinstalação silenciosa (`uninstall.exe /uninstall /S`).
- Releases e instaladores ficam no repositório privado
  `GuidedByyGod/Ntfd-Crosshair-Releases`; este repositório público contém apenas
  código e documentação.

## 4. Dados persistidos

### `settings.ini`

Local: `%LOCALAPPDATA%\NotFound\NtfdCrosshair\settings.ini`

| Seção | Chave | Padrão | Faixa / observação |
|---|---|---|---|
| General | `ShowOnlyWithFiveM` | `1` | 0/1 |
| General | `IntroAnimation` | `1` | 0/1 |
| General | `HideWhenAiming` | `0` | 0/1 |
| General | `Language` | `pt-BR` | `pt-BR`, `en-US`, `es`, `fr`, `pt-PT`, `zh`, `ja` |
| Crosshair | `Enabled` | `1` | 0/1 |
| Crosshair | `Type` | `1` (Cruz) | 0=Ponto, 1=Cruz, 2=Imagem |
| Crosshair | `Color` | `#FFFFFF` | `#RRGGBB` ou `#RRGGBBAA` (com alpha) |
| Crosshair | `Outline` | `0` | 0/1 |
| Crosshair | `OutlineColor` | `#000000` | `#RRGGBB` ou `#RRGGBBAA` (com alpha) |
| Crosshair | `Size` | `2.0` | 0–2 |
| Crosshair | `Width` | `0.57` | 0–2 |
| Crosshair | `Height` | `0.52` | 0–2 |
| Crosshair | `Border` | `0` | 0–10 px |
| Crosshair | `Opacity` | `100` | 0–100 % |
| Crosshair | `OffsetX` | `0` | -100–100 |
| Crosshair | `OffsetY` | `0` | -100–100 |
| Crosshair | `ImagePath` | vazio | caminho local escolhido pelo usuário |
| Banner | `Wallpaper` | vazio | caminho local escolhido pelo usuário |
| Banner | `Dim` | `45` | 0–90 % |
| Banner | `Blur` | `6` | 0–24 px (aproximado) |

### Perfis

Local: `%LOCALAPPDATA%\NotFound\NtfdCrosshair\profiles\*.ini`

Os perfis em `profiles\*.ini` usam o mesmo formato de `WriteSettingsTo`/
`ReadSettingsFrom`; o nome do arquivo é o nome do perfil saneado + `.ini`.
Enquanto um perfil está ativo, `SaveSettings()` regrava o `settings.ini` e
também o arquivo do perfil ativo.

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
- `OpenClipboard`/`EmptyClipboard`/`SetClipboardData(CF_UNICODETEXT)` somente no
  botão copiar do seletor de cor (copia o hex `#RRGGBBAA`).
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

- Nenhuma API de rede (sem WinHTTP/BCrypt e sem verificação de atualizações).
  `ShellExecuteW` é usado apenas em `OpenRepository()` para abrir
  `https://github.com/GuidedByyGod/Ntfd-Crosshair` no navegador quando o usuário
  clica em **Abrir repositório**.
- Nenhuma API de Registro no app (o instalador registra a desinstalação).
- Sem telemetria, analytics ou envio de dados de uso.

## 6. O que foi omitido

| Omitido | Motivo |
|---|---|
| `src/overlay.cpp` | Implementação do overlay (parte central do app); sem ela os símbolos `CreateOverlayWindow`, `DestroyOverlayWindow`, `UpdateOverlayNow`, `RefreshOverlayVisibility` ficam indefinidos e o build não linka. |
| `src/uiaccess_launcher.cpp` + manifests/rc do modo Fullscreen | Launcher elevado e artefatos do modo UIAccess não fazem parte da versão pública de leitura. |
| `build.bat` | Script de build com compilador, bibliotecas e etapas de geração do executável. |
| `NtfdCrosshair.rc`, `src/*.manifest`, `src/uiaccess.rc` | Recursos e manifestos de build. |
| `installer/` (instalador próprio em C++), `dist/` | Gerador do instalador e instaladores gerados; não fazem parte deste repositório público. |
| Releases e instaladores | Ficam em repositório privado separado; não são versionados neste repositório público. |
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
- **Modo instalado vs build normal**: o instalador usa o launcher
  UIAccess/Fullscreen (banda 2 do DWM; não incluído neste repositório), que
  cobre fullscreen exclusivo. O build normal (`asInvoker`) fica acima de janelas
  borderless/janela, mas não de fullscreen exclusivo.
- **Sem persistência de imagens**: o INI guarda apenas o caminho local; os
  arquivos originais ficam onde o usuário escolheu.
- **Sem rede nem telemetria**. O app não abre conexões; o único uso externo é o
  `ShellExecuteW` que abre o link do repositório quando o usuário clica no botão
  na aba **Sobre**. Não há auto-update.
- **Não compilável por design**: a ausência de `overlay.cpp` e dos arquivos de
  build/recursos é intencional.

## 8. Licença

Veja [../LICENSE.md](../LICENSE.md). O código é disponibilizado como
**source-available** para leitura e estudo; compilar, redistribuir ou vender não
é permitido sem autorização. A marca NotFound/NTFD e seus assets não estão
incluídos nem licenciados por este repositório.
