# T48 — auditoria das páginas mobile (`/m`) + correções

Data: 2026-11-30 · Âmbito desta entrada: **inventário** dos packs com página mobile +
**auditoria do primeiro pack** (GcodeSender) + as correções que saíram dela.
Sem bump de versão, sem tag, sem OTA.

---

## 1. Inventário — quem tem página mobile

Três packs servem `GET /m`. Todos usam o mesmo shell e os mesmos blocos partilhados;
só mudam as telas do pack.

| # | Pack | Route | Renderer | Asset (telas) | Docs | Testes (jsdom) | Imagens |
|---|---|---|---|---|---|---|---|
| 1 | **GcodeSender-P4 / -S3** (CNC) | `/m` em `web_routes_monitor.cpp` (guarda `PACK_P4_CNC`/`PACK_S3_CNC`); `/grbl-controller` → 302 | `gcode_mobile_page_renderer.cpp` | `page_gcode_mobile_asset.cpp` (2 179 linhas) — Send · Preview+FRAME · Play · Jog · System | `PAGES/gcode_mobile.md` | `test_gcode_mobile.js` (**54**) + `test_mobile_entry.js` (**8**) | 4 `gcodesender_*.png` |
| 2 | **Cam-M / Cam-P4** | `/m` em `web_routes_camera.cpp`; `/camera` → 302 | `cam_mobile_page_renderer.cpp` | `page_cam_mobile_asset.cpp` (1 145) — Live · Files · Camera · FTP · System | `PAGES/camera_mobile.md` | `test_m_cam.js` (**13**) | 4 `cam_*.png` |
| 3 | **Rambox32** | `/m` em `web_routes_rambox.cpp`; `/rambox` → 302 | `rambox_mobile_page_renderer.cpp` | `page_rambox_mobile_asset.cpp` (653) — Status · Arrivals · Config · System | `PAGES/rambox_mobile.md` | `test_m_rambox.js` (**11**) | 3 `rambox_*.png` |

Partilhado pelos três: `mobile_common_asset.cpp` (419 linhas: CSS + `window.MU`) e
`mobile_system_asset.cpp` (334: `MOBILE_SYSTEM_HTML`/`_JS`, `window.MPSystem`), impressos
por `streamMobileShellStart()` (`renderers/page_render_common.h`). Imagens: 14 em
`PAGES/mobile/` (3 do System partilhado + 11 dos packs). Índice e modelo:
`PAGES/mobile/README.md`; tabela cruzada: `PAGES/WEB_PAGES_REFERENCE.md` (3 linhas `/m`).

**Lacunas do inventário** (para os próximos ticks, não corrigidas aqui):

- O harness de imagens **não estava versionado**: os PNG de `PAGES/mobile/` não tinham
  script que os reproduzisse (o desktop tem `build_desktop_shots.py`). → criado
  `tests/web/build_m_served.py`.
- Só o CNC tem teste do *entry* (`test_mobile_entry.js`, redirect UA + shell). Cam e
  Rambox não têm teste do 302 de entrada.
- Nenhum dos três tinha verificação de que a página servida == página testada (ver §2).

---

## 2. Método (porque é que o bug passou)

Os testes jsdom e as imagens de `PAGES/mobile/` montam a página a partir dos seis blobs
PROGMEM — **sem o shell**. O board serve primeiro
`streamMobileShellStart()`, que imprimia `<link rel='stylesheet' href='/core.css'>`
antes do `<style>` da página. `core.css` é a folha **desktop** e força, com
`!important`, exactamente as propriedades de que a folha mobile depende:

```css
.btn,button,a.btn{ width:100%; max-width:420px; border-radius:9999px !important;
                   padding:8px 24px !important; min-height:40px; display:block;
                   margin:6px auto; font-size:16px }
[class*="btn"]{ border-radius:9999px !important; padding:10px 24px !important;
                min-height:40px !important; overflow:hidden !important }
h1{ font-size:22px !important }  .page,.wrap,body,button,td,th{ font-size:13px !important }
@media (max-width:480px){ .btn,button{ min-height:44px !important; padding:12px 20px !important } }
```

