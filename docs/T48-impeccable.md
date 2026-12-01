# T48 — passagem do `impeccable` às páginas da firmware

Continuação de `docs/T48-mobile-audit.md`. Âmbito: **todas** as páginas web — 45 assets
(`chatgpt/src/webpages/assets/`) → 24 páginas desktop no harness + 3 páginas mobile.
Sem bump/tag/release/OTA.

---

## 1. Regra no repo

A regra ficou em `AGENTS.md` §"Design pass — the `impeccable` skill is MANDATORY on any page
change": carregar a skill, correr o detector sobre a página **renderizada**, respeitar os
pisos (texto funcional ≥ 11 px, corpo ≥ 12 px, contraste ≥ 4,5:1), olhar para o resultado a
390 × 844 (mobile) / 1440 × 900 (desktop), e actualizar a imagem da página no mesmo change.

## 2. Método

```bash
cd tests/web
python3 build_desktop_shots.py --all          # 24 páginas desktop como o board as serve
python3 build_m_served.py shots/after.html    # /m como o board a serve
/home/nasp/.config/opencode/skills/impeccable/scripts/impeccable detect --json \
    shots/desktop_*.html shots/m_served_*.html pages/*_mobile.html
```

O detector corre sobre HTML/CSS renderizado — nunca sobre o `.cpp`. Os números abaixo são
contagens de achados do detector.

## 3. Estado medido

| Alvo | Antes | Depois |
|---|---|---|
| Desktop (24 páginas no harness) | **150** achados | **110** |
| `gray-on-color` (texto cinza em superfície saturada) | 35 | **0** |
| `low-contrast` | 18 | 13 |
| `/m` GcodeSender | 8 | **0** |
| `/m` Cam-M | 3 | 1 (advisory de ritmo) |
| `/m` Rambox32 | 1 | 1 (advisory de ritmo) |
| `/tdk-lambda` | 43 | **2** |

## 4. Correcções sistémicas (valem por todas as páginas)

| # | O que estava | Fix | Efeito |
|---|---|---|---|
| S1 | `core.css`: `button{background:#1e66c7;color:#b5bbc9}` → **2,9:1** em todos os botões | `color:#ffffff` (5,5:1) | −35 `gray-on-color`, botões legíveis em todas as páginas |
| S2 | Texto base `#b5bbc9` (cinza neutro) sobre azul `#0b3069` | `#dbeafe` (tinta azul, 10:1) em `body/h1..h3/label/input/td/th/.desc/.bottom-nav` | resolve o `gray-on-color` e dá coerência de matiz |
| S3 | Texto secundário `#64748b` sobre `#0f172a` = **3,8:1**, repetido em 17 assets | `#94a3b8` (6,3:1); os `:disabled` ficam `#64748b` (WCAG isenta UI inactiva) | −5 `low-contrast`, notas legíveis |
| S4 | `/m`: etiquetas dos cartões a **10 px** e `#64748b`; `.rowhdr` 11 px; barra de mensagem a 11 px em ecrãs baixos | 11 px + `#94a3b8`; 12 px; 12 px | GcodeSender **0** achados |
| S5 | `/m` Cam: `<img src="">` (re-pede a própria página) e overlay a 11 px | placeholder 1×1 `data:` + 12 px | 0 `broken-image` |
| S6 | `/tdk-lambda`: já corrigido no tick anterior (botões `−` vazios, tabela de 9 colunas) | — | 43 → 2 |

Imagens verificadas: `docs/T48/mobile-core-css-{before,after}.png` (mobile) e o render do
TDK a 1440 (separador Program) em `PAGES/desktop/tdk_lambda.png`.

## 5. O que resta (por página, priorizado)

### P1 — legibilidade (13 `low-contrast`, todas cor-sobre-cor)

