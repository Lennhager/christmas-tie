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
const state = {
  song: 0, volume: 20, maxVolume: 50, brightness: 24, pattern: 1, on: true,
  noseJudges: false, verdict: 0, playAll: false, colour: 'ff3c00', trick: 0,
};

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
      // Several short commands fit in one packet, which keeps the piano quick.
      let text = '';
      for (const [key, next] of waiting) {
        if (text && text.length + next.length >= 20) break;
        text += next + '\n';
        waiting.delete(key);
      }
      const data = new TextEncoder().encode(text);
      const isLive = text.startsWith('k') && rx.properties?.writeWithoutResponse;
      await (isLive ? rx.writeValueWithoutResponse(data) : rx.writeValueWithResponse(data));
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
  const match = line.slice(line.lastIndexOf('@') + 1).match(/^(songs|patterns|state|more):(.+)$/);
  if (!match || !line.includes('@')) return;
  const [, kind, text] = match;
  if (kind === 'songs') {
    songs = text.split('|');
    buildSongs();
  } else if (kind === 'patterns') {
    patterns = text.split('|');
    buildPatterns();
  } else if (kind === 'more') {
    const [noseJudges, verdict, playAll, colour, trick] = text.split(',');
    if (!/^[0-9a-f]{6}$/.test(colour)) return;
    Object.assign(state, {
      noseJudges: noseJudges === '1', verdict: Number(verdict), playAll: playAll === '1', colour,
    });
    if (state.trick !== Number(trick)) trickStart = performance.now();
    state.trick = Number(trick) || 0;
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
  const chosen = $('finalSong').selectedIndex;
  $('finalSong').replaceChildren(...songs.map((name) => new Option(name)));
  $('finalSong').selectedIndex = chosen < 0 ? 1 : chosen;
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
  sparkle: 'linear-gradient(90deg,#4a2c0a,#fff 20%,#4a2c0a 40%,#ffc766 70%,#4a2c0a)',
  candy: 'repeating-linear-gradient(115deg,#f22 0 9px,#f6ebe2 9px 18px)',
  chase: 'linear-gradient(90deg,#f33 20%,#222 20% 27%,#3c4 27% 46%,#222 46% 54%,#fb2 54% 73%,#222 73% 80%,#48f 80%)',
  rainbow: 'linear-gradient(90deg,#f33,#fb2,#3c4,#2bd,#54f,#e3a,#f33)',
  aurora: 'linear-gradient(90deg,#0d5,#1ba,#73e,#0d5)',
  fire: 'linear-gradient(90deg,#a10,#f60,#fd3,#f60,#a10)',
  fireflies: 'radial-gradient(circle at 25%,#cf3 0 12%,transparent 30%),radial-gradient(circle at 72%,#cf3 0 12%,transparent 30%),#0a1a16',
  ripple: 'radial-gradient(circle,#4cf,#136 35%,#e4a 60%,#123)',
  fireworks: 'radial-gradient(circle,#fff,#f5a 25%,#124 60%)',
  mix: 'linear-gradient(90deg,#f33 16%,#dfeaff 16% 33%,#0d5 33% 50%,#f60 50% 66%,#48f 66% 83%,#e3a 83%)',
};

function buildPatterns() {
  if (sameLabels($('patterns'), patterns)) return;
  buttons($('patterns'), patterns, (number) => {
    send('pattern', `l${number}`);
    if (!state.on) send('lights', 'o1');
  });
  patterns.forEach((name, i) => {
    const swatch = name === 'colour' ? 'var(--colour)' : SWATCHES[name] || '#999';
    $('patterns').children[i].style.setProperty('--swatch', swatch);
  });
}

const choose = (parent, onClick) => {
  [...parent.children].forEach((button, i) => { button.onclick = () => onClick(i); });
};
choose($('verdict'), (i) => send('verdict', `r${i}`));
choose($('noseJob'), (i) => send('noseJob', `m${i}`));
$('judge').onclick = () => send('song', state.trick ? 'x' : 'j');
$('countdown').onclick = () => send('song', state.trick ? 'x' : `d${$('finalSong').selectedIndex + 1}`);
$('playAll').onclick = () => send('song', state.playAll ? 'x' : 'a1');
$('colour').oninput = (event) => {
  movedAt.colour = performance.now();
  state.colour = event.target.value.slice(1);
  send('colour', `c${state.colour}`);
};

// Piano: C5 to E6. Sliding over the keys plays them too.
let keyCount = 0;
let lastKey = { midi: 0, time: -1e9 };
function playKey(button, midi) {
  send(`key${keyCount++}`, `k${midi}`); // its own kind, so no note is skipped
  lastKey = { midi, time: performance.now() };
  button.classList.add('down');
  setTimeout(() => button.classList.remove('down'), 160);
}