Ferramentas usadas (todas no repo, agora):

1. `tests/web/build_m_served.py` — monta o documento **como o board o envia** (shell +
   `window.PACK_NAME` + os seis blobs + mock de API com dados); `--with-core-css`
   reproduz o shell antigo (o bug).
2. Chromium headless com `Emulation.setDeviceMetricsOverride` a **390 × 844** (iPhone
   12/13/14) → `getComputedStyle` + `getBoundingClientRect` por selector.
3. `tests/web/test_gcode_mobile.js` (jsdom) para o comportamento de cada botão.

---

## 3. Auditoria do pack 1 — GcodeSender

### 3.1 Achados (com números medidos a 390 × 844)

| # | Achado | Antes (servido) | Depois | Estado |
|---|---|---|---|---|
| **F1** | `core.css` transformava **todos** os botões em pílulas e reescrevia o título | `.tab` 180×**44**, `r=9999`; `.row` **44** px + `margin:6px 2px`; `.primary` **13 px**; `h1` **22 px**; `.chip`/`.tab` com `min-height:44!important`; `.mini` 32×**44** | `.tab` 180×**34**, `r=10`; `.row` **43** px, sem margem; `.primary` **16 px**; `h1` **13 px`; `.mini` 32×**32** | **corrigido** |
| **F2** | O `100%` entre as setas de override era um `<button>` **sem handler** (controlo que não faz nada) | `<button id="gmOvVal">` | `<span class="ovval">` (leitura; tooltip `F x% · S y%`) | **corrigido** |
| **F3** | As 5 colunas do strip não tinham **nome acessível** (só uma linha colorida) | sem `aria-label` | `aria-label` por ecrã + `aria-current="step"` | **corrigido** |
| **F4** | Um `frame-bbox` falhado **matava o FRAME** para o resto da sessão (`measureFor` ficava preenchido) | FRAME desactivado até reload | `measureFor=''` no erro → reentrar em Preview volta a medir | **corrigido** |
| **F5** | `defaultMsg()` tinha um `step === STEP_PREVIEW` **duplicado** (ramo morto, `gmStep3Hint` nunca usado); `goNext`/`goPrev`/`updateNavStrip` definidos **duas vezes** | código morto | uma definição de cada | **corrigido** |
| **F6** | Campos a 13 px → **iOS Safari faz zoom** ao focar (parte a coluna `100dvh`) | `.sdfilter` 13 px, `.mdi input` 13 px | `@media (pointer: coarse)` → 16 px | **corrigido** |
| **F7** | Comentário do ficheiro dizia 5 telas com "Frame" separado (o Frame foi fundido em Preview no T45) | comentário errado | lista 1 Send · 2 Preview+FRAME · 3 Play · 4 Jog · 5 System | **corrigido** |
| **F8** | Alvos de toque mais pequenos: strip 28 px, `.mini` 32 px, chips/tabs 32–34 px | — | mantido | **aceite** (WCAG 2.2 AA pede 24 px; subir para 44 px empurra as 5 telas para fora de um viewport de 568 px) |
| **F9** | "USE" num ficheiro SD só volta a medir os limites (a selecção já aconteceu no toque da linha); o doc dizia "confirms the SD file" | — | copy do doc corrigida em `PAGES/gcode_mobile.md` | **documentado** |

Evidência visual (System, 390×844, mesma seed):
`docs/T48/mobile-core-css-before.png` (pílulas, título 22 px) vs
`docs/T48/mobile-core-css-after.png` (o desenho que os PNG de `PAGES/mobile/` já mostravam).

### 3.2 Matriz botão → acção (100 % dos controlos da página)

Legenda: **T** = coberto por `test_gcode_mobile.js`; **S** = `test_mobile_entry.js`.

| Ecrã | Controlo | Acção | Verificação |
|---|---|---|---|
| strip | 5 colunas | `setStep(1..5)` | T (navegação) |
| 1 Send | `SD card` / `Phone` | `setTab` | T |
| 1 | `A↕` (ordenar) | nome ↔ mais recente | T |
| 1 | `↻` (recarregar) | `list-gcode` | T |
| 1 | filtro | filtra por nome (pastas ficam) | T |
| 1 | linha pasta / `↩` pai | `list-gcode?dir=` | T |
| 1 | linha ficheiro | `selectSd` + `frame-bbox` | T |
| 1 | cartão "Choose a file" | abre o picker (`input[type=file]`) | T (`setFile`) |
| 1 | chips `SD card` / `PSRAM 4 MB` | `setDest` | T |
| 1 | **USE / SEND** | medir limites / upload (`upload-gcode-stream`, `psram-upload`) | T |
| 2 Preview | canvas | pinch/drag/duplo-toque (vista) | T (desenho) |
| 2 | `↻` | `read-gcode-text` → pontos | T |
| 2 | **FRAME** | `M5,G90,G21 … M3 S5% … M5` + centro | T |
| 3 Play | `F− F+ S− S+` | `/api/grbl/override` 10…200 % | T |
| 3 | `100%` (leitura) | — (era botão morto) | T (novo) |
| 3 | **PAUSE / RESUME / STOP** | `/pause` `/resume` `/cancel` | T |
| 3 | `UNLOCK` / `RESUME JOB` (alarme) | `$X` / `/resume-alarm` (2 toques) | T |
| 3 | **START** | `/stream?path=` ou `/psram-stream` (com `M5` antes) | T |
| 4 Jog | chips `0.1/1/10/50` | passo do jog | T |
| 4 | `X± Y± Z±` | `$J=G91 …` (Z bloqueado em 2 eixos) | T |
| 4 | `0,0` | `$J=G90 X0 Y0` (2 toques) | T |
| 4 | `HOME/UNLOCK/RESET` | `$H` / `$X` / `Ctrl-X` (2 toques) | T |
| 4 | `ZERO X/Y/Z` | `G92` (2 toques) | T |
| 4 | `HOLD/RESUME/CANCEL` | pause/resume/cancel | T |
| 4 | MDI + `➤` | uma linha manual (limpa o campo) | T |
| 5 System | `Summary/Firmware/Log` | pane | T |
| 5 | `Self-test` | `/api/selftest` | T |
| 5 | `Restart` | `/api/restart` (OK/Cancel; recusa com job a correr) | T |
| 5 | `Choose .bin` + `Upload firmware` | `/api/enable-ota` + `/api/firmware-upload` | T |
| 5 | `Pause/Clear/Bottom` (log) | — | T |
| header | `⚡` (USB) | `/api/grbl/usb-restart` (só visível com o host em baixo) | T |

Nenhum controlo ficou sem acção depois de F2. **54/54** testes do CNC, **8/8** do entry,
**13/13** da câmara, **11/11** do Rambox.

---

## 4. Correções aplicadas (ficheiros)

| Ficheiro | Mudança |
|---|---|
| `chatgpt/src/webpages/renderers/page_render_common.h` | `streamMobileShellStart()` deixa de ligar `/core.css` (comentário com o porquê). As páginas desktop continuam a ligá-lo |
| `chatgpt/src/webpages/assets/mobile_common_asset.cpp` | regra `.ncol.on .nrail` duplicada removida; `@media (pointer: coarse)` → campos a 16 px (sem zoom no iOS); comentário do tap guard corrigido |
| `chatgpt/src/webpages/assets/page_gcode_mobile_asset.cpp` | `gmOvVal` → `<span>`; `measureFor` limpo no erro; `defaultMsg`/`goNext`/`goPrev`/`updateNavStrip` sem duplicados; `aria-label`/`aria-current` no strip; cabeçalho com as 5 telas certas |
| `chatgpt/src/webpages/assets/page_tdk_lambda_asset.cpp` | **desktop, ver §5** |
| `tests/web/test_mobile_entry.js` | +1 teste: o shell mobile não pode voltar a ligar `core.css` (8/8) |
| `tests/web/test_gcode_mobile.js` | +3 testes: FRAME recupera de uma medição falhada; o `100%` é leitura; o strip tem nomes acessíveis (54/54) |
| `tests/web/build_m_served.py` | **novo**: monta a página como o board a serve (e `--with-core-css` para o antes) |
| `PAGES/mobile/README.md`, `PAGES/gcode_mobile.md`, `PAGES/WEB_PAGES_REFERENCE.md` | modelo (sem `core.css`), contagens de testes, tap guard sem gate, achados T48 |
| `PAGES/tdk_lambda.md`, `PAGES/desktop/README.md`, `PAGES/desktop/tdk_lambda.png` | §5 |

---

## 5. Extra pedido no mesmo tick — desktop `/tdk-lambda`, separador **Program**

A página estava mal construída (report do Nuno). Causas, todas confirmadas no render:

1. **5 botões `−` sem o `>` de fecho** — `title='fewer repeats'&minus;</button>`. O parser
   come o `&minus;` como nome de atributo: o botão fica **vazio**. Afectava Repeat, V max,
   I max, P max e Energy.
2. As regras `!important` do `core.css` (pílula 9999 px, `padding:8px 24px`,
   `min-height:40px`, `font-size:13px`) ganhavam aos steppers `.tdk-step button{26×28}` da
   página → botões de 50 px empurrados para cima do campo de valor (medido: `.tdk-step
   button` 50×40, `r=9999`, input a começar 25 px dentro do botão).
3. A tabela do programa tem **9 colunas** e herdava as larguras de 6 colunas de
   `.tdk-tbl` (13/10/17/28/16/16 = **100 %**) → as três últimas ficavam com **0 px**:
   *Threshold*, *For s* e os botões de linha (↑↓⧉✕) desapareciam e o select *Until* saía
   da caixa.

Correcções: fecho de tag nos 5 botões; bloco `.tdk-lambda button{…!important}` (o console
volta a mandar nos seus controlos compactos, o Home é um `<a>` e não é tocado); tabela do
programa com `table-layout:auto` + `width:max-content` (scroll lateral em vez de
sobreposição); botões de linha em grelha 2×2; selectores de passo movidos para a linha
**Arrow step** acima da tabela (deixam de esmagar os cabeçalhos); valores a 12 px.

Verificado a **1440** e **1024** px (`tests/web/build_desktop_shots.py tdk_lambda`):
tabela 888 px dentro de 898 px, sem scroll a 1440; a 1024 rola dentro do wrapper.
Imagem do repo actualizada (`PAGES/desktop/tdk_lambda.png`, 1440 × 1174, separador Program).


---

## 5b. Pack 2 — Cam-M / Cam-P4

Auditado a seguir ao GcodeSender, mesmo método (`tests/web/build_m_cam.py` +
detector + jsdom a 390 × 844). Telas: **Live · Files · Camera · FTP · System**.

### Achado principal (F10) — o ecrã Camera estava só de leitura

O handler delegado dos steppers e dos chips estava ligado a
`document.getElementById('cmOpts')` — **um id que o markup nunca teve** (`el.opts`
ficava `null`, o `if (el.opts)` nunca corria). Consequência, medida no fixture:

| Controlo | Antes | Depois |
|---|---|---|
| `brightness +` (e todos os steppers: contraste, saturação, AE, AEC, AGC, lâmpada, bitrate, motion, visão) | valor ficava `0` | sobe 1 (dentro dos limites) |
| `MIRROR` / `FLIP` / `LAMP` / `AWB` / `AEC` / `AGC` / `LENC` / `MOTION` | ficavam `chip` (sem `.on`) | alternam uma vez por toque |
| chips de modo (Off/Photo/Video/Motion/Lapse) | nenhum `.on` | um só `.on`, o SAVE lê-o |
| SAVE | enviava tudo inalterado | envia o que está no ecrã |

E dois bugs secundários no mesmo sítio: **DASHCAM e LAMP AUTO** tinham um segundo
listener além do delegado → alternavam duas vezes por toque (botão morto); e
**BURST / RESET / MOTION RESET** são acções mas ganhavam `.on` para sempre.

**Correção**: o handler liga a `#gmS3` (o ecrã Camera); o toggle genérico ignora
`data-profile`/`data-mode`/`data-act`; as três acções levam `data-act="1"`; o
listener duplicado de DASHCAM/LAMP AUTO foi removido; as colunas do strip
ganham `aria-label`/`aria-current` (as do GcodeSender também, com nomes legíveis
em vez do número da tela).

