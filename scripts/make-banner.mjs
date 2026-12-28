// The README / ficsit.app banner and the 1024px logo and line-up (docs/media), from scripts/make-models.py's renders, and the mod's own icon
// (Resources/Icon128.png). Run: node scripts/make-banner.mjs   (see brand.mjs for what it needs)
import {readFileSync} from 'node:fs';
import {banner, draw, lineup, logo} from './brand.mjs';
const [port, uploader] = ['port', 'uploader'].map(n => `docs/media/render-${n}.png`);
await draw({
  'banner.png': banner({name: 'Hyperdepot', tagline: 'Additional ways to use the Dimensional Depot', floor: '#F0B3DD', ink: '#741463', models: [[uploader, 64, 10, 120], [port, 0, 0, 86]]}),
  'logo.png': logo([[uploader, 32, 21, 94], [port, 0, 0, 72]]),
  'lineup.png': lineup('#741463', [[port, 'Depot Port', 'belts items out of the depot', {cell: 350}], [uploader, 'Hyper Uploader', 'uploads at once, sinks what the depot has no room for', {cell: 350}]], {columns: 2, picture: 190}),
  // The white symbol in the game's mod list.
  '../../Hyperdepot/Resources/Icon128.png': [128, 128, `<style>svg{display:block}</style>${readFileSync(new URL('../assets/icon128.svg', import.meta.url), 'utf8')}`, 1],
});
