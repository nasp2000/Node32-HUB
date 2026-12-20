# Estação meteorológica — WeatherStation

Módulo meteorológico do pack Node32-IR (`ENABLE_WEATHER_STATION`,
`ENABLE_PAGE_WEATHER` + `ENABLE_AHT20_BMP280`) com página própria em `/weather`
(link **Weather Station** na Home). A página `/sensor-charts` não é alterada.

- Núcleo puro: `chatgpt/src/weather_station.h/.cpp` (C++ puro, host-testável)
  - `Reading` (`tempCx10`, `humPctx10`, `pressHpaX10`, `valid`, `ts`) e
    validação/clamp (temp -40..85 °C, humidade 0..100 %, pressão 300..1100 hPa).
  - `dewPointCx10` (Magnus), `heatIndexCx10` (NOAA; devolve a temperatura abaixo
    de 27 °C), `trendFromDelta`/`trendLabel` (`rising`/`falling`/`steady` com
    limiar), `computeStats` (min/máx/média; ignora inválidas; vazio = inválido).
- API (`webpages/handlers_unified/weather_handler.*`, rotas em
  `webpages/routes/web_routes_weather.*`, registadas em `webpage_impl.h` só com
  `ENABLE_WEATHER_STATION==1`):
  - `GET /api/weather/now` — JSON < 4 KB: `temp_c`, `humidity_pct`,
    `pressure_hpa`, `temp_bmp280_c`, `dew_point_c`, `heat_index_c`,
    `aht20_ok`/`bmp280_ok`, `valid`, `trends{temperature,pressure,temp_30m,temp_1h,temp_30m_c,temp_1h_c,valid}`,
    `time{valid,epoch,local}` (hora NTP do dispositivo).
  - `GET /api/weather/history?range=24h|7d&offset=&limit=` — paginado
    (`limit` 1..40, resposta JSON < 4 KB; sem CSV; merge dos ficheiros `.chart`
    persistidos em SD ou LittleFS mirror com a cauda do anel PSRAM).
  - `GET /api/weather/outdoor` — previsão exterior (cache 10 min): localização
    por IP do Wi-Fi (`ip-api.com`) e previsão `api.open-meteo.com` (atual + 6
    dias); aceita `?lat=&lon=` (coordenadas escolhidas na página) para saltar
    a geolocalização IP/cache; sem Wi-Fi/serviço devolve `{ok:false}`.
  - `POST /api/weather/geocode` (`{q}`, 2..64 chars) — pesquisa de cidade em
    `geocoding-api.open-meteo.com` (até 5 resultados: nome, admin1, país, lat/lon).
- Tendências: cartões `ΔT 30 min` e `ΔT 1 h` calculados sobre o anel de histórico quando há amostras suficientes; sem amostras mostram `--`.
- UI inclui estatísticas min/max/média do período carregado.
- UI (`page_weather_asset.h`, renderer `weather_page_renderer.cpp`, rota `/weather`):
  dashboard local de ecrã inteiro horizontal (3 colunas — tempo exterior, sensores
  interiores e previsão — sem scroll vertical/horizontal, `100dvh`/`100vw`,
  **aberto numa nova página** a partir do botão da Home (`target='_blank'
  rel='noopener'`), sem Home/Save, sem histórico/estatísticas e sem CSV/gráficos
  (Chart.js removido). Campo de pesquisa de cidade no topo (`#wLocForm`) com
  lista de resultados, persistência local (`weather_loc`) e botão **Current
  location** para voltar ao IP Wi-Fi; intervalo 24 h/7 d auto-guardado em
  `localStorage` ao mudar. Fundo animado (`wxAurora`/`wxDrift`, desligado com
  `prefers-reduced-motion`), cartões com relevo 3D (`translateZ`, sombras em
  camadas) e ícones meteorológicos animados por código (`wx-ico ic-*`).
  Relógio/data NTP, previsão exterior (atual + 5 dias) e widget interior com as
  medições da build (temperatura, humidade, pressão, tendências, ΔT 30 min/1 h,
  orvalho, índice de calor, sondas); todos os
  controlos com `title` + `data-i18n-title`, strings EN/PT (`weather*`).
  Valores inválidos/sem leitura mostram `--`/`Invalid sensor`.
- Âmbito: as medições interiores vêm apenas do sensor da build (AHT20/BMP280); a previsão exterior vem da localização IP do Wi-Fi + Open-Meteo (não há sensor exterior nem comparação interior/exterior numérica).
- Testes: `tests/native/test_weather_station.cpp` (12 casos) e
  `tests/native/test_weather_routes_contract.cpp` (5 casos); página web coberta
  por `tests/web/test_weather.js` + fixture `tests/web/pages/weather.html`.
- **Fundo vivo pelo tempo atual:** classes no `.weather-page` (`wx-day`/`wx-night` + `bg-clear|partly|cloud|fog|drizzle|rain|snow|storm` + `is-breezy|is-windy`) aplicadas por `applyWeatherBg()` a partir de `weather_code`, `is_day` e `wind_kmh`; camadas `.wx-bg-*` animadas (sol/raios, lua/estrelas, nuvens à deriva, chuva em duas velocidades, neve, nevoeiro, vento e relâmpago em trovoada) com `prefers-reduced-motion` a desligar.
- **Widgets translúcidos e painel cheio:** cartões `.wx-card`/`.wcard` com vidro transparente (`rgba(...,.38/.48)` + blur 2px) e texto branco com sombra; previsão mostra 6 dias em linhas esticadas, interior em 2 colunas de detalhes, exterior com `feels_c`, `wind_kmh` e máximo/mínimo de hoje (`wOutRange`), preenchendo a altura do ecrã sem scroll.
