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

## 6. O que falta (próximos ticks)

1. **Auditar Cam-M e Rambox32** com o mesmo método (`build_m_served.py` generalizado para
   os dois assets + matriz botão→acção + teste do 302 de entrada).
2. **Passar o impeccable a todas as páginas** (desktop e mobile): o padrão sistémico já
   está identificado — `core.css` aplica `button`, `h1..h3` e `input` com `!important` a
   *todas* as páginas, e cada página que quer controlos compactos tem de lutar com ele
   (o TDK fazia-o em 4 sítios, sem `!important`, e perdia). O caminho é remover os
   `!important` da folha global e deixar a cascata normal (core primeiro, página depois),
   validando as ~50 páginas desktop com `build_desktop_shots.py --all` + diff de imagem
   antes/depois.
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
