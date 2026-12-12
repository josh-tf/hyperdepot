// The README / ficsit.app banner and the 1024px logo (docs/media), and the mod's own icon (Resources/Icon128.png), in the sister mods' style, from scripts/make-models.py's
// renders. Run: node scripts/make-banner.mjs   (needs Playwright's Chromium; OpenSans Bold from FONT)
import {readFile} from 'node:fs/promises';
const env = process.env;
const {chromium} = await import(env.PLAYWRIGHT ?? 'playwright');
const FONT = env.FONT ?? new URL('../../teleportlogistics/assets/vendor/OpenSans/OpenSans-Bold.ttf', import.meta.url).pathname;
const media = new URL('../docs/media/', import.meta.url).pathname;
const b64 = async p => (await readFile(p)).toString('base64');
const [PORT, UPLOADER] = await Promise.all(['port', 'uploader'].map(async n => `data:image/png;base64,${await b64(media + `render-${n}.png`)}`));
const css = `@font-face{font-family:Plate;src:url(data:font/ttf;base64,${await b64(FONT)});font-weight:700}
*{box-sizing:border-box}body{margin:0;overflow:hidden;font-family:Arial,sans-serif;
background:#1a2733;background-image:linear-gradient(rgba(255,255,255,.06) 1px,transparent 1px),linear-gradient(90deg,rgba(255,255,255,.06) 1px,transparent 1px),linear-gradient(rgba(255,255,255,.025) 1px,transparent 1px),linear-gradient(90deg,rgba(255,255,255,.025) 1px,transparent 1px);background-size:100px 100px,100px 100px,20px 20px,20px 20px}
img{filter:drop-shadow(0 14px 18px rgba(0,0,0,.45))}.t{font:700 66px/1 Plate;color:#f2f4f6;text-shadow:0 4px 10px #0009}
.k{display:inline-block;width:38px;height:38px;border-radius:6px;background:#e8e8e8;color:#202021;font:700 24px/38px Plate;text-align:center}`;
const key = (letter, does) => `<span style="display:flex;align-items:center;gap:12px"><span class=k>${letter}</span>${does}</span>`;
const pages = {
  'banner.png': [1600, 400, `<div style="display:flex;align-items:center;justify-content:space-between;height:100%;padding:0 50px 0 90px">
    <div><div style="font:700 14px Plate;letter-spacing:.3em;color:#7f97aa;margin-bottom:18px">SCHEMATIC // LOGISTICS</div>
      <div style="font:700 88px/1 Plate;letter-spacing:.055em;color:#f2f4f6">HYPERDEPOT</div>
      <div style="white-space:nowrap;font-size:26px;color:#c9d6e0;margin-top:20px">A bigger, faster Dimensional Depot, on your belts.</div>
      <div style="height:6px;width:340px;margin-top:22px;border-radius:3px;background:linear-gradient(90deg,#a332ff,#ff8e23)"></div>
      <div style="display:flex;gap:40px;margin-top:26px;font-size:24px;color:#c9d6e0">${key('U', 'Upload')}${key('Y', 'Restock')}</div></div>
    <div style="display:flex;align-items:center;gap:26px"><img src="${PORT}" style="width:340px"><img src="${UPLOADER}" style="width:370px"></div></div>`],
  'logo.png': [512, 512, `<div style="position:relative;height:100%;text-align:center">
    <div class=t style="position:absolute;top:26px;width:100%">HYPERDEPOT</div>
    <img src="${UPLOADER}" style="position:absolute;left:14px;top:64px;width:350px"><img src="${PORT}" style="position:absolute;right:16px;top:222px;width:212px">
    <div class=t style="position:absolute;bottom:26px;width:100%;font-size:42px;white-space:nowrap">UP TO 1000x STORAGE!</div></div>`],
};
const browser = await chromium.launch(env.CHROME ? {executablePath: env.CHROME} : {});
for (const [name, [width, height, body]] of Object.entries(pages)) {
  const page = await browser.newPage({viewport: {width, height}, deviceScaleFactor: 2});
  await page.setContent(`<style>${css}body{width:${width}px;height:${height}px}</style>${body}`);
  await page.evaluate(() => document.fonts.ready);
  await page.screenshot({path: media + name});
  await page.close();
}
// The white symbol in the game's mod list.
const page = await browser.newPage({viewport: {width: 128, height: 128}});
await page.setContent(`<style>*{margin:0}svg{display:block}</style>${await readFile(new URL('../assets/icon128.svg', import.meta.url), 'utf8')}`);
await page.screenshot({path: new URL('../Hyperdepot/Resources/Icon128.png', import.meta.url).pathname, omitBackground: true});
await browser.close();
console.log('banner.png, logo.png and the mod icon written');