**Testes**: `test_m_cam.js` 13 → **18** (steppers, um toque = uma alternância, um
modo só, acções não ficam ligadas, nomes do strip). Detector: 1 achado
(`monotonous-spacing`, ritmo de 6/8 px do modelo — aceite).

### Matriz botão → acção (Cam-M)

| Ecrã | Controlo | Acção | Verificação |
|---|---|---|---|
| strip | 5 colunas | `setStep` | T |
| 1 Live | vista MJPEG | `/cam/stream` (+ auto-restart 2 s) | T |
| 1 | `⛶` | ecrã inteiro (classe `immersive`, sem Fullscreen API) | T |
| 1 | **PHOTO** | `/api/camera/photo` | T |
| 1 | **REC / STOP** | `/api/camera/record/start` · `/stop` | T |
| 2 Files | `A↕` | ordenar nome ↔ mais recente | T |
| 2 | `↻` | `/api/camera/files` | T |
| 2 | linha (nome) / `⬇` | `/cam/playback?f=` (ver / descarregar) | T |
| 2 | `✕` | `/api/camera/delete` (OK/Cancel) | T |
| 3 Camera | sub-tabs Image/Rec/Motion/Vision | `camTab` | T |
| 3 | DAY/NIGHT/FAST/MAX | `/api/camera/profile` | T |
| 3 | steppers `−`/`+` (13 campos) | valor no ecrã, lido pelo SAVE | T (novo) |
| 3 | MIRROR/FLIP/LAMP/AWB/AEC/AGC/LENC/MOTION | chips de estado | T (novo) |
| 3 | modos Off/Photo/Video/Motion/Lapse | `setMode` | T (novo) |
| 3 | DASHCAM (+ minutos) | estado + select | T (novo) |
| 3 | BURST / RESET / MOTION RESET | POST, sem estado | T (novo) |
| 3 | **SAVE** | `/api/camera/config` | T |
| 4 FTP | `↻` / SEND NOW / TEST | `/api/ftp-status` · `/api/ftp/send` · `/api/ftp/test` | T |
| 5 System | tabs, Self-test, Restart, OTA, log | bloco partilhado | T |


