/* SPDX-License-Identifier: MIT
 * Export qianyiai/KuroCat's original 2D engine; no audio or OS hooks.
 * Usage: NODE_PATH=<modules containing esbuild and playwright> node render-kurocat-frames.cjs UPSTREAM OUTPUT
 * CHROME_PATH can select an installed Chromium executable.
 */
const fs=require('node:fs');
const path=require('node:path');
const os=require('node:os');
const esbuild=require('esbuild');
const upstream=path.resolve(process.argv[2]);
const output=path.resolve(process.argv[3]);
const temp=fs.mkdtempSync(path.join(os.tmpdir(),'kurocat-render-'));
fs.writeFileSync(path.join(temp,'audio.ts'),'export const catAudio=new Proxy({}, {get:()=>()=>{}}); export const sampleTailYowlMouth=()=>({open:0,width:1});');
fs.writeFileSync(path.join(temp,'i18n.ts'),'export const t=(key:string)=>key;');
fs.writeFileSync(path.join(temp,'entry.ts'),`import {KuroCatEngine} from ${JSON.stringify(path.join(upstream,'src/catEngine.ts'))}; const canvas=document.querySelector('canvas')!; (window as any).engine=new KuroCatEngine(canvas as HTMLCanvasElement,{embedded:true}); (window as any).engine.showKeyBubbles=false; (window as any).engine.render();`);
fs.writeFileSync(path.join(temp,'index.html'),'<!doctype html><html><body style="margin:0;background:#20252d"><canvas style="width:420px;height:440px"></canvas><script src="bundle.js"></script></body></html>');
const {chromium}=require('playwright');
(async()=>{await esbuild.build({entryPoints:[path.join(temp,'entry.ts')],bundle:true,format:'iife',outfile:path.join(temp,'bundle.js'),loader:{'.webp':'dataurl','.png':'dataurl'},plugins:[{name:'offline-no-audio',setup(build){build.onResolve({filter:/^\.\/(audio|i18n)$/},args=>({path:path.join(temp,args.path.slice(2)+'.ts')}));}}]}); const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME_PATH || '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome'}); const page=await browser.newPage({viewport:{width:420,height:440},deviceScaleFactor:2});page.on('pageerror',e=>console.error(e));
await page.addInitScript(()=>{window.clock=1000;performance.now=()=>window.clock;window.requestAnimationFrame=()=>1;window.cancelAnimationFrame=()=>{};let seed=42;Math.random=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296)});
fs.mkdirSync(output,{recursive:true});
for(const [state,count,interval] of [['idle',4,150],['thinking',8,150],['working',12,80],['done',8,150],['error',6,150]]){
 await page.goto('file://'+path.join(temp,'index.html'));await page.waitForFunction(()=>window.engine);
 await page.evaluate(state=>{const e=window.engine;if(state==='thinking')e.triggerCuriousDemo(10000);if(state==='done')e.triggerHappyDemo(3000);if(state==='error')e.triggerCrossDemo();window.pressed=null;},state);
 for(let i=0;i<count;i++){
 const data=await page.evaluate(({state,i,interval})=>{const e=window.engine;if(state==='working'){if(window.pressed)e.onKeyUp(window.pressed);window.pressed=[0x41,0x4a,0x44,0x4c,0x46,0x49,0x45,0x4f,0x53,0x48,0x54,0x4e][i];e.onKeyDown(window.pressed,false,false,true);}for(let j=0;j<Math.round(interval/16.667);j++){window.clock+=16.667;e.update(1/60,window.clock);}e.render();return document.querySelector('canvas').toDataURL().split(',')[1];},{state,i,interval});
 fs.writeFileSync(path.join(output,`${state}-${i}.png`),Buffer.from(data,'base64'));
 }
}await browser.close();fs.rmSync(temp,{recursive:true,force:true});})().catch(e=>{console.error(e);process.exit(1)});
