# Estação meteorológica — WeatherStation

Módulo meteorológico do pack Node32-IR (`ENABLE_WEATHER_STATION` +
`ENABLE_AHT20_BMP280`), sem página própria: o bloco **Clima** vive na página de
Monitoring Charts (`/sensor-charts`, ver `PAGES/sensor_charts.md`).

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
    paginado (`limit` 1..120, JSON < 4 KB); `format=csv` devolve
    `ts,temp_c,humidity_pct,pressure_hpa` com cabeçalho.
- UI (`page_sensor_charts_asset.h`): cartões de temperatura, humidade, pressão,
  tendência (setas ↑/↓/→), ponto de orvalho, índice de calor e validade das
  sondas; selector 24 h/7 d com gráfico Chart.js (T/humidade/pressão); botão
  Exportar CSV; strings em `lang_en_ui.h`/`lang_pt_ui.h` (`weather*`).
- Testes: `tests/native/test_weather_station.cpp` (12 casos) e
  `tests/native/test_weather_routes_contract.cpp` (3 casos); bloco web coberto
  por `tests/web/test_sensor_charts.js`.