---

## 5c. T48-5 — Harmonica Box `/radio-ui` (página desktop, auditoria 100% botões)

Item do backlog: T48-5. Método igual: harness (`build_desktop_shots.py radio_ui`),
detector, e um varrimento no Chromium + jsdom de **todos** os `<button>`.

### Resultado do varrimento

| Verificação | Medição | Estado |
|---|---|---|
| Botões no documento | **127** (105 no fixture jsdom) | — |
| Botões sem handler (nem `onclick` próprio, nem na linha que os contém) | **0** | ok |
| Alvos `$('id')` referidos pelo código que não existem no DOM | **0** de 78 ids | ok |
| Suíte de comportamento | `test_radio.js` **349 → 351** (novos: "every button carries a handler", "every $() target exists") | verde |

Não apareceu a classe de bug do Cam-M (controlo ligado a um id inexistente).

### O que o impeccable mudou

| Achado | Antes | Depois |
|---|---|---|
| 45 etiquetas funcionais a 9–10 px (`.mt`, `.lib-art-cnt`, `.agd-row label`, nav inferior, cabeçalhos de secção) | < 11 px | **11 px**; layout reconferido a 1440×900 e 390×844 (sem overflow) |
| Texto terciário `--tx3` | `#74809F` = **4.45:1** | `#8B96B3` = 5.9:1 |
| Capa `<img id="artImg">` sem `src` | re-pedia a própria página | placeholder 1×1 `data:` |
| `rot-tx2` (aviso de rotação) | 11 px | 12 px |
| Glows néon (10), ponto pulsante, riscas do vinil | — | **mantidos**: são o mundo visual do leitor; declarados em `PAGES/radio_ui.md` §10 |