function buildPiano() {
  const names = ['C', 'C sharp', 'D', 'D sharp', 'E', 'F', 'F sharp', 'G', 'G sharp', 'A', 'A sharp', 'B'];
  let whites = 0;
  for (let midi = 72; midi <= 88; midi++) {
    const name = names[midi % 12];
    const button = document.createElement('button');
    button.className = name.length > 1 ? 'black' : 'white';
    button.setAttribute('aria-label', `${name} ${midi < 84 ? 5 : 6}`);
    if (name.length > 1) button.style.left = `${whites * 10 - 3.3}%`;
    else whites++;
    button.onpointerdown = (event) => {
      button.releasePointerCapture?.(event.pointerId); // lets the finger slide to other keys
      playKey(button, midi);
    };
    button.onpointerenter = (event) => { if (event.buttons) playKey(button, midi); };
    button.onclick = (event) => { if (event.detail === 0) playKey(button, midi); }; // keyboard
    $('piano').append(button);
  }
}

$('nose').onclick = () => (rx ? send('song', 'n') : showNote('Connect to the tie first.'));
$('lights').onclick = () => send('lights', state.on ? 'o0' : 'o1');

// While a slider is being moved, the tie's reports are a step behind. Ignore them until
// shortly after the last movement, or the slider would jump back.
const movedAt = { volume: -1e9, brightness: -1e9, colour: -1e9 };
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
    button.lastChild.textContent = playing ? '■' : '▶';
  });
  [...$('patterns').children].forEach((button, i) => {
    button.setAttribute('aria-pressed', state.on && state.pattern === i + 1);
  });
  $('lights').textContent = state.on ? 'On' : 'Off';
  $('lights').setAttribute('aria-pressed', state.on);
  const press = (parent, chosen) => [...$(parent).children].forEach((button, i) => {
    button.setAttribute('aria-pressed', i === chosen);
  });
  press('verdict', state.verdict);
  press('noseJob', state.noseJudges ? 1 : 0);
  $('playAll').setAttribute('aria-pressed', state.playAll);
  $('judge').textContent = { 3: 'Scanning…', 4: 'Nice!', 5: 'Naughty!' }[state.trick] || 'Start';
  $('countdown').textContent = state.trick === 6 ? 'Stop' : 'Start';
  $('patterns').style.setProperty('--colour', `#${state.colour}`);
  $('colourRow').hidden = patterns[state.pattern - 1] !== 'colour';
  if (performance.now() - movedAt.colour > 800) $('colour').value = `#${state.colour}`;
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

let trickStart = 0;
const OFF = [0, 0, 30, 0];
const turn = 2 * Math.PI;
const fraction = (n) => n - Math.floor(n);
const random = (n) => fraction(Math.sin(n * 127.1) * 43758.5453); // 0-1, the same for the same n
const closeness = (distance, width) => Math.max(0, 1 - Math.abs(distance) / width);
const distanceTo = (i, x, y) => Math.hypot((LEDS[i][0] - x) * 0.6, LEDS[i][1] - y);

function hexToHsl(hex) {
  const [r, g, b] = [0, 2, 4].map((at) => parseInt(hex.slice(at, at + 2), 16) / 255);
  const high = Math.max(r, g, b), low = Math.min(r, g, b), range = high - low;
  const light = (high + low) / 2;
  if (!range) return [0, 0, light * 100];
  const hue = high === r ? (g - b) / range + 6 : high === g ? (b - r) / range + 2 : (r - g) / range + 4;
  return [(hue * 60) % 360, (range / (1 - Math.abs(2 * light - 1))) * 100, light * 100];
}

function fireworksColour(i, t) {
  let best = [225, 90, 45, 0.12];
  for (let k = 0; k < 3; k++) {
    const cycle = t / 2300 + k / 3;
    const seed = Math.floor(cycle) * 7 + k;
    const age = fraction(cycle);
    const x = 15 + 70 * random(seed), top = 8 + 47 * random(seed + 0.3);
    let level, hue = random(seed + 0.6) * 360, light = 62;
    if (age < 0.33) {
      const left = 1 - age / 0.33;
      level = closeness(distanceTo(i, x, top + (108 - top) * left * left), 13);
      [hue, light] = [38, 70];
    } else {
      const left = 1 - (age - 0.33) / 0.67;
      level = closeness(distanceTo(i, x, top) - 52 * (1 - left * left), 17) * left;
    }
    if (level > best[3]) best = [hue, 100, light, level];
  }
  return best;
}

// e = milliseconds since the trick started. Numbers as in Trick in src/leds.h.
function trickColour(i, e, t) {
  const [, y] = LEDS[i];
  const star = i === 0;
  switch (state.trick) {
    case 1: { // start-up
      const behind = (e * 165) / 1700 - y;
      return behind < 0 ? OFF : [36, 100, behind < 20 ? 85 : 60, 1 - 0.6 * Math.min(1, behind / 35)];
    }
    case 2: return [213, 100, 58, closeness(y - 120 + (e * 150) / 900, 28)];
    case 3: {
      if (e > 3000) return star ? [40, 70, 80, 0.9] : OFF;
      const s = e / 1000;
      const sweeps = 0.9 * s + 0.28 * s * s;
      const beam = 50 - 50 * Math.cos(turn * sweeps);
      return [Math.floor(sweeps * 2) % 2 ? 110 : 6, 100, 55, closeness(y - beam, 24)];
    }
    case 4: {
      if (100 - y > (e * 115) / 600) return OFF;
      const spark = random(i * 13 + Math.floor(t / 240)) > 0.85;
      return star || spark ? [45, 100, 65, 1] : [125, 100, 48, 0.75 + 0.2 * Math.sin(t / 200 + i)];
    }
    case 5: return [2, 100, 50, e < 3300 ? 0.55 - 0.45 * Math.cos((turn * e) / 1100) : 0.25];
    case 6: {
      const left = Math.max(0, 1 - e / 10000);
      if (i >= Math.ceil(left * LEDS.length)) return OFF;
      return [star ? 40 : left * 130, 100, star ? 80 : 55, 1 - 0.6 * ((e % 1000) / 1000)];
    }
    default: return fireworksColour(i, t);
  }
}

