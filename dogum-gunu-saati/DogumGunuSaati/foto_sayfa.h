// Telefondan acilan ayar sayfasi (cihazin icinde saklanir): http://saat.local
// Sekmeler: Notlarim, Fotograflar, Gorunum, Mesajlar.
// Fotograf telefonda 320x240 boyutuna kirpilir ve ekranin anladigi bicime (RGB565) cevrilir.
#pragma once

const char FOTO_SAYFA[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="tr"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Saatim</title>
<style>
:root{--pembe:#f06292;--acik:#fde0ea;--ink:#3b1d2b;--bg:#fff4f7}
*{box-sizing:border-box}
body{margin:0;font:17px/1.5 system-ui,sans-serif;background:var(--bg);color:var(--ink)}
header{background:var(--pembe);color:#fff;padding:16px 16px 0;position:sticky;top:0;z-index:2}
header h1{margin:0 0 10px;font-size:24px}
nav{display:flex;gap:4px;overflow-x:auto}
nav button{flex:1;border:0;background:transparent;color:#fff;font-size:16px;font-weight:700;padding:10px 8px;border-radius:12px 12px 0 0;white-space:nowrap}
nav button.on{background:var(--bg);color:var(--ink)}
main{max-width:560px;margin:0 auto;padding:16px 16px 60px}
section{display:none}section.on{display:block}
h2{font-size:20px;margin:22px 0 8px}
p{margin:6px 0 12px}
.btn{display:block;width:100%;padding:14px;border:0;border-radius:14px;font-size:18px;font-weight:700;margin:10px 0;cursor:pointer;text-align:center}
.ana{background:var(--pembe);color:#fff}.ikinci{background:var(--acik);color:var(--ink)}
.btn:disabled{opacity:.5}
textarea,input[type=datetime-local]{width:100%;font:inherit;font-size:17px;padding:12px;border:2px solid #f8bbd0;border-radius:12px;background:#fff;color:var(--ink)}
textarea{min-height:90px}
label.k{display:flex;gap:10px;align-items:center;margin:10px 0;font-weight:600}
label.k input{width:22px;height:22px}
.kart{background:#fff;border-radius:14px;padding:12px 14px;margin:8px 0;display:flex;gap:10px;align-items:flex-start}
.kart div{flex:1}.kart small{display:block;color:#8a5a6e;font-size:14px}
.kart button{border:0;background:var(--acik);border-radius:10px;width:40px;height:40px;font-size:18px;flex:none}
canvas{width:100%;border-radius:12px;background:#222;display:block}
#onizle{touch-action:none}
.sira{display:flex;gap:8px}.sira .btn{flex:1}
.fotolar{display:grid;grid-template-columns:repeat(2,1fr);gap:10px}
.foto{position:relative}
.foto button{position:absolute;top:6px;right:6px;border:0;border-radius:50%;width:38px;height:38px;background:#fff;font-size:18px}
.secim{display:grid;grid-template-columns:repeat(auto-fill,minmax(96px,1fr));gap:8px}
.secim button{border:3px solid transparent;border-radius:14px;padding:10px 6px;font:inherit;font-size:15px;font-weight:600;background:#fff;color:var(--ink);min-height:48px}
.secim button.on{border-color:var(--pembe)}
.renkler{display:flex;justify-content:center;gap:3px;margin-bottom:6px}
.renkler i{width:16px;height:16px;border-radius:50%;border:1px solid #0002}
.durum{font-weight:700;min-height:1.5em}
input[type=file]{display:none}
#canli{position:sticky;top:104px;z-index:1;box-shadow:0 6px 20px #0002}
</style></head><body>
<header><h1>🐱 Saatim</h1>
<nav>
<button data-s="notlar" class="on">📝 Notlarım</button>
<button data-s="fotolar">📷 Fotoğraflar</button>
<button data-s="gorunum">🎨 Görünüm</button>
<button data-s="mesajlar">💌 Mesajlar</button>
</nav></header>
<main>

<section id="notlar" class="on">
<h2>Yeni not</h2>
<p>Kendine bir not ya da hatırlatma yaz. Emoji de kullanabilirsin (❤️ 🐱 ☕ ⭐ 🎂 🦋 🎄 …), ekran onu resim olarak çizer.</p>
<textarea id="notMetin" maxlength="300" placeholder="Örn: Kediye mama al 🐱"></textarea>
<label class="k"><input type="checkbox" id="hatirlatAc"> Belirli bir saatte ekranda hatırlat</label>
<input type="datetime-local" id="hatirlatZaman" hidden>
<button class="btn ana" id="notEkle">Notu ekle</button>
<p class="durum" id="notDurum"></p>
<h2>Notlarım</h2>
<div id="notListe"></div>
</section>

<section id="fotolar">
<h2>Fotoğraf ekle</h2>
<p>Kedinin ya da sevdiğin bir anın fotoğrafını seç. Kaydırarak ve büyütüp küçülterek hangi kısmının görüneceğini ayarla.</p>
<label class="btn ana" for="dosya">📷 Fotoğraf seç</label>
<input id="dosya" type="file" accept="image/*">
<div id="duzen" hidden>
<canvas id="onizle" width="320" height="240"></canvas>
<div class="sira">
<button class="btn ikinci" id="dondur">↻ Döndür</button>
<button class="btn ikinci" id="yakin">＋</button>
<button class="btn ikinci" id="uzak">－</button>
</div>
<button class="btn ana" id="gonder">💖 Saate gönder</button>
</div>
<p class="durum" id="fotoDurum"></p>
<h2>Saatteki fotoğraflar</h2>
<p id="fotoBilgi"></p>
<div class="fotolar" id="fotoListe"></div>
</section>

<section id="gorunum">
<canvas id="canli" width="320" height="240"></canvas>
<p style="font-size:14px;color:#8a5a6e">Önizleme yaklaşıktır. Seçtiğin anda saatin ekranı da değişir.</p>
<h2>Renk teması</h2><div class="secim" id="temaSec"></div>
<h2>Arka plan deseni</h2><div class="secim" id="desenSec"></div>
<h2>Saat yazı tipi</h2><div class="secim" id="sfontSec"></div>
<h2>Mesaj yazı tipi</h2><div class="secim" id="yfontSec"></div>
<h2>Ekranda ne görünsün?</h2><div class="secim" id="gosterSec"></div>
<h2>Ana ekran</h2><div class="secim" id="anaSec"></div>
</section>

<section id="mesajlar">
<h2 id="mesajBaslik">Gelen mesajlar</h2>
<div id="mesajListe"></div>
</section>

</main>
<script>
{
const $ = id => document.getElementById(id);
const esc = s => String(s).replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
const hex = n => '#' + Number(n).toString(16).padStart(6, '0');
const tarih = z => new Date(z * 1000).toLocaleString('tr-TR', { day: 'numeric', month: 'short', hour: '2-digit', minute: '2-digit' });
let V = null;

// Sekmeler
document.querySelectorAll('nav button').forEach(b => b.onclick = () => {
  document.querySelectorAll('nav button').forEach(x => x.classList.toggle('on', x === b));
  document.querySelectorAll('section').forEach(s => s.classList.toggle('on', s.id === b.dataset.s));
  if (b.dataset.s === 'gorunum') canliCiz();
});

async function yukle() {
  try { V = await (await fetch('/veri')).json(); } catch (e) { return; }
  notlariGoster(); mesajlariGoster(); fotolariGoster(); secimleriGoster();
}
async function gonderForm(url, veri) {
  const b = new URLSearchParams(veri);
  const r = await fetch(url, { method: 'POST', body: b });
  if (!r.ok) throw new Error(await r.text());
}

// ---------- Notlar ----------
$('hatirlatAc').onchange = e => {
  $('hatirlatZaman').hidden = !e.target.checked;
  if (e.target.checked && !$('hatirlatZaman').value) {
    const d = new Date(Date.now() + 3600e3); d.setMinutes(0, 0, 0);
    const p = n => String(n).padStart(2, '0');
    $('hatirlatZaman').value = `${d.getFullYear()}-${p(d.getMonth() + 1)}-${p(d.getDate())}T${p(d.getHours())}:00`;
  }
};
$('notEkle').onclick = async () => {
  const metin = $('notMetin').value.trim();
  if (!metin) { $('notDurum').textContent = 'Önce bir şey yaz.'; return; }
  let h = 0;
  if ($('hatirlatAc').checked && $('hatirlatZaman').value) h = Math.floor(new Date($('hatirlatZaman').value).getTime() / 1000);
  try {
    await gonderForm('/not', { metin, hatirlat: h });
    $('notMetin').value = ''; $('hatirlatAc').checked = false; $('hatirlatZaman').hidden = true;
    $('notDurum').textContent = '✅ Eklendi';
    yukle();
  } catch (e) { $('notDurum').textContent = '⚠️ ' + e.message; }
};
function kartlar(liste, tur) {
  return liste.map(k => `<div class="kart"><div>${esc(k.metin)}
    <small>${k.hatirlat ? (k.bitti ? '✓ Hatırlatıldı: ' : '⏰ ') + tarih(k.hatirlat) : tarih(k.zaman)}</small></div>
    <button data-id="${k.id}" data-tur="${tur}" aria-label="Sil">🗑</button></div>`).join('');
}
function silBagla(kutu) {
  kutu.querySelectorAll('button[data-id]').forEach(b => b.onclick = async () => {
    await gonderForm('/notsil', { id: b.dataset.id, tur: b.dataset.tur }); yukle();
  });
}
function notlariGoster() {
  $('notListe').innerHTML = V.notlar.length ? kartlar(V.notlar, 'not') : '<p>Henüz not yok.</p>';
  silBagla($('notListe'));
}
function mesajlariGoster() {
  $('mesajBaslik').textContent = V.gonderen + "'in mesajları";
  $('mesajListe').innerHTML = V.mesajlar.length ? kartlar(V.mesajlar, 'mesaj') : '<p>Henüz mesaj yok.</p>';
  silBagla($('mesajListe'));
}

// ---------- Fotograflar ----------
const W = 320, H = 240;
const cv = $('onizle'), cx = cv.getContext('2d');
let img = null, aci = 0, olcek = 1, ox = 0, oy = 0, surukle = null;
function ciz() {
  if (!img) return;
  const rw = aci % 180 ? img.height : img.width, rh = aci % 180 ? img.width : img.height;
  const s = Math.max(W / rw, H / rh) * olcek;
  cx.fillStyle = '#000'; cx.fillRect(0, 0, W, H);
  cx.save(); cx.translate(W / 2 + ox, H / 2 + oy); cx.rotate(aci * Math.PI / 180);
  cx.drawImage(img, -img.width * s / 2, -img.height * s / 2, img.width * s, img.height * s);
  cx.restore();
}
$('dosya').onchange = e => {
  const f = e.target.files[0]; if (!f) return;
  const im = new Image();
  im.onload = () => { img = im; aci = 0; olcek = 1; ox = oy = 0; $('duzen').hidden = false; ciz(); $('fotoDurum').textContent = ''; };
  im.onerror = () => $('fotoDurum').textContent = 'Bu fotoğraf açılamadı, başka bir tane dene.';
  im.src = URL.createObjectURL(f);
  e.target.value = '';
};
$('dondur').onclick = () => { aci = (aci + 90) % 360; ciz(); };
$('yakin').onclick = () => { olcek *= 1.15; ciz(); };
$('uzak').onclick = () => { olcek = Math.max(1, olcek / 1.15); ciz(); };
cv.onpointerdown = e => { surukle = [e.clientX, e.clientY, ox, oy]; cv.setPointerCapture(e.pointerId); };
cv.onpointermove = e => {
  if (!surukle) return;
  const k = W / cv.clientWidth;
  ox = surukle[2] + (e.clientX - surukle[0]) * k; oy = surukle[3] + (e.clientY - surukle[1]) * k; ciz();
};
cv.onpointerup = () => surukle = null;
function rgb565() {
  const d = cx.getImageData(0, 0, W, H).data, out = new Uint8Array(W * H * 2);
  for (let i = 0, j = 0; i < d.length; i += 4, j += 2) {
    const v = ((d[i] & 0xF8) << 8) | ((d[i + 1] & 0xFC) << 3) | (d[i + 2] >> 3);
    out[j] = v & 255; out[j + 1] = v >> 8;
  }
  return out;
}
$('gonder').onclick = async () => {
  const b = $('gonder'); b.disabled = true; $('fotoDurum').textContent = 'Gönderiliyor...';
  try {
    const fd = new FormData();
    fd.append('foto', new Blob([rgb565()], { type: 'application/octet-stream' }), 'foto.raw');
    const r = await fetch('/yukle', { method: 'POST', body: fd });
    const t = await r.text();
    $('fotoDurum').textContent = r.ok ? '✅ Gönderildi! Saatte görünüyor.' : '⚠️ ' + t;
    if (r.ok) { $('duzen').hidden = true; img = null; yukle(); }
  } catch (e) { $('fotoDurum').textContent = '⚠️ Saate ulaşılamadı. Aynı Wi-Fi ağında mısın?'; }
  b.disabled = false;
};
async function kucukCiz(i, c) {
  const buf = new Uint8Array(await (await fetch('/foto?i=' + i)).arrayBuffer());
  const x = c.getContext('2d'), id = x.createImageData(W, H);
  for (let p = 0, q = 0; p + 1 < buf.length; p += 2, q += 4) {
    const v = buf[p] | (buf[p + 1] << 8);
    id.data[q] = (v >> 8) & 0xF8; id.data[q + 1] = (v >> 3) & 0xFC; id.data[q + 2] = (v << 3) & 0xF8; id.data[q + 3] = 255;
  }
  x.putImageData(id, 0, 0);
}
async function fotolariGoster() {
  $('fotoBilgi').textContent = V.fotolar.length ? `${V.fotolar.length} / ${V.maksFoto} fotoğraf` : 'Henüz fotoğraf yok.';
  const l = $('fotoListe'); l.innerHTML = '';
  for (const i of V.fotolar) {
    const d = document.createElement('div'); d.className = 'foto';
    const c = document.createElement('canvas'); c.width = W; c.height = H;
    const b = document.createElement('button'); b.textContent = '🗑'; b.setAttribute('aria-label', 'Sil');
    b.onclick = async () => { await fetch('/sil?i=' + i, { method: 'POST' }); yukle(); };
    d.append(c, b); l.append(d);
    kucukCiz(i, c);
  }
}

// ---------- Gorunum ----------
const SAAT_CSS = ['700 64px system-ui', '800 56px system-ui', '700 52px Georgia,serif', '700 54px Courier New,monospace', '400 56px Courier New,monospace'];
const YAZI_CSS = ['system-ui,sans-serif', 'Georgia,serif', 'Courier New,monospace'];
function sekil(c, d, x, y, r, renk) {
  c.fillStyle = renk; c.strokeStyle = renk; c.lineWidth = 1.5;
  c.beginPath();
  switch (d) {
    case 1: c.moveTo(x, y + r); c.bezierCurveTo(x - r * 2, y - r * .3, x - r, y - r * 1.6, x, y - r * .5); c.bezierCurveTo(x + r, y - r * 1.6, x + r * 2, y - r * .3, x, y + r); c.fill(); break;
    case 2: for (let i = 0; i < 10; i++) { const a = -Math.PI / 2 + i * Math.PI / 5, rr = i % 2 ? r * .42 : r; c.lineTo(x + rr * Math.cos(a), y + rr * Math.sin(a)); } c.fill(); break;
    case 3: c.ellipse(x, y + 3, r - 1, (r - 1) * .85, 0, 0, 7); c.fill(); [[-1.05, -1.05], [-.38, -1.5], [.38, -1.5], [1.05, -1.05]].forEach(([a, b]) => { c.beginPath(); c.arc(x + a * (r - 1), y + 3 + b * (r - 1), (r - 1) * .4, 0, 7); c.fill(); }); break;
    case 4: [[-.6, -.4, .6, .5], [.6, -.4, .6, .5], [-.5, .4, .4, .35], [.5, .4, .4, .35]].forEach(([a, b, w, h]) => { c.beginPath(); c.ellipse(x + a * (r + 3), y + b * (r + 3), w * (r + 3), h * (r + 3), 0, 0, 7); c.fill(); }); break;
    case 6: for (let i = 0; i < 5; i++) { const a = i * Math.PI * 2 / 5; c.beginPath(); c.arc(x + r * .7 * Math.cos(a), y + r * .7 * Math.sin(a), r / 2 + 1, 0, 7); c.fill(); } break;
    case 7: for (let a = 0; a < 3; a++) { const t = a * Math.PI / 3; c.moveTo(x - r * Math.cos(t), y - r * Math.sin(t)); c.lineTo(x + r * Math.cos(t), y + r * Math.sin(t)); } c.stroke(); break;
    case 8: c.moveTo(x, y - r - 4); c.lineTo(x - (r + 4) * .8, y + (r + 4) * .6); c.lineTo(x + (r + 4) * .8, y + (r + 4) * .6); c.fill(); break;
    case 9: c.roundRect ? c.roundRect(x - r, y - r / 3, r * 1.6, r * 1.3, 3) : c.rect(x - r, y - r / 3, r * 1.6, r * 1.3); c.fill(); break;
  }
}
function canliCiz() {
  if (!V) return;
  const c = $('canli').getContext('2d'), t = V.temalar[V.tema];
  c.fillStyle = hex(t.arka); c.fillRect(0, 0, 320, 240);
  if (V.desen === 5) { for (let y = 10; y < 240; y += 24) for (let x = (y / 24 % 2) * 12 + 10; x < 320; x += 24) { c.fillStyle = hex(t.desen); c.beginPath(); c.arc(x, y, 3, 0, 7); c.fill(); } }
  else if (V.desen) { let s = 12345; const r = n => { s = (s * 1103515245 + 12345) >>> 0; return (s >>> 16) % n; };
    for (let gy = 0; gy < 6; gy++) for (let gx = 0; gx < 8; gx++) { const x = gx * 40 + 8 + r(24), y = gy * 40 + 8 + r(24), rr = 5 + r(4); sekil(c, V.desen, x, y, rr, hex(t.desen)); } }
  c.textAlign = 'center'; c.textBaseline = 'alphabetic';
  c.fillStyle = hex(t.tarih); c.font = `15px ${YAZI_CSS[V.yfont]}`; c.fillText('Günaydın', 160, 26);
  const d = new Date(), p = n => String(n).padStart(2, '0');
  c.fillStyle = hex(t.saat); c.font = SAAT_CSS[V.sfont]; c.fillText(`${p(d.getHours())}:${p(d.getMinutes())}`, 160, 125);
  c.fillStyle = hex(t.tarih); c.font = `15px ${YAZI_CSS[V.yfont]}`;
  c.fillText(d.toLocaleDateString('tr-TR', { day: 'numeric', month: 'long', year: 'numeric', weekday: 'long' }), 160, 162);
  c.fillStyle = hex(t.desen); c.fillRect(60, 172, 200, 3); c.fillStyle = hex(t.vurgu); c.fillRect(60, 172, 120, 3);
  c.fillStyle = hex(t.bant); c.beginPath(); c.roundRect ? c.roundRect(8, 184, 304, 48, 10) : c.rect(8, 184, 304, 48); c.fill();
  c.textAlign = 'left'; c.fillStyle = hex(t.bantYazi);
  c.font = `bold 12px ${YAZI_CSS[V.yfont]}`; c.fillText(V.gonderen + ' yazdı:', 58, 202);
  c.font = `12px ${YAZI_CSS[V.yfont]}`; c.fillText('İyi ki varsın! ❤️', 58, 222);
  c.font = '22px system-ui'; c.fillText('💌', 22, 216);
}
function secimKur(kutuId, adlar, anahtar, ekstra) {
  $(kutuId).innerHTML = adlar.map((a, i) => `<button data-i="${i}" class="${V[anahtar] === i ? 'on' : ''}">${ekstra ? ekstra(i) : ''}${esc(a)}</button>`).join('');
  $(kutuId).querySelectorAll('button').forEach(b => b.onclick = async () => {
    V[anahtar] = +b.dataset.i;
    $(kutuId).querySelectorAll('button').forEach(x => x.classList.toggle('on', x === b));
    canliCiz();
    try { await gonderForm('/ayar', { [anahtar]: V[anahtar] }); } catch (e) {}
  });
}
function secimleriGoster() {
  secimKur('temaSec', V.temalar.map(t => t.ad), 'tema',
    i => { const t = V.temalar[i]; return `<span class="renkler">${[t.arka, t.saat, t.vurgu, t.desen].map(r => `<i style="background:${hex(r)}"></i>`).join('')}</span>`; });
  const desenEmoji = ['⬜', '💗', '⭐', '🐾', '🦋', '⚪', '🌸', '❄️', '🎄', '☕'];
  secimKur('desenSec', V.desenler, 'desen', i => `<span style="font-size:22px;display:block">${desenEmoji[i] || ''}</span>`);
  secimKur('sfontSec', V.saatFontlari, 'sfont', i => `<span style="display:block;font:${SAAT_CSS[i].replace(/\d+px/, '26px')}">12:34</span>`);
  secimKur('yfontSec', V.yaziFontlari, 'yfont', i => `<span style="display:block;font-family:${YAZI_CSS[i]};font-size:20px">Aa Ğğ</span>`);
  secimKur('gosterSec', ['İkisi de', V.gonderen + "'in mesajları", 'Sadece notlarım'], 'goster');
  secimKur('anaSec', ['Saat', 'Fotoğraflar'], 'ana');
  canliCiz();
}

yukle();
setInterval(() => { if ($('gorunum').classList.contains('on')) canliCiz(); }, 30000);
}
</script></body></html>)rawliteral";