Detector: 25 → **12**, todos identidade declarada (glow/pulso/riscas).

### Matriz botão → acção (representativa, 127 botões)

| Grupo | Controlo | Acção | Verificação |
|---|---|---|---|
| Transporte | play/pause (`.ab`), anterior/seguinte, stop | `/api/radio/*` | T (349 asserts) |
| Fila | SHUFFLE / REPEAT / SLEEP, `−`/`+` volume, seek | `togSh`/`togRp`/`togSl`, `volUp`/`volDown`/`seek` | T |
| URL | campo `http://…` + PLAY | `playUrl` | T |
| Bibliotecas | LIBRARY / RADIOS / RECENT / MORE (nav) | `sw` + `loadLib`/`loadRecent`/… | T |
| Listas dinâmicas | linhas de estação/favorito/UPnP/pesquisa | `playStation`/`favPlay`/`upnpPlay`/`dsPlay` (onclick gerado) | T + varrimento |
| Playlists | NEW/SAVE/LOAD/DEL, ADD, `−`/`+`, `×` | `agd*`/`savePl`/`loadPl`/`addPlay`/`qUp`/`qDown`/`rmQ` | T |
| Rádio/UPnP | Discover, entrar/voltar, play | `upnpDiscover`/`upnpEnter*`/`upnpNavBack` | T |
| Contexto | menu de contexto (long-press) | `ctxDo` | T |
| Equalizador | cycle | `eqCycle` | T |