// Hue, saturation, lightness and strength (0-1). Roughly what the tie shows, not a live copy.
function ledColour(i, t) {
  const [x, y] = LEDS[i];
  const star = i === 0;
  if (state.trick) return trickColour(i, performance.now() - trickStart, t);
  if (!state.on) return OFF;
  const sinceKey = performance.now() - lastKey.time;
  if (!state.song && sinceKey < 1200) {
    const height = 90 - ((lastKey.midi - 72) / 16) * 75;
    return [BULBS[i % 4], 100, 62, !star && Math.abs(y - height) < 18 ? 1 - 0.7 * (sinceKey / 1200) : 0.15];
  }
  if (state.song > songs.length) return [(x + 2 * y - t / 3 + 1e6) % 360, 100, 60, 0.9];
  if (state.song) {
    const beat = t / 350;
    const height = 50 + 45 * Math.sin(Math.floor(beat) * 2.4);
    const hit = star ? Math.floor(beat) % 4 === 0 : Math.abs(y - height) < 20;
    return [star ? 40 : BULBS[i % 4], 100, 62, hit ? 1 - 0.7 * (beat % 1) : 0.2];
  }
  let name = patterns[state.pattern - 1];
  if (name === 'mix') name = patterns[Math.floor(t / 20000) % Math.max(1, patterns.indexOf('colour'))];
  switch (name) {
    case 'sparkle': {
      const lit = random(i * 31 + Math.floor(t / 300)) > 0.86;
      return [40, 100, lit ? 82 : 52, lit ? 1 - 0.7 * fraction(t / 300) : 0.2];
    }
    case 'candy': return Math.sin(((y * 4 + x * 2 - t / 12) / 256) * turn) > 0 ? [30, 25, 92, 0.85] : [0, 100, 52, 1];
    case 'chase': return [star ? 40 : BULBS[i % 4], 100, 60, (i + Math.floor(t / 420)) % 3 ? 0.18 : 1];
    case 'rainbow': return [((Math.atan2(y - 52, (x - 50) * 0.6) / turn + t / 3600 + 1) * 360) % 360, 100, 58, 0.9];
    case 'aurora': {
      if (star) return [200, 30, 85, 0.5];
      const light = 0.5 + 0.5 * Math.sin(t / 1500 + x / 13 - y / 40);
      return [195 + 75 * Math.sin(t / 3300 + x / 22 + y / 60), 85, 58, 0.12 + 0.88 * light * light];
    }
    case 'fire': {
      const heat = (y / 100) * 0.7 + 0.22 + 0.22 * Math.sin(t / 90 + i * 7) * Math.sin(t / 143 + i * 3);
      return [4 + 38 * heat, 100, 40 + 22 * heat, Math.min(1, heat)];
    }
    case 'fireflies': {
      let level = 0;
      for (let n = 0; n < 5; n++) {
        const near = closeness(distanceTo(i, 50 + 45 * Math.sin(t / 2900 + n * 2.1), 50 + 45 * Math.sin(t / 2300 + n * 4.4)), 17);
        level = Math.max(level, near * Math.max(0, Math.sin(t / 900 + n * 1.7)));
      }
      return [72, 100, 58, Math.max(0.05, level)];
    }
    case 'ripple': {
      let best = [220, 90, 45, 0.15];
      for (let k = 0; k < 3; k++) {
        const cycle = t / 2600 + k / 3;
        const seed = Math.floor(cycle) * 5 + k;
        const life = fraction(cycle);
        const level = closeness(distanceTo(i, random(seed) * 100, random(seed + 0.4) * 100) - life * 115, 16) * (1 - life);
        if (level > best[3]) best = [random(seed + 0.7) * 360, 100, 60, level];
      }
      return best;
    }
    case 'fireworks': return fireworksColour(i, t);
    case 'colour': return [...hexToHsl(state.colour), 0.8 + 0.2 * Math.sin(t / 570 + i)];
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
    const [h, sat, l, level] = ledColour(i, t);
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
buildPiano();
render();
requestAnimationFrame(frame);
if (!navigator.bluetooth) showUnsupported();
if ('serviceWorker' in navigator) {
  navigator.serviceWorker.register('sw.js').catch((error) => console.warn('No offline mode:', error));
}
