// Remote for the light-up Christmas tie. Talks to the tie over Bluetooth LE with the same
// text commands as the serial monitor (see src/main.cpp in the tie project). The tie answers
// with lines; the ones for this page start with "@".
'use strict';

const UART = '6e400001-b5a3-f393-e0a9-e50e24dcca9e';
const UART_RX = '6e400002-b5a3-f393-e0a9-e50e24dcca9e'; // phone to tie
const UART_TX = '6e400003-b5a3-f393-e0a9-e50e24dcca9e'; // tie to phone

const $ = (id) => document.getElementById(id);

// Shown until the tie has sent its own lists.
let songs = ['Jingle Bells', 'We Wish You a Merry Christmas'];
let patterns = ['twinkle', 'snow', 'wave', 'calm'];
const state = { song: 0, volume: 20, maxVolume: 50, brightness: 24, pattern: 1, on: true };

// ---------------------------------------------------------------- Bluetooth

let device = null;
let rx = null; // set only while connected
let connecting = false;
let wantConnection = false;
let gotState = false;

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

// Only one Bluetooth write may run at a time. A newer command of the same kind replaces one
// that is still waiting, so dragging a slider never builds up a queue.
const waiting = new Map();
let sending = false;

async function send(kind, command) {
  if (!rx) return;
  waiting.set(kind, command);
  if (sending) return;
  sending = true;
  try {
    while (rx && waiting.size) {
      const [key, text] = waiting.entries().next().value;
      waiting.delete(key);
      await rx.writeValueWithResponse(new TextEncoder().encode(text + '\n'));
    }
  } catch (error) {
    console.warn('Send failed:', error);
    waiting.clear();
  } finally {
    sending = false;
  }
}

let received = '';
const decoder = new TextDecoder();

function onData(event) {
  received += decoder.decode(event.target.value, { stream: true });
  const lines = received.split('\n');
  received = lines.pop();
  lines.forEach(onLine);
}

function onLine(line) {
  // If a packet was lost, the rest of an old line can sit in front of the new one.
  const match = line.slice(line.lastIndexOf('@') + 1).match(/^(songs|patterns|state):(.+)$/);
  if (!match || !line.includes('@')) return;
  const [, kind, text] = match;
  if (kind === 'songs') {
    songs = text.split('|');
    buildSongs();
  } else if (kind === 'patterns') {
    patterns = text.split('|');
    buildPatterns();
  } else {
    const n = text.split(',').map(Number);
    if (n.length !== 6 || n.some(Number.isNaN)) return;
    [state.song, state.volume, state.maxVolume, state.brightness, state.pattern] = n;
    state.on = n[5] === 1;
    gotState = true;
  }
  render();
}

async function openConnection() {
  const server = await device.gatt.connect();
  const service = await server.getPrimaryService(UART);
  const tx = await service.getCharacteristic(UART_TX);
  const writer = await service.getCharacteristic(UART_RX);
  tx.addEventListener('characteristicvaluechanged', onData);
  await tx.startNotifications();
  received = '';
  waiting.clear();
  gotState = false;
  rx = writer;
  send('info', 's');
  setTimeout(() => {
    if (rx === writer && !gotState) {
      showNote('Connected, but the tie does not answer as expected. Does it have the latest firmware?');
    }
  }, 4000);
}

// Tries for about a minute, for example after walking out of range.
async function keepConnecting(attempts) {
  if (connecting || rx || !device) return;
  connecting = true;
  wantConnection = true;
  showNote('');
  render();
  for (let i = 0; i < attempts && wantConnection && !rx; i++) {
    try {
      if (i) await sleep(Math.min(1000 * i, 5000));
      if (wantConnection) await openConnection();
    } catch (error) {
      console.warn('Connection failed:', error);
      device.gatt.disconnect();
    }
  }
  connecting = false;
  if (!wantConnection && rx) disconnect();
  if (wantConnection && !rx) {
    showNote('Could not reach the tie. Check that it is on and that no other phone is connected to it.');
  }
  render();
}

function onDisconnected() {
  rx = null;
  waiting.clear();
  render();
  if (wantConnection) keepConnecting(15);
}

function disconnect() {
  wantConnection = false;
  rx = null;
  device.gatt.disconnect();
  render();
}

async function chooseTie() {
  if (!navigator.bluetooth) return showUnsupported();
  showNote('');
  try {
    const chosen = await navigator.bluetooth.requestDevice({ filters: [{ services: [UART] }] });
    if (chosen !== device) {
      device = chosen;
      device.addEventListener('gattserverdisconnected', onDisconnected);
    }
  } catch (error) {
    // NotFoundError also covers closing the list without choosing.
    if (error.name !== 'NotFoundError') showNote(`Bluetooth is not available: ${error.message}`);
    return;
  }
  keepConnecting(4);
}