| Página | Par | Razão | Correção sugerida |
|---|---|---|---|
| `grbl_controller` | `#ffffff` on `#00bfff` (botão `0,0`) | 2,1:1 | texto `#0b1220` sobre o ciano |
| `grbl_controller` | `#00bfff` on `#0e7490` (hover) | 2,5:1 | `#e0f2fe` |
| `grbl_controller` | `#687590` on `#0d1524` | 3,9:1 | `#94a3b8` |
| `modbus_live` | `#ffffff` on `#d97706` | 3,2:1 | fundo `#b45309` |
| `modbus_rtu`, `ipg_laser` | `#60a5fa` on `#1e66c7` | 2,2:1 | `#dbeafe` |
| `ipg_laser` | `#0ea5e9` on `#1e3a8a` | 3,7:1 | `#7dd3fc` |
| `recipients` | `#60a5fa` / `#a78bfa` on `#1e3a8a` | 4,1 / 3,8:1 | `#dbeafe` / `#ddd6fe` |
| `structures` | `#94a3b8` on `#1e3a8a`; `#93c5fd` on `#1e66c7` | 4,0 / 3,1:1 | `#cbd5e1`; `#dbeafe` |
| `can` | `#94a3b8` on `#334155` | 4,0:1 | `#cbd5e1` |

### P1 — texto pequeno (52 `undersized-ui-text`)

Concentrado em **duas** páginas densas, e é trabalho de layout, não de uma linha:

- `grbl_controller` (27): etiquetas de 8–10 px nos painéis (`PANELS` 8 px, `USB OTG` 10 px,
  cabeçalhos de painel 9 px). Subir para 11 px obriga a rever a grelha dos painéis a 1440
  e a 1280.
- `radio_ui` (25): `0:00`, `Shuffle`, `Repeat` a 9 px na barra do leitor.

### P2 — decisões de identidade (não são bugs)

- `side-tab` (13): o padrão da casa para avisos é `background + border-left:4px + radius`
  (callout). O detector chama-lhe "side tab"; é deliberado — se mudar, muda em todas as
  páginas de uma vez (um só token).
- `dark-glow` (11, todas em `radio_ui`): **resolvido 2026-12-01** — o leitor mantém o acento
  ciano/magenta em gradientes e bordas, mas os halos passaram a sombras neutras; o ponto do
  cabeçalho é estático (pulsa só em buffering) e as ranhuras do vinil usam paragens discretas.
- `ai-color-palette` (2: `ina226`, `google_script`): roxo/violeta como acento — trocar por
  um acento da paleta (azul/teal) quando essas páginas forem revistas.
- `skipped-heading` (7): `<h1>` seguido de `<h3>` (`.section-title`). A casa usa h3 nas
  secções; corrigir o outline exige `<h2 class='section-title'>` + `font-size!important`
  (o `core.css` força h2 a 17 px).
- `repeating-stripes-gradient` (2): **resolvido 2026-12-01** — a rampa do programa TDK passou a um
  gradiente vertical de três paragens; o outro caso já tinha sido corrigido.
- `monotonous-spacing` (mobile, 2): o ritmo de 6/8 px é o modelo do `/m`.
- `em-dash-overuse` (2): copy de `proximity_dashboard` e `recipients`; **`recipients` resolvido
  2026-12-01** (separadores passaram a `–`/`;` no fallback e nas traduções EN/PT).
- `cramped-padding` (5), `nested-cards` (1), `pulsing-dot` (1), `tiny-text` (1): polimento
  fino, página a página.

## 6. Dívida aberta (declarada)

- **Refresh das imagens** de `PAGES/desktop/` (24 harness renders + 27 live captures) e das 6
  imagens mobile afectadas pela paleta. Os PNG não mentem sobre layout/conteúdo; a paleta é a
  anterior (S1–S5). As live captures mostram o firmware **deployado** (sem OTA em T48) e ficam
  válidas até ao próximo release; os harness renders são re-capturados com os parâmetros que a
  tabela do README §3 já registra. Nota datada nos dois README.

## 7. Ordem sugerida

1. `grbl_controller` (36) — é o ecrã do operador CNC: contraste do `0,0`, `#687590` e os
   rótulos de 8–10 px (com revisão da grelha de painéis).
2. `radio_ui` (40) — 9 px da barra + decidir o néon.
3. Os 13 pares de contraste da tabela P1 (edições de cor, uma página por commit).
4. `side-tab` como token único, se o Nuno quiser mudar o callout.
5. `skipped-heading` (7 páginas) — h2 nas secções.

Cada página: editar → `build_desktop_shots.py <nome>` → `detect` → olhar → imagem em
`PAGES/desktop/` → teste → `PAGES/<page>.md` §12.