---

## 5d. T48-10 — refresh das imagens + auditoria 100% botões de tudo o que foi tocado

Item: T48-10. Âmbito: as 24 páginas desktop do harness (`PAGES/desktop/*.png`) e as 6
imagens mobile afectadas pela passagem de paleta (`PAGES/mobile/`).

### F12 (bug encontrado pela auditoria) — o ecrã System estava morto em browser real

`mobile_system_asset.cpp` (bloco partilhado pelas **três** páginas `/m`) terminava a
função `init()` com:

```js
if (document.readyState === 'loading') document.addEventListener('DOMContentLoaded', init);
else init();
```

Essas duas linhas estavam **dentro** de `init()`, portanto nada chamava `init()`: os
listeners das abas Summary/Firmware/Log, do Self-test, do Restart, do picker e do upload de
OTA e do log (Pause/Clear/Bottom) **nunca eram ligados**. `MPSystem.open()` (chamado pela
página) preenchia os cartões, o que escondia o problema — o ecrã parecia vivo e não reagia
a toques. O teste jsdom passava porque chamava `MPSystem.tab()` directamente.

Corrigido: registo movido para fora de `init()`; o teste passa a **clicar nos botões**
(`test_gcode_mobile.js`, «the firmware tab and the log tab swap the visible pane»), que é o
que teria falhado antes. As três imagens `common_system_*` foram refeitas e mostram agora
as abas certas (antes eram todas a Summary).

