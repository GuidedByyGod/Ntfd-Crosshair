# Ntfd Crosshair

Overlay de mira fixa para Windows, pensado para FiveM/GTA V em modo **janela ou
borderless**. Aplicativo nativo em **C++20 + Win32 + GDI+** — sem injeção de DLL,
sem hook, sem leitura de memória de outros processos e sem conexões de rede.

> **Repositório de arquitetura — source-available, não compilável por design.**
> Este repositório público existe para documentar a arquitetura do app, o que
> ele faz e quais APIs do Windows utiliza. Os arquivos necessários para gerar o
> executável foram omitidos de propósito — veja
> [Por que este repositório não compila](#por-que-este-repositório-não-compila).
> O uso do código é regido por [LICENSE.md](LICENSE.md): permitido ler e
> estudar; **não** é permitido compilar, redistribuir ou vender sem autorização.
> Documentação técnica detalhada: [docs/ARQUITETURA.md](docs/ARQUITETURA.md).
>
> **Instaladores e releases ficam em repositório privado separado.** Este
> repositório público contém apenas código/documentação.

## O que faz

- Mira personalizada desenhada no centro do monitor do jogo:
  **Ponto**, **Cruz** ou **Imagem** (PNG/JPG/BMP/GIF com transparência).
- Seletor de cor da mira e da cor da borda (roda de matiz/saturação, sliders de
  brilho e opacidade, campo hex `#RRGGBBAA` e botão copiar), tamanho, largura,
  altura, borda, opacidade e deslocamento horizontal/vertical.
- Overlay *click-through*, sempre no topo, sem roubar foco e sem aparecer no
  Alt+Tab.
- Opção de ocultar a mira enquanto **M1 ou M2** estiver pressionado (como a mira
  fixa do FiveM), com atraso curto de retorno para não cobrir a transição da
  mira do jogo.
- Mostra a mira somente quando o FiveM está aberto (padrão; configurável na
  seção **Comportamento**).
- Painel próprio sem moldura (900×580 lógicos), desenhado com GDI+: sidebar com
  **Mira**, **Banner**, **Resetar** e **Sobre**, cabeçalho com seletor de idioma
  e menu de perfis inline, prévia ao vivo e rolagem.
- **7 idiomas**: português (BR), English (US), Español, Français, português (PT),
  中文 (简体) e 日本語, com persistência no INI.
- **Banner**: importa uma imagem local para o fundo do painel, com sliders de
  **escurecer** (0–90%) e **blur** (0–24 px, aproximado).
- **Perfis**: criar, carregar e excluir perfis inline no cabeçalho (até 8); as
  alterações são salvas automaticamente no perfil ativo.
- Animação de abertura (splash) opcional.
- Tema preto e branco, DPI **Per-Monitor V2**, layout escalável.
- **Sobre**: versão atual (`1.2.1`) e link para este repositório. **Sem
  auto-update** nem verificador de atualizações.
- **Launcher UIAccess/Fullscreen** (arquivo único, não incluído neste
  repositório): é o app distribuído pelo instalador. Roda elevado, inicia o
  Core com token UIAccess e sobrepõe fullscreen real via banda 2 do DWM. O
  atalho do Menu Iniciar e o atalho da Área de Trabalho (marcado por padrão no
  instalador) apontam direto para ele; não há cópia separada sem UIAccess
  instalada.
- O app original é distribuído com instalador próprio em C++/Win32/GDI+
  (fora deste repositório): pasta própria em
  `%LOCALAPPDATA%\Programs\Ntfd Crosshair`, atalhos no Menu Iniciar e na Área de
  Trabalho (marcado por padrão), desinstalador e verificação/instalação do
  Visual C++ Redistributable x64 quando necessário. Também aceita instalação
  silenciosa (`/S`) e desinstalação silenciosa (`uninstall.exe /uninstall /S`).

## O que **não** faz

- Não injeta DLL, não cria thread remota, não hooka funções do jogo/swapchain,
  não lê nem escreve memória de outros processos.
- Não captura tela, não lê teclado globalmente e não envia input sintético
  (`SendInput`). A única leitura global é o estado dos botões M1/M2
  (`GetAsyncKeyState`), usada apenas para a opção "ocultar ao mirar/atirar".
- Não se conecta à internet: não há verificação de atualizações, telemetria nem
  coleta de dados. O único uso externo é `ShellExecuteW` para abrir o
  repositório no navegador quando o usuário clica em **Abrir repositório**.
- Não escreve no Registro do Windows; a configuração fica em arquivos INI.
- Não é cheat: é uma janela em camadas desenhada sobre o desktop. Não move a
  mira, não trava em alvo e não interage com o jogo.
- O build normal (`asInvoker`) cobre janela/borderless, mas não fullscreen
  exclusivo. O app distribuído pelo instalador usa o launcher
  Fullscreen/UIAccess (omitido neste repositório), que sobrepõe fullscreen real
  via banda 2 do DWM.

## Arquitetura em uma olhada

```
                         ┌──────────────────────────────────┐
                         │ main.cpp — wWinMain              │
                         │ DPI v2, instância única, COM,    │
                         │ GDI+, settings, fontes, janela   │
                         └────────────────┬─────────────────┘
                                          │
             ┌────────────────────────────┼────────────────────────────┐
             ▼                            ▼                            ▼
  ┌──────────────────────┐     ┌────────────────────────┐    ┌───────────────────┐
  │ app.h / app.cpp      │◄───►│ main_window.cpp        │    │ dialogs.cpp       │
  │ Settings, INI,       │     │ painel custom-drawn,   │    │ splash animado    │
  │ perfis, GDI+, mira,  │     │ sidebar, idiomas,      │    └───────────────────┘
  │ caminhos, UiText,    │     │ perfis inline, páginas,│
  │ FiveM                │     │ popovers, scroll       │
  └──────────┬───────────┘     └───────────┬────────────┘
             │                             │ ApplySettings / UpdateOverlayNow
             ▼                             ▼
  ┌──────────────────────────────────────────────────────────┐
  │ overlay.cpp (OMITIDO neste repositório)                  │
  │ janela em camadas click-through/topmost, bitmap GDI+ 32bpp│
  │ -> alpha pré-multiplicado -> UpdateLayeredWindow          │
  │ regras de visibilidade (FiveM, M1/M2, enabled, imagem)   │
  └──────────────────────────┬───────────────────────────────┘
                             │ (opcional, somente no modo fullscreen)
                             ▼
  ┌──────────────────────────────────────────────────────────┐
  │ uiaccess_launcher.cpp (OMITIDO neste repositório)        │
  │ launcher elevado -> token UIAccess -> extrai o Core      │
  │ embutido -> inicia -> CreateWindowInBand (banda 2 DWM)   │
  └──────────────────────────────────────────────────────────┘
```

### Módulos

| Arquivo | Responsabilidade | Neste repositório |
|---|---|---|
| `src/main.cpp` | Entrada `wWinMain`, DPI Per-Monitor V2, instância única, inicialização de COM/GDI+, carregamento inicial e loop de mensagens. | Sim |
| `src/app.h` | Tipos compartilhados (`Settings`, `Fonts`, enums), constantes de tema, globais e declarações das funções. | Sim |
| `src/app.cpp` | Leitura/gravação de INI e perfis, caminhos em `%LOCALAPPDATA%`, fontes, utilitários GDI+, `DrawCrosshair`, carregamento do logo embutido, `IsFiveMRunning`, `ApplySettings`, tabela de traduções `UiText` e `OpenRepository`. | Sim |
| `src/main_window.cpp` | Janela principal sem moldura (900×580 lógicos), pintura com GDI+, sidebar, cabeçalho com idioma/perfis, páginas Mira/Banner/Resetar/Sobre, popovers, sliders, seletor de cor (roda + sliders + hex), edição inline, importação de imagens, rolagem e timers. | Sim |
| `src/dialogs.cpp` | Splash animado em janela em camadas (a janela de perfis legada permanece compilada, mas a interface atual usa o menu inline de perfis). | Sim |
| `src/overlay.cpp` | Implementação real da janela de overlay: criação, bitmap/DIB, composição GDI+, `UpdateLayeredWindow`, posicionamento no monitor e regras de visibilidade. | **Omitido** |
| `src/uiaccess_launcher.cpp` | Launcher elevado do modo Fullscreen/UIAccess, extração do Core embutido e início com token UIAccess. | **Omitido** |
| `build.bat`, `NtfdCrosshair.rc`, manifests, `assets/` | Build, ícone/logo embutidos, manifestos de DPI/execução. | **Omitidos** |

## O que o app toca no Windows

| Área | APIs / mecanismo | Para quê |
|---|---|---|
| Processos | `CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS)`, `Process32FirstW`/`Process32NextW` | Apenas listar nomes de processos e verificar se algum contém `fivem` (timer de 500 ms). Não abre, injeta nem lê memória de outros processos. |
| Entrada | `GetAsyncKeyState(VK_LBUTTON/VK_RBUTTON)`; mensagens `WM_MOUSEMOVE`, `WM_LBUTTONDOWN/UP`, `WM_MOUSELEAVE` da própria janela | Ocultar a mira com M1/M2 pressionados (opcional); interação do painel. Sem hooks globais. |
| Vídeo / desenho | GDI+ (`GdiplusStartup`, `Graphics`, `Bitmap`, `Image`, `Font`, `Pen`, `Brush`, `GraphicsPath`), `UpdateLayeredWindow`, DIB section, `MonitorFromWindow`, `GetMonitorInfoW`, `DwmSetWindowAttribute` | Desenhar a mira e o painel; overlay transparente/click-through; centralizar no monitor correto; tema escuro/cantos arredondados das próprias janelas. |
| Arquivos | `GetPrivateProfileStringW`/`GetPrivateProfileIntW`/`WritePrivateProfileStringW`; `SHGetKnownFolderPath(FOLDERID_LocalAppData)`; `FindFirstFileW`/`DeleteFileW`; `Gdiplus::Image` para arquivos escolhidos pelo usuário | Salvar/carregar `settings.ini` e perfis; abrir imagens de mira/banner escolhidas localmente. |
| COM | `CoInitializeEx`, `IFileOpenDialog` (`CLSID_FileOpenDialog`), `CoTaskMemFree` | Diálogo padrão "Escolher imagem" (filtro `*.png;*.jpg;*.jpeg;*.bmp;*.gif`) e pasta LocalAppData. |
| Rede | Nenhuma API de rede | Não há verificação de atualizações nem telemetria. `ShellExecuteW` (shell32) apenas abre `https://github.com/GuidedByyGod/Ntfd-Crosshair` no navegador quando o usuário clica em **Abrir repositório** na aba Sobre. |
| Registro | Nenhum | Configuração usa INI, não Registry. (O instalador registra a desinstalação no Windows.) |
| Injeção / hooks | Nenhum | Sem `LoadLibrary`, `WriteProcessMemory`, `CreateRemoteThread`, `SetWindowsHookEx` ou `SendInput`. |

### Regras de visibilidade da mira

1. `enabled` precisa estar ligado.
2. Se o tipo for **Imagem**, a imagem precisa ter carregado.
3. Se `showOnlyWithFiveM` estiver ligado, algum processo cujo nome contenha
   `fivem` precisa existir.
4. Se `hideWhenAiming` estiver ligado, a mira some enquanto M1 ou M2 estiver
   pressionado e só volta ~200 ms depois de soltar.
5. A mira é posicionada no centro do monitor (`rcMonitor`) + `offsetX/offsetY`,
   em pixels físicos (evita deslocamento com escala/DPI/múltiplos monitores).

## Dados salvos

- Configuração: `%LOCALAPPDATA%\NotFound\NtfdCrosshair\settings.ini`
- Perfis: `%LOCALAPPDATA%\NotFound\NtfdCrosshair\profiles\*.ini`
- Caminhos de imagens (mira/banner) são salvos no INI; os arquivos originais
  não são copiados, modificados nem enviados a lugar nenhum.

Seções do INI:

- `[General]`: `ShowOnlyWithFiveM`, `IntroAnimation`, `HideWhenAiming`,
  `Language` (`pt-BR` padrão; também `en-US`, `es`, `fr`, `pt-PT`, `zh`, `ja`)
- `[Crosshair]`: `Enabled`, `Type` (0=Ponto, 1=Cruz, 2=Imagem), `Color`,
  `Outline`, `OutlineColor`, `Size`, `Width`, `Height`, `Border`, `Opacity`,
  `OffsetX`, `OffsetY`, `ImagePath` — padrões: Cruz, `#FFFFFF`, sem contorno,
  tamanho `2.00`, largura `0.57`, altura `0.52`, borda `0`, opacidade `100%`.
  Cores são salvas como `#RRGGBB`; quando a transparência é diferente de 100%,
  como `#RRGGBBAA`.
- `[Banner]`: `Wallpaper`, `Dim` (0–90, padrão 45), `Blur` (0–24 px, padrão 6)
- O nome do perfil ativo não fica no INI principal; as alterações são gravadas
  automaticamente no arquivo do perfil ativo em `profiles\*.ini`.

## Por que este repositório não compila

A publicação é intencionalmente **parcial e não compilável**:

- `src/overlay.cpp` foi omitido. Ele é quem define
  `CreateOverlayWindow`, `DestroyOverlayWindow`, `UpdateOverlayNow` e
  `RefreshOverlayVisibility`; os `.cpp` publicados chamam essas funções, então o
  linker falha sem ele.
- `src/uiaccess_launcher.cpp` e os arquivos do modo Fullscreen/UIAccess foram
  omitidos.
- `build.bat`, `NtfdCrosshair.rc`, os manifests (`app.manifest`,
  `app-uiaccess.manifest`, `uiaccess.manifest`, `uiaccess.rc`) e os assets
  (`ntfd-logo.png`, `ntfd-app.ico`) não fazem parte do repositório.
- As pastas `build/` e `dist/` são ignoradas e não são versionadas.

O repositório serve para entender a arquitetura, o fluxo de dados, o formato de
configuração e quais APIs do Windows o app usa. Ele não é uma distribuição
compilável nem contém binários.

## Estrutura do repositório

```
.
├── LICENSE.md
├── README.md
├── docs/
│   └── ARQUITETURA.md
└── src/
    ├── app.h
    ├── app.cpp
    ├── main.cpp
    ├── main_window.cpp
    └── dialogs.cpp
```

Os instaladores e as releases ficam em repositório privado separado; não são
versionados neste repositório público.

## Limitações (do app original)

- O app instalado usa o launcher Fullscreen/UIAccess (não incluído neste
  repositório), que inicia o Core elevado e cobre fullscreen exclusivo via banda
  2 do DWM. O build normal (`asInvoker`) do projeto cobre janela/borderless,
  mas não fullscreen exclusivo.
- Se o jogo roda como administrador, rode o app também como administrador para
  ficar acima da janela do jogo e continuar lendo o estado dos botões do mouse.
- O deslocamento é relativo ao centro do monitor do jogo (não há seletor de
  monitor).
- A detecção do FiveM procura processos cujo nome contém `FiveM`
  (case-insensitive).
- Fechar o painel encerra o app e remove o overlay.

## Licença e marca

- Código e documentação: [LICENSE.md](LICENSE.md) — aviso **source-available**;
  leitura/estudo permitidos, compilação/redistribuição/uso comercial proibidos
  sem autorização.
- Os assets, nome e marca **NotFound / NTFD** não estão incluídos neste
  repositório e não são licenciados por ele.
