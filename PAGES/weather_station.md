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
    `aht20_ok`/`bmp280_ok`, `valid`, `trends{temperature,pressure,valid}`.
    Tendências comparam a amostra mais recente com a mais antiga do anel de
    histórico (limiares 0,5 °C / 0,5 hPa).
  - `GET /api/weather/history?range=24h|7d&offset=&limit=&format=csv` —
    paginado (`limit` 1..40 JSON / 1..120 CSV, resposta < 4 KB; histórico faz merge dos ficheiros `.chart` persistidos (SD ou LittleFS mirror) com a cauda do anel PSRAM); `format=csv` devolve
    `ts,temp_c,humidity_pct,pressure_hpa` com cabeçalho.
- Tendências: cartões `ΔT 30 min` e `ΔT 1 h` calculados sobre o anel de histórico quando há amostras suficientes; sem amostras mostram `--`.
- UI inclui estatísticas min/max/média do período carregado.
- UI (`page_weather_asset.h`, renderer `weather_page_renderer.cpp`, rota `/weather`):
  cartões de temperatura, humidade, pressão, tendência (setas ↑/↓/→), ponto de
  orvalho, índice de calor e validade das sondas; selector 24 h/7 d com gráfico
  Chart.js (T/humidade/pressão); botão Exportar CSV; strings em
  `lang_en_ui.h`/`lang_pt_ui.h` (`weather*`). Valores inválidos/sem leitura
  mostram `--`/`Invalid sensor` (só usa `lastReading` com `r.valid` e sondas
  disponíveis).
- Âmbito: **sem fonte exterior** — a estação usa apenas a temperatura/humidade/pressão do sensor da build (AHT20/BMP280); não há comparação interior/exterior nem tendência exterior.
- Testes: `tests/native/test_weather_station.cpp` (12 casos) e
  `tests/native/test_weather_routes_contract.cpp` (4 casos); página web coberta
  por `tests/web/test_weather.js` + fixture `tests/web/pages/weather.html`.