### Harness das imagens mobile (lacuna fechada)

Os PNG de `PAGES/mobile/` não tinham script que os reproduzisse. Novos:
`tests/web/build_m_shots.py` (monta cada página como o board a serve, com seed dos
endpoints e `window.PACK_NAME`, e captura a 390 × 844) e `tests/web/m_shot.js` (Chromium
sobre CDP, com hash da tela e um JS opcional para escolher a sub-aba). Rebuild:
`python3 tests/web/build_m_shots.py`.

### Auditoria 100% botões (28 páginas, 652 botões)

Método: instrumentação de `EventTarget.prototype.addEventListener` **antes** dos scripts da
página, mais `onclick` por atributo e por propriedade, e subida por todos os ancestrais
(listeners delegados). Conta como ligado qualquer botão que tenha um handler — não só
`click` (o jog de diagonais do CNC usa *hold*).

| Resultado | Valor |
|---|---|
| Páginas verificadas | **28** (24 desktop + 3 packs mobile + cam re-medida: 82 botões) |
| Botões no total | **652** |
| Botões sem qualquer handler | **7** |
| Alvos `$('id')` referidos pelo código e inexistentes no DOM | **0** |

Os 7 sem handler são dívida **já conhecida**, confirmada pela auditoria:

| Página | Botões | Causa | Estado |
|---|---|---|---|
| `/falas` | `bFalasRef`, `bPeersLoad`, `bPeersSave`, `bPeersTest` | `$` nunca é definido na página (T7-38) | backlog T7-38 |
| `/modbus-rtu` | `mb_add_dev`, `mb_save` | erro de sintaxe no script (aspas) + `initModbusRtuPage()` nunca chamada | **corrigido**: T48-13 |
| `/structures` | `btn` | o `.aw-tab-bar` nunca é injectado (STR-6), o botão nasce sem acção | backlog STR-6 |

### Imagens

- **24 PNG desktop** refeitos com `build_desktop_shots.py <page>` + `desktop_smoke_shot.js`
  (`api_reference` com `--expand`), a 1440 px de largura e altura total da página.
- **6 PNG mobile** refeitos com o harness novo: `gcodesender_send`, `common_system_summary`,
  `common_system_firmware`, `common_system_log`, `cam_files`, `rambox_status`.
- Notas datadas de "refresh pendente" removidas de `PAGES/desktop/README.md` e
  `PAGES/mobile/README.md`.


---

## 5e. T48-16 — Rambox32 (pack 3): /m + /rambox

Último dos três packs `mobile`. Mesmo método: `build_m_rambox.py` + detector +
matriz botão→acção + teste do 302 de entrada.

### Números

| Alvo | Resultado |
|---|---|
| Detector em `/m` | 1 achado (`monotonous-spacing`, o ritmo 6/8 px do modelo) — aceite |
| Detector em `/rambox` (desktop) | **0** |
| Botões em `/m` | **32**, 0 sem handler, 0 alvos `$()` em falta |
| Botões em `/rambox` | **17**, 0 sem handler |
| `test_m_rambox.js` | 11 → **15** (controlos **clicados**, não chamados por `__test__`) |
| `test_rambox.js` (desktop) | **43/43** |

### Achado (F14) — o strip não tinha nome acessível

As quatro colunas do strip em `/m` só tinham a linha colorida: sem
`aria-label`, um leitor de ecrã anunciava "button" quatro vezes. As páginas
GcodeSender e Cam já tinham sido corrigidas (T48-8/T48-11); a do Rambox ficou
para trás. **Corrigido** no `setStep()` (nome por ecrã + `aria-current`), com
asserção no teste.

### Gaps de teste fechados

O suite antigo chamava `__test__.rbAction/rbSave/rbEmail/rbTab` directamente —
a mesma cegueira que escondeu o ecrã Camera morto (T48-11) e o System sem
init (T48-10). Agora:

