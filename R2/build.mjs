import { build } from 'esbuild';
import { copyFile,mkdir } from 'node:fs/promises';
import { fileURLToPath } from 'node:url';
process.chdir(fileURLToPath(new URL('.',import.meta.url)));
const options={bundle:true,minify:true,legalComments:'eof',target:'es2020'};
await build({...options,entryPoints:['access/engine.mjs'],outfile:'access/main/engine.js',format:'iife',
  banner:{js:`globalThis.TextEncoder ??= class {encode(s){return Uint8Array.from(unescape(encodeURIComponent(s)),c=>c.charCodeAt(0));}};globalThis.crypto={getRandomValues(a){a.set(new Uint8Array(AKL.random(a.byteLength)));return a;}};`}});
if (!process.argv.includes('--ecu')) {
  await mkdir('dist',{recursive:true});
  await build({...options,entryPoints:['mobile/ui.mjs'],outfile:'dist/app.js'});
  await copyFile('mobile/index.html','dist/index.html');
}
