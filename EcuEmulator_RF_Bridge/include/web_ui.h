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

  </style>
</head>
<body>
<div class="wrap">
  <h1>
    <span>🧠 TinyML Автодиагностика ЭБУ</span>
    <span id="linkState" class="sub">Ожидание STM32...</span>
  </h1>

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
      <span style="font-weight:700; font-size:14px;">⚙️ OTA-обновление нейросети (LittleFS)</span>
      <span id="modelSrcBadge" class="sub">Модель: —</span>
    </div>
    <div class="ota-row">
      <input type="file" id="modelFileInput" accept=".bin">
      <button type="button" onclick="uploadModel()">Загрузить model.bin по Wi-Fi</button>
      <span id="otaStatus" class="sub"></span>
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

const CH_META = {
  rpm:    { color: '#38bdf8', min: 500, max: 4000, label: 'RPM' },
  load:   { color: '#22c55e', min: 0,   max: 100,  label: 'Load' },
  mapKpa: { color: '#f59e0b', min: 15,  max: 110,  label: 'MAP' },
  stft1:  { color: '#f472b6', min: -30, max: 30,   label: 'STFT' }
};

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
    document.getElementById('linkState').textContent = d.hasLink ? '● STM32 ONLINE' : '○ Опрос STM32...';
    document.getElementById('modelSrcBadge').textContent = `Модель: ${d.modelSrc}`;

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

setInterval(pollApi, 600);
pollApi();
</script>
</body>
</html>
)rawliteral";