- **POLL NOW / SYNC / SAVE / reload / ✉** são clicados nos botões expedidos;
- novo teste dos chips e selects de Config: UNIKON + polling OFF + manual +
  RS232 OFF + interval/baud/parity/data/stop → verifica o corpo dos POSTs
  (`enabled=0`, `interval=30`, `manual=1`, `section=rs232`, `baudrate=19200`,
  `rs232_enabled=0`, e o outro relógio desactivado);
- novo teste do **302 de entrada**: `GET /rambox` lê o User-Agent, chama o
  classificador partilhado, redireccionia para `/m` **depois** do escape
  `?desk=1` e serve a página mobile em `/m` (`streamRamboxMobilePageToPrint`)
  e a desktop em `/rambox` (`PAGE_RAMBOX`).

### Matriz botão → acção (Rambox32)

| Ecrã | Controlo | Acção | Verificação |
|---|---|---|---|
| strip | 4 colunas | `setStep` | T |
| 1 Status | **SYNC CLOCK** | `POST /api/<clock>-sync-calendar` | T (clique) |
| 1 | **POLL NOW** (primary) | `POST /api/<clock>-poll` | T (clique) |
| 2 Arrivals | sub-tabs Arrivals/Pombal/Races | `GET /api/<clock>-arrivals|-pombal|-contests` | T |
| 2 | `↻` | recarrega o separador actual | T (clique, novo) |
| 2 | `✉` | `POST /api/<clock>-email-pombal` | T (clique) |
| 2 | `✕` | `POST /api/<clock>-reset` (OK/Cancel) | T |
| 3 Config | chips BRICON / UNIKON | escolhe o relógio que o SAVE activa | T (novo) |
| 3 | ON / OFF (polling) | `enabled=1/0` no POST do relógio | T (novo) |
| 3 | `Every` (intervalo) | `interval=<s>` | T (novo) |
| 3 | CLOCK / MANUAL | com MANUAL o SAVE também escreve `section=rs232` | T |
| 3 | ON / OFF (RS232) | `rs232_enabled=1/0` | T (novo) |
| 3 | Baud / Parity / Data / Stop | corpo de `section=rs232` | T (novo) |
| 3 | **SAVE** (primary) | os POSTs acima | T (clique) |
| 4 System | tabs, Self-test, Restart, OTA, log | bloco partilhado (T48-10) | T |
| nav | ← → + swipe | `goPrev`/`goNext` | T |
| entrada | `GET /rambox` (telefone) | 302 `/m`; `?desk=1` mantém a desktop | T (estático, novo) |

---

## 6. O que falta (próximos ticks)

1. ~~Auditar o Rambox32 (pack 3)~~ — feito em §5e: os **três** packs mobile estão
   auditados (GcodeSender §3, Cam-M §5b, Rambox32 §5e).
2. **Passar o impeccable a todas as páginas** — começou neste tick: ver
   `docs/T48-impeccable.md` (regra em `AGENTS.md`, camada sistémica feita: 150 → 110 achados
   no desktop, `/m` a 0, TDK 43 → 2, e a lista priorizada do que falta).
3. Alvos de toque < 44 px nas 3 páginas mobile (F8) — decisão de produto, não bug.

---

## 7. Verificação

```bash
cd tests/web
python3 build_m_gcode.py && ~/.local/bin/node test_gcode_mobile.js   # 54/54
~/.local/bin/node test_mobile_entry.js                               # 8/8
~/.local/bin/node test_m_cam.js                                      # 13/13
~/.local/bin/node test_m_rambox.js                                   # 11/11
python3 build_m_served.py --with-core-css shots/before.html           # o bug
python3 build_m_served.py shots/after.html                            # o servido agora
python3 build_desktop_shots.py tdk_lambda                             # desktop Program
```
