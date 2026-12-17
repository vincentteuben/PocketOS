// Cold public entry point: use the exact staged site, not a mock guest.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const http=require('node:http');
const path=require('node:path');
const crypto=require('node:crypto');
const {chromium,webkit}=require('playwright');
const site=process.argv[2], engine=process.argv[3]||'chromium';
const manifest=JSON.parse(fs.readFileSync(path.join(site,'boot.json'),'utf8'));
const html=fs.readFileSync(path.join(site,'index.html'));
assert.equal(crypto.createHash('sha256').update(html).digest('hex'),manifest.sha256);
const requests=[];
const server=http.createServer((req,res)=>{
 requests.push(req.url);
 const file=new URL(req.url,'http://localhost').pathname==='/PocketOS/'?'index.html':new URL(req.url,'http://localhost').pathname.replace(/^\/PocketOS\//,'');
 if(!['index.html','protocol.html','llms.txt','boot.json','crown.svg','LICENSE','create-handoff.txt'].includes(file)){res.writeHead(404).end();return;}
 res.setHeader('Content-Type',file.endsWith('.html')?'text/html':file.endsWith('.svg')?'image/svg+xml':'text/plain');
 res.end(fs.readFileSync(path.join(site,file)));
});
(async()=>{
 let browser;
 try{
  await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
  browser=await (engine==='webkit'?webkit:chromium).launch({headless:true});
  const options=engine==='webkit'?{viewport:{width:390,height:844},isMobile:true,hasTouch:true,deviceScaleFactor:1}:{viewport:{width:1100,height:850}};
  const page=await browser.newPage(options);
  const errors=[];page.on('pageerror',e=>errors.push(e.message));
  const url='http://127.0.0.1:'+server.address().port+'/PocketOS/';
  const waitApp=id=>page.waitForFunction(id=>document.querySelector('#status').textContent.includes(' | '+id+' | 31 apps'),id,{timeout:30000});
  await page.goto(url);await waitApp('LAUNCHER');
  assert.match(await page.locator('#publicStatus').textContent(),/PocketOS is running/);
  assert.equal(await page.evaluate(()=>audio.ready()),false);
  assert.equal(await page.evaluate(()=>!!ac),false,'No audio context before gesture');
  assert.equal(await page.locator('#diagnostics').getAttribute('open'),null);
  assert.ok(await page.evaluate(()=>{const d=screen.getContext('2d').getImageData(0,0,800,480).data;let color=0;for(let i=0;i<d.length;i+=4)if(d[i]||d[i+1]||d[i+2])color++;return color>1000;}));
  assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=window.innerWidth),'No horizontal overflow');
  assert.ok(!requests.some(r=>r.includes('pocketos-api/')),'No implicit network API');
  const box=await page.locator('#screen').boundingBox();
  const x=box.x+76*box.width/800,y=box.y+92*box.height/480;
  if(engine==='webkit')await page.touchscreen.tap(x,y);else await page.mouse.click(x,y,{delay:100});
  await waitApp('TODO');
  await page.locator('#sound').click();
  await page.waitForFunction(()=>audio.ready(),null,{timeout:10000});
  await page.reload();await waitApp('LAUNCHER');
  await page.goto(url+'?manual=1');
  assert.match(await page.locator('#publicStatus').textContent(),/Tap Start PocketOS/);
  assert.equal(await page.evaluate(()=>!!app),false);
  await page.locator('#start').click();await waitApp('LAUNCHER');
  assert.deepEqual(errors,[]);
  // A restricted assistant may need a source attachment instead of fetching the repo.
  const protocol=await browser.newPage(options);
  await protocol.goto(url+'protocol.html');
  const prompt=fs.readFileSync(path.join(site,'create-handoff.txt'),'utf8');
  assert.equal(await protocol.locator('#handoff').inputValue(),prompt);
  assert.match(prompt,/STOP before generating code/);
  assert.match(prompt,/official tools\/store\.py preview/);
  assert.equal(await protocol.locator('#storeZip').getAttribute('href'),'https://github.com/vincentteuben/PocketOS-Store/archive/refs/heads/main.zip');
  assert.equal(await protocol.locator('#download').getAttribute('href'),'create-handoff.txt');
  assert.equal(await (await protocol.request.get(url+'create-handoff.txt')).text(),prompt);
  // Exercise the non-clipboard fallback deterministically (also works on iPad).
  await protocol.evaluate(()=>Object.defineProperty(navigator,'clipboard',{value:{writeText:()=>Promise.reject(Error('unsupported'))},configurable:true}));
  await protocol.locator('#copy').click();
  await protocol.waitForFunction(()=>document.querySelector('#copyStatus').textContent.includes('manually'));
  await protocol.close();
  const retry=await browser.newPage(options);
  await retry.addInitScript(()=>{const original=WebAssembly.Module;let once=true;WebAssembly.Module=new Proxy(original,{construct(target,args){if(once){once=false;throw Error('test cold-boot failure');}return Reflect.construct(target,args);}});});
  await retry.goto(url);
  await retry.waitForFunction(()=>document.querySelector('#publicStatus').textContent.includes('could not start'));
  await retry.locator('#start').click();
  await retry.waitForFunction(()=>document.querySelector('#status').textContent.includes(' | LAUNCHER | 31 apps'),null,{timeout:30000});
  console.log(engine+' PASS | public cold auto-boot | actual guest pixels and launcher interaction | no auto-audio or API | explicit sound | reload | manual mode | failure/retry');
 }finally{if(browser)await browser.close();await new Promise(resolve=>server.close(resolve));}
})().catch(e=>{console.error(e);process.exitCode=1;});