$('connect').onclick = () => (rx || connecting ? disconnect() : chooseTie());

document.addEventListener('visibilitychange', () => {
  if (!document.hidden && wantConnection) keepConnecting(15);
});
// The tie reports changes by itself. This catches a report that got lost.
setInterval(() => { if (!document.hidden) send('info', 's'); }, 10000);

// ---------------------------------------------------------------- Controls

function showNote(text) {
  $('note').textContent = text;
  $('note').hidden = !text;
}

function showUnsupported() {
  showNote('This browser cannot use Bluetooth. Open the page in Chrome on an Android phone.');
}

// Builds buttons once per list, so that updates never replace a button being pressed.
function buttons(parent, items, onClick) {
  parent.replaceChildren(...items.map((text, i) => {
    const button = document.createElement('button');
    const name = document.createElement('span');
    name.textContent = text;
    button.append(name);
    button.onclick = () => onClick(i + 1);
    return button;
  }));
}

function sameLabels(parent, items) {
  return [...parent.children].map((b) => b.firstChild.textContent).join('|') === items.join('|');
}

function buildSongs() {
  const labels = [...songs, 'Party mode'];
  if (sameLabels($('songs'), labels)) return;
  buttons($('songs'), labels, (number) => {
    if (state.song === number) return send('song', 'x');
    send('song', number > songs.length ? 'p' : String(number));
  });
  for (const button of $('songs').children) button.append(document.createElement('span'));
}

const SWATCHES = {
  twinkle: 'linear-gradient(90deg,#f33 25%,#3c4 25% 50%,#fb2 50% 75%,#48f 75%)',
  snow: 'linear-gradient(90deg,#2456a8,#dfeaff,#2456a8)',
  wave: 'linear-gradient(90deg,#f22,#fb2,#2c4,#36f)',
  calm: 'linear-gradient(90deg,#b06018,#ffb964,#b06018)',
};

function buildPatterns() {
  if (sameLabels($('patterns'), patterns)) return;
  buttons($('patterns'), patterns, (number) => {
    send('pattern', `l${number}`);
    if (!state.on) send('lights', 'o1');
  });
  patterns.forEach((name, i) => {
    $('patterns').children[i].style.setProperty('--swatch', SWATCHES[name] || '#999');
  });
}

$('nose').onclick = () => (rx ? send('song', 'n') : showNote('Connect to the tie first.'));
$('lights').onclick = () => send('lights', state.on ? 'o0' : 'o1');

// While a slider is being moved, the tie's reports are a step behind. Ignore them until
// shortly after the last movement, or the slider would jump back.
const movedAt = { volume: -1e9, brightness: -1e9 };
for (const [id, letter] of [['volume', 'v'], ['brightness', 'b']]) {
  $(id).oninput = (event) => {
    movedAt[id] = performance.now();
    send(id, letter + event.target.value);
    renderSlider(id);
    setTimeout(render, 900);
  };
}

function renderSlider(id) {
  const slider = $(id);
  if (performance.now() - movedAt[id] > 800) slider.value = state[id];
  $(`${id}Text`).textContent = `${Math.round((slider.value / slider.max) * 100)} %`;
}

function render() {
  const connected = rx !== null;
  $('status').textContent = connected ? 'Connected' : connecting ? 'Connecting…' : 'Not connected';
  $('connect').textContent = connected ? 'Disconnect' : connecting ? 'Cancel' : 'Connect';
  $('controls').inert = !connected;

  [...$('songs').children].forEach((button, i) => {
    const playing = state.song === i + 1;
    button.setAttribute('aria-pressed', playing);
    button.lastChild.textContent = playing ? 'Stop' : 'Play';
  });
  [...$('patterns').children].forEach((button, i) => {
    button.setAttribute('aria-pressed', state.on && state.pattern === i + 1);
  });
  $('lights').textContent = state.on ? 'On' : 'Off';
  $('lights').setAttribute('aria-pressed', state.on);
  $('volume').max = state.maxVolume;
  renderSlider('volume');
  renderSlider('brightness');
}

// ---------------------------------------------------------------- Picture of the tie

// x, y of each LED, from LED_MAP in src/leds.cpp. The first one is the star.
const LEDS = [[59,0],[40,10],[74,16],[89,20],[29,22],[87,28],[47,29],[15,34],[73,36],[28,40],
  [10,47],[42,47],[68,46],[100,54],[41,54],[16,59],[35,65],[59,62],[94,64],[77,68],
  [34,73],[6,80],[0,88],[33,90],[61,85],[70,80],[94,82],[87,90],[71,97],[33,100]];
