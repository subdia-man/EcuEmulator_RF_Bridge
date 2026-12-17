#pragma once
#include <pgmspace.h>

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>ECU AI Diagnostics — RF-Bridge</title>
<style>
  body { font-family: system-ui, -apple-system, sans-serif; background: #0f172a; color: #f8fafc; margin: 0; padding: 16px; }
  .wrap { max-width: 860px; margin: 0 auto; }
  .card { background: #1e293b; border: 1px solid #334155; border-radius: 12px; padding: 16px; margin-bottom: 14px; }
  .verdict-ok { border-color: #22c55e; background: rgba(34, 197, 94, 0.12); }
  .verdict-fault { border-color: #ef4444; background: rgba(239, 68, 68, 0.14); }
  h1 { font-size: 18px; margin: 0 0 12px 0; color: #38bdf8; display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 8px; }
  .verdict-title { font-size: 20px; font-weight: 800; margin-bottom: 6px; }
  .sub { font-size: 13px; color: #94a3b8; }
  .rec-box { background: rgba(15, 23, 42, 0.65); border-left: 3px solid #38bdf8; padding: 10px 12px; border-radius: 6px; margin-top: 10px; font-size: 13.5px; line-height: 1.5; }
  .rec-box ul { margin: 6px 0 0 0; padding-left: 18px; }
  .bar-row { margin: 8px 0; }
  .bar-label { display: flex; justify-content: space-between; font-size: 13px; margin-bottom: 3px; }
  .bar-bg { background: #0f172a; height: 8px; border-radius: 4px; overflow: hidden; }
  .bar-fill { height: 100%; background: #38bdf8; transition: width 0.25s; }
  .bar-fill.top { background: #22c55e; }
  .bar-fill.fault { background: #ef4444; }
  .grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(150px, 1fr)); gap: 10px; }
  .tile { background: #0f172a; border: 1px solid #334155; border-radius: 8px; padding: 10px; }
  .tile-name { font-size: 11px; color: #94a3b8; }
  .tile-val { font-size: 16px; font-weight: 700; font-family: monospace; margin-top: 3px; }
  .ota-row { display: flex; align-items: center; gap: 10px; flex-wrap: wrap; margin-top: 8px; }
  button { background: #0284c7; color: #fff; border: none; padding: 8px 14px; border-radius: 8px; font-weight: 600; cursor: pointer; }
  
  .scope-bar { display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 6px; margin-bottom: 10px; }
  .ch-btn { background: #0f172a; border: 1px solid #334155; color: #cbd5e1; padding: 4px 10px; border-radius: 6px; font-size: 12px; cursor: pointer; }
  .ch-btn.active { border-color: var(--c); color: #fff; background: rgba(56, 189, 248, 0.14); }
  canvas#liveScope { width: 100%; height: 190px; background: #090d16; border: 1px solid #334155; border-radius: 8px; display: block; }
  
  .ai-controls { display: flex; gap: 8px; flex-wrap: wrap; margin-top: 8px; }
  .ai-input { background: #0f172a; border: 1px solid #334155; color: #f8fafc; padding: 8px 10px; border-radius: 8px; font-size: 13px; flex: 1; min-width: 180px; }
  .ai-answer { background: #0f172a; border: 1px solid #334155; border-radius: 8px; padding: 12px; margin-top: 12px; font-size: 13.5px; line-height: 1.55; white-space: pre-wrap; display: none; }
  
  .tabs { display: flex; gap: 8px; margin-bottom: 14px; }
  .tab-btn { flex: 1; background: #1e293b; border: 1px solid #334155; color: #94a3b8; padding: 10px; border-radius: 10px; font-weight: 700; font-size: 14px; cursor: pointer; text-align: center; }
  .tab-btn.active { background: #0284c7; border-color: #38bdf8; color: #fff; }
  .remote-grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(145px, 1fr)); gap: 10px; margin-top: 10px; }
  .rem-btn { background: #0f172a; border: 1px solid #334155; color: #f8fafc; padding: 14px 10px; border-radius: 10px; font-weight: 700; font-size: 13px; cursor: pointer; text-align: center; transition: 0.15s; }
  .rem-btn:active { transform: scale(0.97); }
  .rem-btn.danger { border-color: #ef4444; color: #fca5a5; background: rgba(239, 68, 68, 0.1); }
  .rem-btn.success { border-color: #22c55e; color: #86efac; background: rgba(34, 197, 94, 0.1); }
  .rem-btn.warn { border-color: #f59e0b; color: #fcd34d; background: rgba(245, 158, 11, 0.1); }

  .lcd-toolbar { display: flex; gap: 8px; flex-wrap: wrap; align-items: flex-end; margin-bottom: 10px; }
  .lcd-field { display: flex; flex-direction: column; gap: 3px; font-size: 11px; color: #94a3b8; }
  .lcd-field select, .lcd-field input { background: #0f172a; border: 1px solid #334155; color: #f8fafc; padding: 6px 8px; border-radius: 6px; font-size: 12px; }
  .lcd-stage { background: #060911; border: 1px solid #334155; border-radius: 10px; padding: 16px; display: flex; justify-content: center; align-items: center; overflow: auto; min-height: 260px; }
  canvas#lcdCanvas { box-shadow: 0 0 24px rgba(0,0,0,0.8); cursor: grab; image-rendering: pixelated; }
  canvas#lcdCanvas:active { cursor: grabbing; }
  .widget-list { display: flex; flex-direction: column; gap: 6px; margin-top: 10px; max-height: 220px; overflow-y: auto; }
  .w-item { display: flex; justify-content: space-between; align-items: center; background: #0f172a; border: 1px solid #334155; padding: 6px 10px; border-radius: 6px; font-size: 12px; cursor: pointer; }
  .w-item.selected { border-color: #38bdf8; background: rgba(56, 189, 248, 0.12); }
  .code-out {
    width: 100%;
    height: 170px;
    min-height: 110px;
    max-height: 600px;
    resize: vertical;
    background: #090d16;
    color: #86efac;
    border: 1px solid #334155;
    border-radius: 8px;
    padding: 10px;
    font-family: monospace;
    font-size: 12px;
    line-height: 1.45;
    margin-top: 10px;
    box-sizing: border-box;
  }

  /* Единый тёмный стиль ползунков прокрутки (Chrome/Edge/Safari + Firefox) */
  * {
    scrollbar-width: thin;
    scrollbar-color: #334155 #0f172a;
  }
  ::-webkit-scrollbar {
    width: 8px;
    height: 8px;
  }
  ::-webkit-scrollbar-track {
    background: #0f172a;
    border-radius: 6px;
  }
  ::-webkit-scrollbar-thumb {
    background: #334155;
    border-radius: 6px;
    border: 2px solid #0f172a;
  }
  ::-webkit-scrollbar-thumb:hover {
    background: #38bdf8;
  }

  /* Тактильный отклик и анимация нажатия кнопок */
  button {
    transition: transform 0.1s ease, filter 0.15s ease, box-shadow 0.15s ease;
  }
  button:hover {
    filter: brightness(1.12);
  }
  button:active {
    transform: scale(0.93);
    box-shadow: 0 0 0 3px rgba(56, 189, 248, 0.35);
  }

  </style>
</head>
<body>
<div class="wrap">
  <h1>
    <span>🧠 TinyML Автодиагностика ЭБУ</span>
    <span id="linkState" class="sub">Ожидание STM32...</span>
  </h1>

    <div class="tabs">
    <button type="button" id="btnTabDiag" class="tab-btn active" onclick="switchTab('diag')">🧠 AI-Диагностика</button>
    <button type="button" id="btnTabRemote" class="tab-btn" onclick="switchTab('remote')">🎛️ Веб-пульт</button>
    <button type="button" id="btnTabLcd" class="tab-btn" onclick="switchTab('lcd')">🖥️ Конструктор LCD компьютера поездки</button>
  </div>


  <!-- Выбор режима работы RF Bridge: с эмулятором или реальным авто -->
  <div class="card" style="padding: 10px 14px; display: flex; justify-content: space-between; align-items: center; flex-wrap: wrap; gap: 8px;">
    <span id="modeLabel" style="font-size: 13px; font-weight: 700;">Режим: —</span>
    <div style="display: flex; gap: 6px;">
      <button type="button" id="btnModeBench" onclick="setDeviceMode(0)" style="background:#334155; padding:6px 10px; font-size:12px;">🏠 EmuHW (STM32)</button>
      <button type="button" id="btnModeCar" onclick="setDeviceMode(1)" style="background:#334155; padding:6px 10px; font-size:12px;">🚗 Авто (ELM327 BLE)</button>
    </div>
  </div>

  <!-- ВКЛАДКА 1: ДИАГНОСТИКА (сюда помещаются все текущие карточки диагностики) -->
  <div id="tabDiag">
    <!-- ... все существующие карточки: verdictCard, probsBox, liveScope, pidsGrid, AI-эксперт, OTA ... -->
  </div>

  <!-- ВКЛАДКА 2: ВЕБ-ПУЛЬТ УПРАВЛЕНИЯ ЭМУЛЯТОРОМ -->
  <div id="tabRemote" style="display:none;">
    <div class="card">
      <div style="display:flex; justify-content:space-between; align-items:center;">
        <span style="font-weight:700; font-size:15px;">⚡ Быстрое управление режимами</span>
        <span id="remoteStatus" class="sub">Готов к отправке</span>
      </div>
      <div class="remote-grid">
        <button type="button" class="rem-btn warn" onclick="sendRemoteCmd(0x04, 0, 'Переключение RUN / PAUSE')">⏯️ Пауза / Старт динамики</button>
        <button type="button" class="rem-btn success" onclick="sendRemoteCmd(0x03, 0, 'Сброс всех ошибок DTC')">🧹 Сбросить все DTC</button>
      </div>
    </div>

    <div class="card">
      <div style="font-weight:700; font-size:15px; margin-bottom:4px;">🚨 Вброс неисправности DTC (тест сканера и AI)</div>
      <div class="sub">Добавляет код ошибки в ЭБУ и зажигает Check Engine</div>
      <div class="remote-grid">
        <button type="button" class="rem-btn danger" onclick="sendRemoteCmd(0x02, 0x0301, 'Вброс P0301 (Пропуск цил. 1)')">🔥 P0301 — Пропуск цил. 1</button>
        <button type="button" class="rem-btn danger" onclick="sendRemoteCmd(0x02, 0x0300, 'Вброс P0300 (Множ. пропуски)')">🔥 P0300 — Множ. пропуски</button>
        <button type="button" class="rem-btn danger" onclick="sendRemoteCmd(0x02, 0x0171, 'Вброс P0171 (Бедная смесь)')">💨 P0171 — Бедная смесь</button>
        <button type="button" class="rem-btn danger" onclick="sendRemoteCmd(0x02, 0x0172, 'Вброс P0172 (Богатая смесь)')">⛽ P0172 — Богатая смесь</button>
        <button type="button" class="rem-btn danger" onclick="sendRemoteCmd(0x02, 0x0420, 'Вброс P0420 (Катализатор)')">🧪 P0420 — Катализатор</button>
        <button type="button" class="rem-btn danger" onclick="sendRemoteCmd(0x02, 0x0102, 'Вброс P0102 (Низкий сигнал ДМРВ)')">🌪️ P0102 — Сбой ДМРВ</button>
      </div>
    </div>

    <div class="card">
      <div style="display:flex; justify-content:space-between; align-items:center; flex-wrap:wrap; gap:8px; margin-bottom:4px;">
        <span style="font-weight:700; font-size:15px;">📂 Профили во Flash (W25Q128)</span>
        <button type="button" onclick="loadFlashSlots()" style="background:#334155; padding:6px 12px; font-size:12px;">🔄 Обновить список</button>
      </div>
      <div id="slotsInfoText" class="sub">Нажмите «Обновить список», чтобы считать слоты из STM32</div>
      <div id="dynamicSlotsGrid" class="remote-grid"></div>
    </div>

  </div>

    <!-- ВКЛАДКА 3: ИНТЕРАКТИВНЫЙ КОНСТРУКТОР LCD БОРТОВОГО КОМПЬЮТЕРА -->
  <div id="tabLcd" style="display:none;">
    <div class="card">
      <div style="font-weight:700; font-size:15px; margin-bottom:8px;">🖥️ Параметры дисплея и контроллера</div>
      <div class="lcd-toolbar">
        <div class="lcd-field" style="flex:1; min-width: 210px;">
          <label>Популярный экран / контроллер (РФ)</label>
          <select id="lcdPresetSelect" onchange="applyLcdPreset()">
            <option value="240x240_rgb">2.0" / 1.54" IPS 240×240 (ST7789 • RGB565)</option>
            <option value="320x240_rgb">2.4" / 2.8" TFT 320×240 (ILI9341 / ST7789 • RGB565)</option>
            <option value="160x128_rgb">1.8" TFT 160×128 (ST7735 • RGB565)</option>
            <option value="240x135_rgb">1.14" IPS 240×135 Панорама (ST7789 • RGB565)</option>
            <option value="320x170_rgb">1.9" IPS 320×170 Панорама (ST7789 • RGB565)</option>
            <option value="480x320_rgb">3.5" / 4.0" TFT 480×320 (ILI9488 / ST7796 • RGB565)</option>
            <option value="128x64_oled_w">0.96" / 1.3" OLED 128×64 (SSD1306 / SH1106 • Белый)</option>
            <option value="128x64_oled_b">0.96" / 1.3" OLED 128×64 (SSD1306 • Голубой)</option>
            <option value="128x32_oled_w">0.91" OLED 128×32 (SSD1306 • Белый)</option>
            <option value="160x80_rgb">0.96" IPS 160×80 (ST7735S • RGB565)</option>
          </select>
        </div>
        <div class="lcd-field">
          <label>Ширина (px)</label>
          <input type="number" id="lcdWInput" value="240" min="64" max="800" style="width:68px;" onchange="updateLcdDims()">
        </div>
        <div class="lcd-field">
          <label>Высота (px)</label>
          <input type="number" id="lcdHInput" value="240" min="32" max="480" style="width:68px;" onchange="updateLcdDims()">
        </div>
        <div class="lcd-field">
          <label>Масштаб</label>
          <select id="lcdZoomSelect" onchange="drawLcdPreview()">
            <option value="1">1x</option>
            <option value="2" selected>2x</option>
            <option value="3">3x</option>
          </select>
        </div>
        <div class="lcd-field">
          <label>Сетка</label>
          <select id="lcdGridSelect" onchange="drawLcdPreview()">
            <option value="1" selected>Вкл</option>
            <option value="0">Выкл</option>
          </select>
        </div>
      </div>

      <!-- Виртуальный экран -->
      <div class="lcd-stage">
        <canvas id="lcdCanvas" width="480" height="480"></canvas>
      </div>
      <div class="sub" style="margin-top:6px; text-align:center;">Перетаскивайте элементы мышкой или пальцем прямо по экрану • Подставляются живые данные с эмулятора</div>
    </div>

    <div class="card">
      <div style="display:flex; justify-content:space-between; align-items:center; flex-wrap:wrap; gap:8px; margin-bottom:8px;">
        <span style="font-weight:700; font-size:14px;">🧩 Виджеты на экране</span>
        <div style="display:flex; gap:6px; flex-wrap:wrap;">
          <button type="button" onclick="addLcdWidget('pid')" style="padding:6px 10px; font-size:12px;">+ Параметр БК</button>
          <button type="button" onclick="addLcdWidget('text')" style="padding:6px 10px; font-size:12px; background:#334155;">+ Надпись</button>
          <button type="button" onclick="addLcdWidget('bar')" style="padding:6px 10px; font-size:12px; background:#334155;">+ Шкала (Bar)</button>
          <button type="button" onclick="addLcdWidget('gauge')" style="padding:6px 10px; font-size:12px; background:#334155;">+ Стрелка</button>
          <button type="button" onclick="addLcdWidget('icon')" style="padding:6px 10px; font-size:12px; background:#334155;">+ Иконка MIL</button>
        </div>
      </div>

      <!-- Свойства выбранного виджета -->
      <div id="widgetPropsBar" class="lcd-toolbar" style="background:#0f172a; padding:10px; border-radius:8px; border:1px solid #334155;">
        <div class="lcd-field">
          <label>Тип / Источник данных</label>
          <select id="wSourceSelect" onchange="updateSelectedWidget()">
            <option value="fuel_inst">Расход мгнов. (л/ч или л/100)</option>
            <option value="fuel_avg">Расход средний (л/100 км)</option>
            <option value="fuel_used">Израсходовано (л)</option>
            <option value="trip_km">Пробег поездки (км)</option>
            <option value="power_hp">Мощность расч. (л.с.)</option>
            <option value="rpm">Обороты ДВС (RPM)</option>
            <option value="speed">Скорость (км/ч)</option>
            <option value="ect">Температура ОЖ (°C)</option>
            <option value="iat">Темп. впуска IAT (°C)</option>
            <option value="mapKpa">Давление впуска MAP (кПа)</option>
            <option value="maf">Расход воздуха MAF (г/с)</option>
            <option value="stft1">Коррекция STFT (%)</option>
            <option value="ltft1">Коррекция LTFT (%)</option>
            <option value="fuelPress">Давление топлива (кПа)</option>
            <option value="timing">УОЗ (°)</option>
            <option value="throttle">Дроссель (%)</option>
            <option value="dtc_cnt">Ошибки DTC (шт.)</option>
          </select>
        </div>
        <div class="lcd-field">
          <label>Подпись / Префикс</label>
          <input type="text" id="wTextInput" value="РАСХ:" style="width:95px;" oninput="updateSelectedWidget()">
        </div>
        <div class="lcd-field">
          <label>X</label>
          <input type="number" id="wXInput" value="10" style="width:54px;" oninput="updateSelectedWidget()">
        </div>
        <div class="lcd-field">
          <label>Y</label>
          <input type="number" id="wYInput" value="20" style="width:54px;" oninput="updateSelectedWidget()">
        </div>
        <div class="lcd-field">
          <label>Шрифт (1..5)</label>
          <input type="number" id="wScaleInput" value="2" min="1" max="6" style="width:52px;" oninput="updateSelectedWidget()">
        </div>
        <div class="lcd-field">
          <label>Цвет</label>
          <input type="color" id="wColorInput" value="#38bdf8" style="width:44px; height:30px; padding:1px;" oninput="updateSelectedWidget()">
        </div>
        <button type="button" onclick="deleteSelectedWidget()" style="background:#b91c1c; padding:6px 10px; font-size:12px;">Удалить</button>
      </div>

      <div id="widgetListBox" class="widget-list"></div>
        <div style="margin-top:14px; display:flex; justify-content:space-between; align-items:center; flex-wrap:wrap; gap:8px;">
        <div style="display:flex; align-items:center; gap:8px; flex-wrap:wrap;">
          <span style="font-weight:700; font-size:13px;">💻 Генератор C/C++:</span>
          <select id="cppTargetSelect" onchange="generateLcdCppCode()" style="background:#0f172a; border:1px solid #334155; color:#f8fafc; padding:5px 8px; border-radius:6px; font-size:12px;">
            <option value="stm32_hal">STM32 HAL (ST7789 / C++ драйвер)</option>
            <option value="adafruit">Arduino / ESP32 (Adafruit_GFX / TFT_eSPI)</option>
            <option value="u8g2">OLED U8g2 (SSD1306 / SH1106)</option>
            <option value="lvgl">LVGL v8/v9 (STM32 / ESP32)</option>
          </select>
        </div>
        <div style="display:flex; gap:6px;">
          <button type="button" onclick="generateLcdCppCode()" style="background:#16a34a; padding:6px 12px; font-size:12px;">⚙️ Сгенерировать</button>
          <button type="button" id="copyCodeBtn" onclick="copyLcdCode()" style="background:#334155; padding:6px 12px; font-size:12px;">📋 Копировать</button>
        </div>
      </div>
      <textarea id="lcdCppOutput" class="code-out" readonly placeholder="Выберите целевую библиотеку и нажмите «Сгенерировать»..."></textarea>
    </div>
  </div>

  <div id="verdictCard" class="card">
    <div id="verdictText" class="verdict-title">Анализ потока данных...</div>
    <div id="metaText" class="sub">VIN: — • DTC: —</div>
    <div id="recBox" class="rec-box"></div>
  </div>

  <div class="card">
    <div class="sub" style="margin-bottom:8px; font-weight:700;">ТОП-10 наиболее вероятных состояний (из 24 классов)</div>
    <div id="probsBox"></div>
  </div>

  <div class="card">
    <div class="scope-bar">
      <span class="sub" style="font-weight:700;">📈 Живая осциллограмма (последние 50 сек)</span>
      <div style="display:flex; gap:6px; flex-wrap:wrap;">
        <button type="button" class="ch-btn active" style="--c:#38bdf8;" onclick="toggleCh('rpm', this)">● RPM</button>
        <button type="button" class="ch-btn active" style="--c:#22c55e;" onclick="toggleCh('load', this)">● Load %</button>
        <button type="button" class="ch-btn active" style="--c:#f59e0b;" onclick="toggleCh('mapKpa', this)">● MAP кПа</button>
        <button type="button" class="ch-btn active" style="--c:#f472b6;" onclick="toggleCh('stft1', this)">● STFT %</button>
        <button type="button" class="ch-btn" id="scopePauseBtn" onclick="toggleScopePause()">⏸ Пауза</button>
      </div>
    </div>
    <canvas id="liveScope" width="820" height="190"></canvas>
  </div> 

  <div class="card">
    <div class="sub" style="margin-bottom:10px; font-weight:700;">Живые параметры двигателя (OBD-II)</div>
    <div id="pidsGrid" class="grid"></div>
  </div>

  <div class="card">
    <div style="display:flex; justify-content:space-between; align-items:center; flex-wrap:wrap; gap:8px;">
      <span style="font-weight:700; font-size:14px;">🤖 Облачный AI-эксперт (разбор по VIN и телеметрии)</span>
      <span class="sub">OpenAI / DeepSeek / Groq / Ollama</span>
    </div>
    <div class="ai-controls">
      <input type="text" id="aiEndpoint" class="ai-input" value="https://openai.com" placeholder="API URL">
      <input type="text" id="aiModel" class="ai-input" value="gpt-4o-mini" placeholder="Модель (gpt-4o-mini / deepseek-chat)" style="max-width: 190px;">
      <input type="password" id="aiApiKey" class="ai-input" placeholder="API Key (сохраняется в браузере)">
      <button type="button" id="askAiBtn" onclick="askCloudAi()">Спросить AI</button>
    </div>
    <div id="aiAnswerBox" class="ai-answer"></div>
  </div>
  <!-- Карточка OTA-обновления нейросети -->
  <div class="card">
    <div style="display:flex; justify-content:space-between; align-items:center; flex-wrap:wrap; gap:8px;">
      <span style="font-weight:700; font-size:14px;">⚙️ OTA-обновление нейросети (LittleFS)</span>
      <span id="modelSrcBadge" class="sub">Модель: —</span>
    </div>
    <div class="ota-row">
      <input type="file" id="modelFileInput" accept=".bin">
      <button type="button" onclick="uploadModel()">Загрузить model.bin по Wi-Fi</button>
      <span id="otaStatus" class="sub"></span>
    </div>
  </div>
  <!-- Карточка Чёрного ящика телеметрии (в самом низу tabDiag) -->
  <div class="card">
    <div style="display:flex; justify-content:space-between; align-items:center; flex-wrap:wrap; gap:8px;">
      <span style="font-weight:700; font-size:14px;">💾 Чёрный ящик телеметрии (LittleFS → CSV)</span>
      <span id="logRecBadge" class="sub" style="color:#22c55e;">● Запись активна (1 Гц)</span>
    </div>
    <div class="ota-row">
      <a href="/api/telemetry.csv" download="ecu_telemetry.csv" style="text-decoration:none;">
        <button type="button" style="background:#16a34a;">📥 Скачать CSV-лог</button>
      </a>
      <button type="button" id="toggleLogBtn" onclick="toggleTelemetryLog()" style="background:#334155;">⏸ Пауза записи</button>
      <button type="button" onclick="clearTelemetryLog()" style="background:#b91c1c;">🗑️ Очистить лог</button>
      <span id="logActionStatus" class="sub"></span>
    </div>
  </div>
</div>

<script>
const DIAG_KB = [
  { name: "Норма (Двигатель исправен)", steps: ["Все параметры топливоподачи, зажигания и газораспределения в пределах заводских допусков.", "Ремонт не требуется."] },
  { name: "Пропуски зажигания / износ свечи", steps: ["Проверьте счётчики пропусков по цилиндрам в Mode $06 (MID A2..A5) для локализации цилиндра.", "Выкрутите свечу проблемного цилиндра: проверьте зазор, состояние изолятора и наличие нагара.", "Осмотрите свечной наконечник на предмет следов пробоя."] },
  { name: "Отказ катушки зажигания / обрыв цепи", steps: ["Поменяйте катушку зажигания проблемного цилиндра местами с соседним и проверьте, переместится ли пропуск в Mode $06.", "Проверьте питание +12В, массу и управляющий импульс на разъёме катушки."] },
  { name: "Подсос неучтённого воздуха во впуск", steps: ["Проверьте герметичность гофры после ДМРВ, вакуумных трубок и прокладок впускного коллектора дымогенератором.", "Осмотрите клапан вентиляции картерных газов (PCV) на предмет зависания."] },
  { name: "Утечка вакуума вакуумного усилителя тормозов", steps: ["Пережмите шланг ВУТ на холостом ходу и отследите падение STFT к 0%.", "Проверьте обратный клапан и диафрагму вакуумного усилителя тормозов."] },
  { name: "Перелив топлива / негерметичность форсунки", steps: ["Проверьте форсунки на стенде на герметичность (удержание давления после глушения ДВС).", "Проверьте клапан продувки адсорбера (EVAP) — при заклинивании в открытом виде он обогащает смесь."] },
  { name: "Забитые топливные форсунки", steps: ["Сравните STFT/LTFT на холостом ходу и под нагрузкой (на ХХ норма, под нагрузкой уходят в +15..25%).", "Выполните промывку топливных форсунок и замерьте баланс производительности."] },
  { name: "Падение давления в топливной рампе", steps: ["Подключите механический манометр к топливной рампе и сравните с показаниями PID 0x0A.", "Проверьте сетку бензонасоса, топливный фильтр тонкой очистки и производительность насоса."] },
  { name: "Завышенное давление топлива", steps: ["Проверьте регулятор давления топлива (РДТ) и вакуумную трубку управления на нём.", "Проверьте проходимость обратной топливной магистрали в бак."] },
  { name: "ДМРВ (MAF) занижает показания / загрязнён", steps: ["Осмотрите чувствительный элемент ДМРВ на наличие масляной плёнки или пыли и промойте спецсоставом.", "Проверьте опорное напряжение +5В и массу на разъёме расходомера."] },
  { name: "ДМРВ (MAF) завышает показания", steps: ["Проверьте целостность сигнального провода MAF на замыкание с +5В/+12В.", "Сравните расход воздуха на ХХ с нормой для объёма двигателя (~2.0–3.5 г/с)."] },
  { name: "Неисправность ДАД (MAP-сенсора)", steps: ["На заглушенном двигателе (зажигание ВКЛ) MAP должен показывать атмосферное давление (~98–101 кПа).", "Проверьте герметичность штуцера MAP и проводку сигнала."] },
  { name: "Сбой ДПДЗ / дроссельной заслонки", steps: ["Плавно нажмите педаль газа на заглушенном ДВС и проверьте плавность изменения PID 0x11 без провалов.", "Очистите дроссельный узел от нагара и выполните адаптацию заслонки."] },
  { name: "Подклинивание регулятора холостого хода (РХХ)", steps: ["Снимите и промойте канал и шток регулятора холостого хода.", "Проверьте сопротивление обмоток шагового двигателя РХХ."] },
  { name: "Неисправность 1-го лямбда-зонда (B1S1)", steps: ["Проверьте время отклика Rich↔Lean в Mode $05 (норма < 120 мс).", "Проверьте цепь подогрева датчика кислорода B1S1 и наличие опорного напряжения 0.45В."] },
  { name: "Неисправность 2-го лямбда-зонда (B1S2)", steps: ["Проверьте сигнал диагностического датчика после катализатора (на прогретом исправном авто он должен держаться в районе 0.6–0.75В).", "Проверьте целостность проводки и подогрева B1S2."] },
  { name: "Снижение эффективности катализатора", steps: ["Сравните осциллограммы B1S1 и B1S2: если второй датчик повторяет синусоиду первого, соты катализатора выгорели.", "Осмотрите соты каталитического нейтрализатора эндоскопом."] },
  { name: "Забит катализатор / высокое противодавление", steps: ["Выкрутите первый лямбда-зонд и замерьте противодавление выхлопа манометром (на ХХ должно быть < 0.2 бар).", "Проверьте катализатор на оплавление или разрушение сот."] },
  { name: "Клапан EGR заклинил в открытом положении", steps: ["Заглушите канал EGR тестовой пластиной: если холостой ход выровнялся и STFT вернулся в 0%, клапан требует чистки или замены."] },
  { name: "Клапан EGR заклинил в закрытом положении", steps: ["Проверьте вакуумное/электрическое управление клапаном EGR и чистоту каналов рециркуляции во впускном коллекторе."] },
  { name: "Перегрев двигателя / отказ вентилятора", steps: ["Проверьте уровень антифриза, работу вентилятора радиатора и предохранитель/реле его включения.", "Проверьте чистоту сот радиатора и открытие большого круга термостата."] },
  { name: "Термостат заклинил в открытом положении", steps: ["На холодном пуске потрогайте верхний патрубок радиатора: если он теплеет сразу вместе с мотором — замените термостат."] },
  { name: "Неисправность датчика температуры воздуха (IAT)", steps: ["Сравните показания PID 0x0F (IAT) и PID 0x05 (ECT) на полностью остывшем двигателе — они должны совпадать с уличной температурой."] },
  { name: "Сбой датчика детонации / постоянный откат УОЗ", steps: ["Проверьте момент затяжки датчика детонации на блоке цилиндров и отсутствие трещин на его корпусе.", "Проверьте качество топлива (октановое число) и экранированный провод датчика."] }
];

const SCOPE_MAX = 90;
const scopeHist = { rpm: [], load: [], mapKpa: [], stft1: [] };
const scopeEnabled = { rpm: true, load: true, mapKpa: true, stft1: true };
let scopePaused = false;
let lastDiagSnapshot = null;

const CH_META = {
  rpm:    { color: '#38bdf8', min: 500, max: 4000, label: 'RPM' },
  load:   { color: '#22c55e', min: 0,   max: 100,  label: 'Load' },
  mapKpa: { color: '#f59e0b', min: 15,  max: 110,  label: 'MAP' },
  stft1:  { color: '#f472b6', min: -30, max: 30,   label: 'STFT' }
};

const MAKE_NAMES = {
  1: 'Chevrolet', 2: 'Ford', 3: 'GM', 4: 'Chrysler', 5: 'Toyota',
  6: 'Honda', 7: 'Nissan', 8: 'Hyundai', 9: 'Kia', 10: 'Mazda',
  11: 'Mitsubishi', 12: 'Changan', 13: 'Geely', 14: 'Chery', 15: 'Haval',
  16: 'VW', 17: 'Audi', 18: 'BMW', 19: 'Mercedes', 20: 'Skoda',
  21: 'Renault', 22: 'Peugeot', 23: 'Lada (ВАЗ)', 24: 'UAZ', 25: 'GAZ',
  255: 'Generic'
};

async function loadFlashSlots() {
  const infoEl = document.getElementById('slotsInfoText');
  const gridEl = document.getElementById('dynamicSlotsGrid');
  infoEl.textContent = '⏳ Чтение каталога слотов из W25Q128...';

  try {
    const r = await fetch('/api/slots');
    const data = await r.json();

    if (!data.ok) {
      infoEl.textContent = `❌ ${data.msg || 'Ошибка чтения каталога'}`;
      gridEl.innerHTML = '';
      return;
    }

    if (!data.slots || data.slots.length === 0) {
      infoEl.textContent = 'Во Flash-памяти STM32 нет сохранённых профилей';
      gridEl.innerHTML = '';
      return;
    }

    infoEl.textContent = `Найдено профилей в памяти: ${data.slots.length}`;
    gridEl.innerHTML = data.slots.map(s => {
      const make = MAKE_NAMES[s.makeCode] || `ID 0x${s.makeCode.toString(16).toUpperCase()}`;
      const title = `${make} ${s.model}`.trim();
      return `<button type="button" class="rem-btn" onclick="sendRemoteCmd(0x01, ${s.idx}, 'Загрузка слота #${s.idx} (${title})')">
        <div>📁 #${s.idx} • ${title}</div>
        <div style="font-size:11px; color:#94a3b8; margin-top:4px;">UID: ${s.uid}</div>
      </button>`;
    }).join('');
  } catch (e) {
    infoEl.textContent = '❌ Ошибка запроса списка слотов';
  }
}

function toggleCh(key, btn) {
  scopeEnabled[key] = !scopeEnabled[key];
  btn.classList.toggle('active', scopeEnabled[key]);
  drawScope();
}

function toggleScopePause() {
  scopePaused = !scopePaused;
  document.getElementById('scopePauseBtn').textContent = scopePaused ? '▶ Старт' : '⏸ Пауза';
}

function pushScopeSample(pids) {
  if (scopePaused) return;
  for (const k of Object.keys(scopeHist)) {
    scopeHist[k].push(Number(pids[k]) || 0);
    if (scopeHist[k].length > SCOPE_MAX) scopeHist[k].shift();
  }
  drawScope();
}

function drawScope() {
  const cvs = document.getElementById('liveScope');
  if (!cvs) return;
  const ctx = cvs.getContext('2d');
  const W = cvs.width, H = cvs.height;

  ctx.clearRect(0, 0, W, H);

  // Сетка осциллографа
  ctx.strokeStyle = '#1e293b';
  ctx.lineWidth = 1;
  for (let gx = 0; gx <= W; gx += 82) {
    ctx.beginPath(); ctx.moveTo(gx, 0); ctx.lineTo(gx, H); ctx.stroke();
  }
  for (let gy = 0; gy <= H; gy += 38) {
    ctx.beginPath(); ctx.moveTo(0, gy); ctx.lineTo(W, gy); ctx.stroke();
  }

  // Отрисовка активных каналов
  for (const [key, meta] of Object.entries(CH_META)) {
    if (!scopeEnabled[key]) continue;
    const arr = scopeHist[key];
    if (arr.length < 2) continue;

    // Динамическое расширение диапазона, если значение вышло за базовые рамки
    let lo = meta.min, hi = meta.max;
    for (const v of arr) {
      if (v < lo) lo = v - 5;
      if (v > hi) hi = v + 5;
    }
    const span = (hi - lo) || 1;

    ctx.strokeStyle = meta.color;
    ctx.lineWidth = 2.2;
    ctx.beginPath();

    for (let i = 0; i < arr.length; i++) {
      const x = (i / (SCOPE_MAX - 1)) * W;
      const norm = (arr[i] - lo) / span;
      const y = H - 10 - norm * (H - 20);
      if (i === 0) ctx.moveTo(x, y);
      else ctx.lineTo(x, y);
    }
    ctx.stroke();
  }
}

async function pollApi() {
  try {
    const r = await fetch('/api/diag');
    const d = await r.json();
    lastDiagSnapshot = d;

    document.getElementById('linkState').textContent = d.hasLink ? '● STM32 ONLINE' : '○ Опрос STM32...';
    document.getElementById('modelSrcBadge').textContent = `Модель: ${d.modelSrc}`;

    const isCar = Boolean(d.carMode);
    document.getElementById('modeLabel').textContent = isCar
      ? '🚗 Режим: Сканер авто (ELM327 BLE)'
      : '🏠 Режим: Ecu Emulator HW STM32';
    document.getElementById('btnModeBench').style.background = !isCar ? '#0284c7' : '#334155';
    document.getElementById('btnModeCar').style.background   =  isCar ? '#0284c7' : '#334155';
    document.getElementById('linkState').textContent = d.hasLink
      ? (isCar ? '● ELM327 CAR ONLINE' : '● STM32 ONLINE')
      : (isCar ? '○ Поиск ELM327 BLE...' : '○ Опрос STM32...');

    const vc = document.getElementById('verdictCard');
    vc.className = 'card ' + (d.bestClass === 0 ? 'verdict-ok' : 'verdict-fault');
    const bestInfo = DIAG_KB[d.bestClass] || { name: "Неизвестно", steps: [] };
    const conf = (d.probs[d.bestClass] * 100).toFixed(1);

    document.getElementById('verdictText').textContent = `${bestInfo.name} (${conf}%)`;
    document.getElementById('metaText').textContent = `VIN: ${d.vin}  •  Активные ошибки (Service 03): ${d.dtcs}`;
    document.getElementById('recBox').innerHTML = `<b>Рекомендации по проверке:</b><ul>` +
      bestInfo.steps.map(s => `<li>${s}</li>`).join('') + `</ul>`;

    const ranked = d.probs.map((p, idx) => ({ idx, p })).sort((a, b) => b.p - a.p).slice(0, 10);
    document.getElementById('probsBox').innerHTML = ranked.map(item => {
      const pct = (item.p * 100).toFixed(1);
      const cls = (item.idx === d.bestClass) ? (item.idx === 0 ? 'top' : 'fault') : '';
      const label = DIAG_KB[item.idx] ? DIAG_KB[item.idx].name : `Класс #${item.idx}`;
      return `<div class="bar-row"><div class="bar-label"><span>${label}</span><b>${pct}%</b></div><div class="bar-bg"><div class="bar-fill ${cls}" style="width:${pct}%"></div></div></div>`;
    }).join('');

    const p = d.pids;
    pushScopeSample(p);

    updateTripCalculations(p);
      if (document.getElementById('tabLcd').style.display === 'block') {
      drawLcdPreview();
    }

    const tiles = [
      ['Обороты (0x0C)', `${p.rpm.toFixed(0)} об/мин`],
      ['Нагрузка (0x04)', `${p.load.toFixed(1)} %`],
      ['Темп. ОЖ (0x05)', `${p.ect.toFixed(0)} °C`],
      ['STFT B1 (0x06)', `${p.stft1.toFixed(1)} %`],
      ['LTFT B1 (0x07)', `${p.ltft1.toFixed(1)} %`],
      ['Давл. топл. (0x0A)', `${p.fuelPress.toFixed(0)} кПа`],
      ['MAP впуск (0x0B)', `${p.mapKpa.toFixed(0)} кПа`],
      ['Скорость (0x0D)', `${p.speed.toFixed(0)} км/ч`],
      ['УОЗ (0x0E)', `${p.timing.toFixed(1)} °`],
      ['MAF воздух (0x10)', `${p.maf.toFixed(2)} г/с`],
      ['Дроссель (0x11)', `${p.throttle.toFixed(1)} %`],
      ['Пропуски S06', `${p.misfire.toFixed(0)} шт.`]
    ];
    document.getElementById('pidsGrid').innerHTML = tiles.map(([n, v]) =>
      `<div class="tile"><div class="tile-name">${n}</div><div class="tile-val">${v}</div></div>`
    ).join('');
  } catch (e) {}
}

async function uploadModel() {
  const inp = document.getElementById('modelFileInput');
  const st = document.getElementById('otaStatus');
  if (!inp.files || !inp.files[0]) {
    st.textContent = 'Выберите файл model.bin!';
    return;
  }
  const fd = new FormData();
  fd.append('model', inp.files[0]);
  st.textContent = 'Загрузка...';
  try {
    const r = await fetch('/api/upload_model', { method: 'POST', body: fd });
    const res = await r.json();
    st.textContent = res.msg;
    pollApi();
  } catch (e) {
    st.textContent = 'Ошибка загрузки по Wi-Fi';
  }
}

// Восстанавливаем настройки API из памяти браузера
window.addEventListener('DOMContentLoaded', () => {
  if (localStorage.getItem('ecu_ai_url')) document.getElementById('aiEndpoint').value = localStorage.getItem('ecu_ai_url');
  if (localStorage.getItem('ecu_ai_model')) document.getElementById('aiModel').value = localStorage.getItem('ecu_ai_model');
  if (localStorage.getItem('ecu_ai_key')) document.getElementById('aiApiKey').value = localStorage.getItem('ecu_ai_key');
});

async function askCloudAi() {
  const ansBox = document.getElementById('aiAnswerBox');
  const btn = document.getElementById('askAiBtn');
  const url = document.getElementById('aiEndpoint').value.trim();
  const model = document.getElementById('aiModel').value.trim();
  const key = document.getElementById('aiApiKey').value.trim();

  if (!lastDiagSnapshot) {
    ansBox.style.display = 'block';
    ansBox.textContent = 'Нет данных от ЭБУ. Дождитесь опроса STM32.';
    return;
  }
  if (!key && !url.includes('localhost') && !url.includes('127.0.0.1')) {
    ansBox.style.display = 'block';
    ansBox.textContent = 'Укажите API-ключ (или адрес локального Ollama / LM Studio).';
    return;
  }

  localStorage.setItem('ecu_ai_url', url);
  localStorage.setItem('ecu_ai_model', model);
  localStorage.setItem('ecu_ai_key', key);

  const d = lastDiagSnapshot;
  const bestInfo = DIAG_KB[d.bestClass] || { name: 'Неизвестно' };
  const conf = (d.probs[d.bestClass] * 100).toFixed(1);
  const p = d.pids;

  const prompt = [
    `Ты опытный автодиагност-моторист. Проанализируй телеметрию OBD-II и дай конкретный план проверки автомобиля.`,
    `VIN: ${d.vin}`,
    `Вердикт бортовой нейросети TinyML: ${bestInfo.name} (уверенность ${conf}%)`,
    `Активные ошибки DTC (Service 03): ${d.dtcs}`,
    `Параметры двигателя: RPM=${p.rpm.toFixed(0)} об/мин, Load=${p.load.toFixed(1)}%, ECT=${p.ect.toFixed(0)}°C, ` +
    `STFT1=${p.stft1.toFixed(1)}%, LTFT1=${p.ltft1.toFixed(1)}%, FuelPress=${p.fuelPress.toFixed(0)} кПа, ` +
    `MAP=${p.mapKpa.toFixed(0)} кПа, Speed=${p.speed.toFixed(0)} км/ч, Timing=${p.timing.toFixed(1)}°, ` +
    `MAF=${p.maf.toFixed(2)} г/с, Throttle=${p.throttle.toFixed(1)}%, Счётчик пропусков S06=${p.misfire.toFixed(0)}.`,
    `Укажи: 1) Расшифровку автомобиля по VIN (если валидный) и его типовые слабые места по этой проблеме. ` +
    `2) Причинно-следственную связь между показаниями датчиков. 3) Пошаговую проверку от простого к сложному с эталонными значениями мультиметра/сканера.`
  ].join('\n');

  btn.disabled = true;
  btn.textContent = 'Анализ...';
  ansBox.style.display = 'block';
  ansBox.textContent = '⏳ Отправка среза телеметрии в AI-эксперт...';

  try {
    const headers = { 'Content-Type': 'application/json' };
    if (key) headers['Authorization'] = `Bearer ${key}`;

    const resp = await fetch(url, {
      method: 'POST',
      headers,
      body: JSON.stringify({
        model,
        messages: [{ role: 'user', content: prompt }],
        temperature: 0.3
      })
    });

    if (!resp.ok) {
      throw new Error(`HTTP ${resp.status}: ${await resp.text()}`);
    }

    const data = await resp.json();
    const reply = data.choices?.[0]?.message?.content || 'Пустой ответ от модели';
    ansBox.textContent = reply;
  } catch (err) {
    ansBox.textContent = `Ошибка запроса к AI: ${err.message}`;
  } finally {
    btn.disabled = false;
    btn.textContent = 'Спросить AI';
  }
}

let slotsLoadedOnce = false;

function switchTab(tab) {
    document.getElementById('tabDiag').style.display   = (tab === 'diag')   ? 'block' : 'none';
    document.getElementById('tabRemote').style.display = (tab === 'remote') ? 'block' : 'none';
    document.getElementById('tabLcd').style.display    = (tab === 'lcd')    ? 'block' : 'none';

    document.getElementById('btnTabDiag').classList.toggle('active',   tab === 'diag');
    document.getElementById('btnTabRemote').classList.toggle('active', tab === 'remote');
    document.getElementById('btnTabLcd').classList.toggle('active',    tab === 'lcd');

    if (tab === 'remote' && !slotsLoadedOnce) {
      slotsLoadedOnce = true;
      loadFlashSlots();
    }
    if (tab === 'lcd') {
      renderWidgetList();
      drawLcdPreview();
    }
}

async function sendRemoteCmd(cmd, arg, label) {
  const st = document.getElementById('remoteStatus');
  st.textContent = `⏳ Отправка: ${label}...`;
  try {
    const body = `cmd=${cmd}&arg=${arg}`;
    const r = await fetch('/api/cmd', {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body
    });
    const res = await r.json();
    st.textContent = res.ok ? `✅ Выполнено: ${label}` : '❌ Ошибка команды';
  } catch (e) {
    st.textContent = '❌ Нет связи с RF-Bridge';
  }
}

async function toggleTelemetryLog() {
  const r = await fetch('/api/toggle_log', { method: 'POST' });
  const d = await r.json();
  const badge = document.getElementById('logRecBadge');
  const btn = document.getElementById('toggleLogBtn');
  badge.textContent = d.recording ? '● Запись активна (1 Гц)' : '⏸ Запись на паузе';
  badge.style.color = d.recording ? '#22c55e' : '#f59e0b';
  btn.textContent = d.recording ? '⏸ Пауза записи' : '▶ Возобновить запись';
}

async function clearTelemetryLog() {
  const st = document.getElementById('logActionStatus');
  const r = await fetch('/api/clear_log', { method: 'POST' });
  const d = await r.json();
  st.textContent = d.msg || 'Очищено';
  setTimeout(() => { st.textContent = ''; }, 3000);
}

async function setDeviceMode(mode) {
  document.getElementById('modeLabel').textContent = '⏳ Переключение и перезагрузка...';
  try {
    await fetch('/api/set_mode', {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body: `car_mode=${mode}`
    });
  } catch (e) {}
  setTimeout(() => location.reload(), 2200);
}

// ============================================================================
// ДВИЖОК КОНСТРУКТОРА LCD И РАСЧЁТНЫХ ПАРАМЕТРОВ ПОЕЗДКИ
// ============================================================================
const tripStats = {
  lastTickMs: Date.now(),
  distKm: 0.0,
  fuelLiters: 0.0
};

const lcdConfig = {
  w: 240,
  h: 240,
  monoColor: null, // null = RGB565, '#ffffff' / '#38bdf8' = монохром OLED
  bgColor: '#05080f'
};

let lcdWidgets = [
  { id: 1, type: 'text', src: 'rpm',       text: 'TRIP COMPUTER', x: 14, y: 10,  scale: 2, color: '#94a3b8', w: 150, h: 16 },
  { id: 2, type: 'pid',  src: 'fuel_inst', text: '',              x: 14, y: 38,  scale: 4, color: '#22c55e', w: 180, h: 32 },
  { id: 3, type: 'pid',  src: 'fuel_avg',  text: 'СР: ',          x: 14, y: 82,  scale: 2, color: '#38bdf8', w: 140, h: 16 },
  { id: 4, type: 'pid',  src: 'trip_km',   text: 'ПУТЬ: ',        x: 14, y: 106, scale: 2, color: '#f8fafc', w: 140, h: 16 },
  { id: 5, type: 'pid',  src: 'ect',       text: 'ОЖ: ',          x: 14, y: 132, scale: 2, color: '#f59e0b', w: 110, h: 16 },
  { id: 6, type: 'pid',  src: 'rpm',       text: 'ОБ: ',          x: 130,y: 132, scale: 2, color: '#f8fafc', w: 100, h: 16 },
  { id: 7, type: 'bar',  src: 'rpm',       text: 'RPM',           x: 14, y: 164, scale: 2, color: '#38bdf8', w: 212, h: 18 },
  { id: 8, type: 'icon', src: 'dtc_cnt',   text: 'MIL',           x: 14, y: 196, scale: 2, color: '#ef4444', w: 64,  h: 24 }
];
let selectedWidgetId = 2;
let draggingWidget = null;
let dragOffsetX = 0, dragOffsetY = 0;

function updateTripCalculations(pids) {
  const now = Date.now();
  const dtHours = Math.min(2.0, (now - tripStats.lastTickMs) / 1000.0) / 3600.0;
  tripStats.lastTickMs = now;

  // Бензин: стехиометрия 14.7, плотность 0.75 кг/л -> л/ч = MAF * 0.3265
  const lph = (Number(pids.maf) || 0) * 0.3265;
  const spd = Number(pids.speed) || 0;

  tripStats.fuelLiters += lph * dtHours;
  tripStats.distKm += spd * dtHours;
}

function getWidgetDisplayValue(w) {
  const p = (lastDiagSnapshot && lastDiagSnapshot.pids)
    ? lastDiagSnapshot.pids
    : { rpm: 760, load: 24, ect: 90, stft1: 0, ltft1: 0.5, fuelPress: 360, mapKpa: 33, speed: 0, timing: 6.5, iat: 32, maf: 2.7, throttle: 12.5, misfire: 0 };

  const lph = p.maf * 0.3265;
  const lp100 = (p.speed > 3) ? Math.min(99.9, (lph / p.speed) * 100.0) : lph;
  const avgLp100 = (tripStats.distKm > 0.05) ? Math.min(99.9, (tripStats.fuelLiters / tripStats.distKm) * 100.0) : lp100;
  const powerHp = p.maf * 1.25; // Эмпирическая оценка мощности по расходу воздуха (~0.8 г/с на 1 л.с.)

  if (w.type === 'text') return w.text;

  let valStr = '';
  switch (w.src) {
    case 'fuel_inst': valStr = (p.speed > 3) ? `${lp100.toFixed(1)} л/100` : `${lph.toFixed(2)} л/ч`; break;
    case 'fuel_avg':  valStr = `${avgLp100.toFixed(1)} л/100`; break;
    case 'fuel_used': valStr = `${tripStats.fuelLiters.toFixed(2)} л`; break;
    case 'trip_km':   valStr = `${tripStats.distKm.toFixed(1)} км`; break;
    case 'power_hp':  valStr = `${powerHp.toFixed(0)} л.с.`; break;
    case 'rpm':       valStr = `${p.rpm.toFixed(0)}`; break;
    case 'speed':     valStr = `${p.speed.toFixed(0)} км/ч`; break;
    case 'ect':       valStr = `${p.ect.toFixed(0)}°C`; break;
    case 'iat':       valStr = `${(p.iat || 32).toFixed(0)}°C`; break;
    case 'mapKpa':    valStr = `${p.mapKpa.toFixed(0)} кПа`; break;
    case 'maf':       valStr = `${p.maf.toFixed(2)} г/с`; break;
    case 'stft1':     valStr = `${p.stft1 >= 0 ? '+' : ''}${p.stft1.toFixed(1)}%`; break;
    case 'ltft1':     valStr = `${p.ltft1 >= 0 ? '+' : ''}${p.ltft1.toFixed(1)}%`; break;
    case 'fuelPress': valStr = `${p.fuelPress.toFixed(0)} кПа`; break;
    case 'timing':    valStr = `${p.timing.toFixed(1)}°`; break;
    case 'throttle':  valStr = `${p.throttle.toFixed(0)}%`; break;
    case 'dtc_cnt':   valStr = (lastDiagSnapshot && lastDiagSnapshot.bestClass > 0) ? 'ERR' : 'OK'; break;
  }
  return `${w.text}${valStr}`;
}

function getWidgetNormRatio(w) {
  const p = (lastDiagSnapshot && lastDiagSnapshot.pids) ? lastDiagSnapshot.pids : { rpm: 760, load: 24, ect: 90, speed: 0, throttle: 12.5 };
  switch (w.src) {
    case 'rpm':      return Math.min(1, Math.max(0, p.rpm / 6500));
    case 'speed':    return Math.min(1, Math.max(0, p.speed / 200));
    case 'ect':      return Math.min(1, Math.max(0, (p.ect - 40) / 90));
    case 'throttle': return Math.min(1, Math.max(0, p.throttle / 100));
    default:         return Math.min(1, Math.max(0, p.load / 100));
  }
}

function applyLcdPreset() {
  const val = document.getElementById('lcdPresetSelect').value;
  const [dims, type, tone] = val.split('_');
  const [w, h] = dims.split('x').map(Number);
  lcdConfig.w = w;
  lcdConfig.h = h;
  document.getElementById('lcdWInput').value = w;
  document.getElementById('lcdHInput').value = h;

  if (type === 'oled') {
    lcdConfig.monoColor = (tone === 'b') ? '#38bdf8' : '#f8fafc';
    lcdConfig.bgColor = '#020408';
    document.getElementById('lcdZoomSelect').value = '3';
  } else {
    lcdConfig.monoColor = null;
    lcdConfig.bgColor = '#060a14';
    document.getElementById('lcdZoomSelect').value = (w >= 320) ? '1' : '2';
  }
  drawLcdPreview();
}

function updateLcdDims() {
  lcdConfig.w = Math.max(64, Math.min(800, Number(document.getElementById('lcdWInput').value) || 240));
  lcdConfig.h = Math.max(32, Math.min(480, Number(document.getElementById('lcdHInput').value) || 240));
  drawLcdPreview();
}

function drawLcdPreview() {
  const cvs = document.getElementById('lcdCanvas');
  if (!cvs) return;
  const zoom = Number(document.getElementById('lcdZoomSelect').value) || 2;
  const showGrid = document.getElementById('lcdGridSelect').value === '1';

  cvs.width = lcdConfig.w * zoom;
  cvs.height = lcdConfig.h * zoom;

  const ctx = cvs.getContext('2d');
  ctx.save();
  ctx.scale(zoom, zoom);

  // Фон экрана
  ctx.fillStyle = lcdConfig.bgColor;
  ctx.fillRect(0, 0, lcdConfig.w, lcdConfig.h);

  // Пиксельная / координатная сетка (шаг 16 px)
  if (showGrid) {
    ctx.strokeStyle = 'rgba(148, 163, 184, 0.12)';
    ctx.lineWidth = 0.5;
    for (let x = 0; x <= lcdConfig.w; x += 16) {
      ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, lcdConfig.h); ctx.stroke();
    }
    for (let y = 0; y <= lcdConfig.h; y += 16) {
      ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(lcdConfig.w, y); ctx.stroke();
    }
  }

  // Отрисовка виджетов (имитация классического шрифта 6x8 Adafruit_GFX)
  for (const w of lcdWidgets) {
    const col = lcdConfig.monoColor ? lcdConfig.monoColor : w.color;
    ctx.fillStyle = col;
    ctx.strokeStyle = col;

    if (w.type === 'bar') {
      const bw = w.w || 120;
      const bh = Math.max(8, w.scale * 7);
      ctx.lineWidth = 1;
      ctx.strokeRect(w.x, w.y, bw, bh);
      const fillW = Math.round((bw - 4) * getWidgetNormRatio(w));
      if (fillW > 0) ctx.fillRect(w.x + 2, w.y + 2, fillW, bh - 4);
      w._boxW = bw; w._boxH = bh;
    } else if (w.type === 'icon') {
      const hasFault = lastDiagSnapshot && lastDiagSnapshot.bestClass > 0;
      const iconCol = lcdConfig.monoColor ? lcdConfig.monoColor : (hasFault ? '#ef4444' : '#334155');
      ctx.strokeStyle = iconCol;
      ctx.fillStyle = iconCol;
      const iw = 28 * w.scale * 0.6;
      const ih = 14 * w.scale * 0.6;
      ctx.lineWidth = 1.5;
      ctx.strokeRect(w.x, w.y, iw, ih);
      ctx.font = `bold ${Math.round(7 * w.scale * 0.6)}px monospace`;
      ctx.textBaseline = 'top';
      ctx.fillText('CHECK', w.x + 3, w.y + 3);
      w._boxW = iw; w._boxH = ih;
    } else if (w.type === 'gauge') {
      const r = Math.max(22, w.scale * 16);
      const cx = w.x + r;
      const cy = w.y + r;
      const ratio = getWidgetNormRatio(w);

      // Дуга шкалы от 160° до 380° (220 градусов хода стрелки)
      const startAng = (160 * Math.PI) / 180;
      const endAng   = (380 * Math.PI) / 180;
      const curAng   = startAng + ratio * (endAng - startAng);

      // Фоновая дуга и риски
      ctx.strokeStyle = lcdConfig.monoColor ? lcdConfig.monoColor : '#334155';
      ctx.lineWidth = 2;
      ctx.beginPath();
      ctx.arc(cx, cy, r - 2, startAng, endAng);
      ctx.stroke();

      for (let t = 0; t <= 8; t++) {
        const a = startAng + (t / 8) * (endAng - startAng);
        const rIn = (t % 2 === 0) ? (r - 7) : (r - 5);
        ctx.beginPath();
        ctx.moveTo(cx + Math.cos(a) * rIn, cy + Math.sin(a) * rIn);
        ctx.lineTo(cx + Math.cos(a) * (r - 2), cy + Math.sin(a) * (r - 2));
        ctx.stroke();
      }

      // Активная дуга до текущего значения
      ctx.strokeStyle = col;
      ctx.lineWidth = 2.5;
      ctx.beginPath();
      ctx.arc(cx, cy, r - 2, startAng, curAng);
      ctx.stroke();

      // Живая стрелка и центральная ось
      ctx.strokeStyle = lcdConfig.monoColor ? lcdConfig.monoColor : '#ef4444';
      ctx.lineWidth = 2;
      ctx.beginPath();
      ctx.moveTo(cx, cy);
      ctx.lineTo(cx + Math.cos(curAng) * (r - 6), cy + Math.sin(curAng) * (r - 6));
      ctx.stroke();

      ctx.fillStyle = col;
      ctx.beginPath();
      ctx.arc(cx, cy, 3, 0, Math.PI * 2);
      ctx.fill();

      // Подпись снизу циферблата
      ctx.font = `bold ${Math.max(8, w.scale * 4)}px monospace`;
      ctx.textAlign = 'center';
      ctx.textBaseline = 'top';
      ctx.fillText(w.text || w.src.toUpperCase(), cx, cy + r * 0.42);
      ctx.textAlign = 'left';

      w._boxW = r * 2;
      w._boxH = r * 2;
    } else {
      const str = getWidgetDisplayValue(w);
      const fontPx = w.scale * 8;
      ctx.font = `bold ${fontPx}px monospace`;
      ctx.textBaseline = 'top';
      ctx.fillText(str, w.x, w.y);
      w._boxW = Math.max(20, str.length * w.scale * 6);
      w._boxH = fontPx;
    }

    // Рамка выделения активного виджета
    if (w.id === selectedWidgetId) {
      ctx.strokeStyle = '#facc15';
      ctx.lineWidth = 0.8;
      ctx.setLineDash([2, 2]);
      ctx.strokeRect(w.x - 2, w.y - 2, (w._boxW || 40) + 4, (w._boxH || 12) + 4);
      ctx.setLineDash([]);
    }
  }

  ctx.restore();
}

function renderWidgetList() {
  const box = document.getElementById('widgetListBox');
  if (!box) return;
  box.innerHTML = lcdWidgets.map(w => {
    const sel = (w.id === selectedWidgetId) ? 'selected' : '';
    const title = (w.type === 'text') ? `Текст: "${w.text}"` : `${w.type.toUpperCase()}: ${w.src} (${w.x}, ${w.y})`;
    return `<div class="w-item ${sel}" onclick="selectLcdWidget(${w.id})"><span>${title}</span><span>${w.scale}x</span></div>`;
  }).join('');
}

function selectLcdWidget(id) {
  selectedWidgetId = id;
  const w = lcdWidgets.find(item => item.id === id);
  if (w) {
    document.getElementById('wSourceSelect').value = w.src;
    document.getElementById('wTextInput').value = w.text;
    document.getElementById('wXInput').value = w.x;
    document.getElementById('wYInput').value = w.y;
    document.getElementById('wScaleInput').value = w.scale;
    document.getElementById('wColorInput').value = w.color;
  }
  renderWidgetList();
  drawLcdPreview();
}

function updateSelectedWidget() {
  const w = lcdWidgets.find(item => item.id === selectedWidgetId);
  if (!w) return;
  w.src = document.getElementById('wSourceSelect').value;
  w.text = document.getElementById('wTextInput').value;
  w.x = Number(document.getElementById('wXInput').value) || 0;
  w.y = Number(document.getElementById('wYInput').value) || 0;
  w.scale = Math.max(1, Math.min(6, Number(document.getElementById('wScaleInput').value) || 1));
  w.color = document.getElementById('wColorInput').value;
  renderWidgetList();
  drawLcdPreview();
}

function addLcdWidget(type) {
  const nextId = lcdWidgets.reduce((m, w) => Math.max(m, w.id), 0) + 1;
  const offset = (nextId % 6) * 8;
  const newW = {
    id: nextId,
    type,
    src: (type === 'gauge') ? 'rpm' : 'speed',
    text: (type === 'text') ? 'LABEL' : (type === 'gauge' ? 'RPM' : ''),
    x: 12 + offset,
    y: 18 + offset,
    scale: (type === 'gauge') ? 2 : 2,
    color: '#38bdf8',
    w: 120,
    h: 16
  };
  lcdWidgets.push(newW);
  selectLcdWidget(nextId);
}

function deleteSelectedWidget() {
  lcdWidgets = lcdWidgets.filter(w => w.id !== selectedWidgetId);
  selectedWidgetId = lcdWidgets.length ? lcdWidgets[0].id : null;
  renderWidgetList();
  drawLcdPreview();
}

function rgb888To565(hex) {
  const r = parseInt(hex.slice(1, 3), 16);
  const g = parseInt(hex.slice(3, 5), 16);
  const b = parseInt(hex.slice(5, 7), 16);
  const rgb565 = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
  return '0x' + rgb565.toString(16).toUpperCase().padStart(4, '0');
}

function generateLcdCppCode() {
  const target = document.getElementById('cppTargetSelect').value;
  const bg565 = rgb888To565(lcdConfig.bgColor);
  const lines = [
    `// Сгенерировано в ECU RF-Bridge LCD Designer (${lcdConfig.w}x${lcdConfig.h})`,
    `// Платформа: ${document.getElementById('cppTargetSelect').selectedOptions[0].text}`
  ];

  if (target === 'stm32_hal') {
    lines.push(`void DrawTripScreen_STM32(void) {`);
    lines.push(`    LCD_FillScreen(${bg565});`);
    for (const w of lcdWidgets) {
      const c565 = lcdConfig.monoColor ? '0xFFFF' : rgb888To565(w.color);
      if (w.type === 'bar') {
        const bh = Math.max(8, w.scale * 7);
        lines.push(`    // Шкала: ${w.src}`);
        lines.push(`    LCD_DrawRect(${w.x}, ${w.y}, ${w.w || 120}, ${bh}, ${c565});`);
        lines.push(`    LCD_FillRect(${w.x + 2}, ${w.y + 2}, (uint16_t)((${(w.w || 120) - 4}) * ratio_${w.src}), ${bh - 4}, ${c565});`);
      } else if (w.type === 'gauge') {
        const r = Math.max(22, w.scale * 16);
        const cx = w.x + r, cy = w.y + r;
        lines.push(`    // Стрелочный прибор: ${w.src}`);
        lines.push(`    LCD_DrawCircle(${cx}, ${cy}, ${r - 2}, ${c565});`);
        lines.push(`    float ang_${w.id} = 2.7925f + ratio_${w.src} * 3.8397f;`);
        lines.push(`    LCD_DrawLine(${cx}, ${cy}, ${cx} + (int)(cosf(ang_${w.id}) * ${r - 6}), ${cy} + (int)(sinf(ang_${w.id}) * ${r - 6}), 0xF800);`);
      } else if (w.type === 'icon') {
        lines.push(`    LCD_DrawRect(${w.x}, ${w.y}, ${Math.round(28 * w.scale * 0.6)}, ${Math.round(14 * w.scale * 0.6)}, hasFault ? 0xF800 : 0x3186);`);
      } else {
        lines.push(`    LCD_DrawString(${w.x}, ${w.y}, "${getWidgetDisplayValue(w)}", ${w.scale}, ${c565}, ${bg565});`);
      }
    }
    lines.push(`}`);
  } else if (target === 'u8g2') {
    lines.push(`void drawTripScreen_U8g2(U8G2 &u8g2) {`);
    lines.push(`    u8g2.clearBuffer();`);
    for (const w of lcdWidgets) {
      const fontName = (w.scale >= 3) ? 'u8g2_font_logisoso18_tf' : (w.scale === 2 ? 'u8g2_font_7x14B_tf' : 'u8g2_font_6x10_tf');
      if (w.type === 'bar') {
        const bh = Math.max(8, w.scale * 7);
        lines.push(`    u8g2.drawFrame(${w.x}, ${w.y}, ${w.w || 120}, ${bh});`);
        lines.push(`    u8g2.drawBox(${w.x + 2}, ${w.y + 2}, (int)((${(w.w || 120) - 4}) * ratio_${w.src}), ${bh - 4});`);
      } else if (w.type === 'gauge') {
        const r = Math.max(22, w.scale * 16);
        const cx = w.x + r, cy = w.y + r;
        lines.push(`    u8g2.drawCircle(${cx}, ${cy}, ${r - 2}, U8G2_DRAW_UPPER_LEFT | U8G2_DRAW_UPPER_RIGHT);`);
        lines.push(`    float ang_${w.id} = 2.7925f + ratio_${w.src} * 3.8397f;`);
        lines.push(`    u8g2.drawLine(${cx}, ${cy}, ${cx} + cosf(ang_${w.id}) * ${r - 6}, ${cy} + sinf(ang_${w.id}) * ${r - 6});`);
      } else if (w.type === 'icon') {
        lines.push(`    u8g2.drawFrame(${w.x}, ${w.y}, ${Math.round(28 * w.scale * 0.6)}, ${Math.round(14 * w.scale * 0.6)});`);
      } else {
        lines.push(`    u8g2.setFont(${fontName});`);
        lines.push(`    u8g2.drawStr(${w.x}, ${w.y + w.scale * 8}, "${getWidgetDisplayValue(w)}");`);
      }
    }
    lines.push(`    u8g2.sendBuffer();`);
    lines.push(`}`);
  } else if (target === 'lvgl') {
    lines.push(`void createTripUI_LVGL(lv_obj_t *parent) {`);
    lines.push(`    lv_obj_set_style_bg_color(parent, lv_color_hex(0x${lcdConfig.bgColor.slice(1)}), 0);`);
    for (const w of lcdWidgets) {
      const hexCol = (lcdConfig.monoColor ? lcdConfig.monoColor : w.color).slice(1);
      if (w.type === 'bar') {
        lines.push(`    lv_obj_t *bar_${w.id} = lv_bar_create(parent);`);
        lines.push(`    lv_obj_set_pos(bar_${w.id}, ${w.x}, ${w.y});`);
        lines.push(`    lv_obj_set_size(bar_${w.id}, ${w.w || 120}, ${Math.max(8, w.scale * 7)});`);
      } else if (w.type === 'gauge') {
        const d = Math.max(22, w.scale * 16) * 2;
        lines.push(`    lv_obj_t *arc_${w.id} = lv_arc_create(parent);`);
        lines.push(`    lv_obj_set_pos(arc_${w.id}, ${w.x}, ${w.y});`);
        lines.push(`    lv_obj_set_size(arc_${w.id}, ${d}, ${d});`);
        lines.push(`    lv_arc_set_bg_angles(arc_${w.id}, 160, 20);`);
      } else {
        lines.push(`    lv_obj_t *lbl_${w.id} = lv_label_create(parent);`);
        lines.push(`    lv_obj_set_pos(lbl_${w.id}, ${w.x}, ${w.y});`);
        lines.push(`    lv_obj_set_style_text_color(lbl_${w.id}, lv_color_hex(0x${hexCol}), 0);`);
        lines.push(`    lv_label_set_text(lbl_${w.id}, "${getWidgetDisplayValue(w)}");`);
      }
    }
    lines.push(`}`);
  } else {
    // Arduino / ESP32 Adafruit_GFX / TFT_eSPI
    lines.push(`void drawTripScreen_GFX() {`);
    lines.push(`    tft.fillScreen(${bg565});`);
    for (const w of lcdWidgets) {
      const c565 = lcdConfig.monoColor ? '0xFFFF' : rgb888To565(w.color);
      if (w.type === 'bar') {
        const bh = Math.max(8, w.scale * 7);
        lines.push(`    tft.drawRect(${w.x}, ${w.y}, ${w.w || 120}, ${bh}, ${c565});`);
        lines.push(`    tft.fillRect(${w.x + 2}, ${w.y + 2}, (int)((${(w.w || 120) - 4}) * ratio_${w.src}), ${bh - 4}, ${c565});`);
      } else if (w.type === 'gauge') {
        const r = Math.max(22, w.scale * 16);
        const cx = w.x + r, cy = w.y + r;
        lines.push(`    tft.drawCircle(${cx}, ${cy}, ${r - 2}, ${c565});`);
        lines.push(`    float ang_${w.id} = 2.7925f + ratio_${w.src} * 3.8397f;`);
        lines.push(`    tft.drawLine(${cx}, ${cy}, ${cx} + cosf(ang_${w.id}) * ${r - 6}, ${cy} + sinf(ang_${w.id}) * ${r - 6}, 0xF800);`);
      } else if (w.type === 'icon') {
        lines.push(`    tft.drawRect(${w.x}, ${w.y}, ${Math.round(28 * w.scale * 0.6)}, ${Math.round(14 * w.scale * 0.6)}, ${c565});`);
      } else {
        lines.push(`    tft.setCursor(${w.x}, ${w.y});`);
        lines.push(`    tft.setTextSize(${w.scale});`);
        lines.push(`    tft.setTextColor(${c565}, ${bg565});`);
        lines.push(`    tft.print("${getWidgetDisplayValue(w)}");`);
      }
    }
    lines.push(`}`);
  }

  document.getElementById('lcdCppOutput').value = lines.join('\n');
}

function copyLcdCode() {
  const out = document.getElementById('lcdCppOutput');
  const btn = document.getElementById('copyCodeBtn');
  if (!out.value) generateLcdCppCode();
  out.select();
  navigator.clipboard?.writeText(out.value);
  btn.textContent = '✅ Скопировано!';
  setTimeout(() => { btn.textContent = '📋 Копировать'; }, 1800);
}

// Drag & Drop виджетов мышкой / пальцем по виртуальному экрану
window.addEventListener('DOMContentLoaded', () => {
  const cvs = document.getElementById('lcdCanvas');
  if (!cvs) return;

  const getLogicalCoords = (evt) => {
    const rect = cvs.getBoundingClientRect();
    const zoom = Number(document.getElementById('lcdZoomSelect').value) || 2;
    const clientX = evt.touches ? evt.touches[0].clientX : evt.clientX;
    const clientY = evt.touches ? evt.touches[0].clientY : evt.clientY;
    return {
      x: Math.round((clientX - rect.left) / zoom),
      y: Math.round((clientY - rect.top) / zoom)
    };
  };

  const onDown = (e) => {
    const pt = getLogicalCoords(e);
    for (let i = lcdWidgets.length - 1; i >= 0; i--) {
      const w = lcdWidgets[i];
      const bw = w._boxW || 50, bh = w._boxH || 16;
      if (pt.x >= w.x - 4 && pt.x <= w.x + bw + 4 && pt.y >= w.y - 4 && pt.y <= w.y + bh + 4) {
        draggingWidget = w;
        dragOffsetX = pt.x - w.x;
        dragOffsetY = pt.y - w.y;
        selectLcdWidget(w.id);
        break;
      }
    }
  };

  const onMove = (e) => {
    if (!draggingWidget) return;
    if (e.cancelable) e.preventDefault();
    const pt = getLogicalCoords(e);
    draggingWidget.x = Math.max(0, Math.min(lcdConfig.w - 8, Math.round((pt.x - dragOffsetX) / 2) * 2));
    draggingWidget.y = Math.max(0, Math.min(lcdConfig.h - 8, Math.round((pt.y - dragOffsetY) / 2) * 2));
    document.getElementById('wXInput').value = draggingWidget.x;
    document.getElementById('wYInput').value = draggingWidget.y;
    drawLcdPreview();
  };

  const onUp = () => {
    if (draggingWidget) {
      draggingWidget = null;
      renderWidgetList();
    }
  };

  cvs.addEventListener('mousedown', onDown);
  window.addEventListener('mousemove', onMove);
  window.addEventListener('mouseup', onUp);
  cvs.addEventListener('touchstart', onDown, { passive: false });
  window.addEventListener('touchmove', onMove, { passive: false });
  window.addEventListener('touchend', onUp);

  renderWidgetList();
  drawLcdPreview();
});

setInterval(pollApi, 600);
pollApi();
</script>
</body>
</html>
)rawliteral";