const BULBS = [0, 120, 42, 225]; // hues: red, green, yellow, blue
const twinkles = LEDS.map(() => ({ start: -1e9, period: 1, hue: Math.random() * 360 }));

// Hue, saturation, lightness and strength (0-1). Roughly what the tie shows, not a live copy.
function ledColour(i, t) {
  const [x, y] = LEDS[i];
  const star = i === 0;
  if (state.song > songs.length) return [(x + 2 * y - t / 3 + 1e6) % 360, 100, 60, 0.9];
  if (state.song) {
    const beat = t / 350;
    const height = 50 + 45 * Math.sin(Math.floor(beat) * 2.4);
    const hit = star ? Math.floor(beat) % 4 === 0 : Math.abs(y - height) < 20;
    return [star ? 40 : BULBS[i % 4], 100, 62, hit ? 1 - 0.7 * (beat % 1) : 0.2];
  }
  switch (patterns[state.pattern - 1]) {
    case 'snow': {
      const flake = (t / 30 + x * 2.7 - y + 1e4) % 60;
      return [212, 90, star ? 80 : 78, star ? 0.6 : 0.2 + 0.8 * Math.max(0, 1 - Math.abs(flake - 12) / 12)];
    }
    case 'wave': return [(y * 2.8 - t / 8.3 + 1e6) % 360, 100, 58, 0.85];
    case 'calm': return [34, 100, 66, star ? 0.65 + 0.35 * Math.sin(t / 480) : 0.6];
    default: {
      if (star) return [40, 100, 75, 0.5 + 0.5 * Math.max(0, Math.sin(t / 170) * Math.sin(t / 610))];
      const k = twinkles[i];
      if (t - k.start > k.period) {
        const first = k.start < 0;
        k.period = 2000 + Math.random() * 2500;
        k.start = first ? t - Math.random() * k.period : t;
        k.hue = (k.hue + 60 + Math.random() * 240) % 360;
      }
      return [k.hue, 100, 60, Math.sin(Math.PI * (t - k.start) / k.period) ** 2];
    }
  }
}

const canvas = $('leds');
const ctx = canvas.getContext('2d');

function drawLeds(t) {
  const ratio = Math.min(devicePixelRatio || 1, 2);
  const width = Math.round(canvas.clientWidth * ratio);
  if (canvas.width !== width) {
    canvas.width = width;
    canvas.height = Math.round(canvas.clientHeight * ratio);
  }
  const s = canvas.width / 200; // the drawing is 200 units wide, starting at x = 20
  ctx.clearRect(0, 0, canvas.width, canvas.height);
  LEDS.forEach(([x, y], i) => {
    const [h, sat, l, level] = state.on ? ledColour(i, t) : [0, 0, 30, 0];
    const cx = (120 + (x - 50) * 0.78 - 20) * s;
    const cy = (44 + y * 1.3) * s;
    const dot = (radius, fill) => {
      ctx.fillStyle = fill;
      ctx.beginPath();
      ctx.arc(cx, cy, radius * s, 0, 2 * Math.PI);
      ctx.fill();
    };
    const strength = level * (0.55 + 0.45 * Math.sqrt(state.brightness / 100));
    const glow = ctx.createRadialGradient(cx, cy, 0, cx, cy, 13 * s);
    glow.addColorStop(0, `hsla(${h},${sat}%,${l}%,${0.75 * strength})`);
    glow.addColorStop(1, `hsla(${h},${sat}%,${l}%,0)`);
    dot(13, glow);
    dot(3.4, '#4a4347');
    dot(3.4, `hsla(${h},${sat}%,${l + 12}%,${strength})`);
  });
}

const calmMotion = matchMedia('(prefers-reduced-motion: reduce)');
let lastFrame = 0;
function frame(t) {
  // 30 frames a second is plenty; with reduced motion, one still picture a second.
  if (t - lastFrame > (calmMotion.matches ? 1000 : 32)) {
    lastFrame = t;
    drawLeds(calmMotion.matches ? 1000 : t);
  }
  requestAnimationFrame(frame);
}

// ---------------------------------------------------------------- Start

buildSongs();
buildPatterns();
render();
requestAnimationFrame(frame);
if (!navigator.bluetooth) showUnsupported();
if ('serviceWorker' in navigator) {
  navigator.serviceWorker.register('sw.js').catch((error) => console.warn('No offline mode:', error));
}
