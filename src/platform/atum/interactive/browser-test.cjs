// Real browser acceptance against the generated HTML, not a DOM double.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const {createServer}=require('./serve.cjs');
const {chromium,webkit}=require('playwright');
const engine=process.argv[3]||'chromium';
assert.ok(['chromium','webkit'].includes(engine),'Unknown browser engine');
const mobile=engine==='webkit';
const browserType=mobile?webkit:chromium;
const html=fs.readFileSync(process.argv[2]);
const pkg=fs.readFileSync('packages/hello.pos');
const calls=[];
const server=createServer({html,pkg,onRequest:url=>calls.push(url)});
(async()=>{
 let browser;
 try{
 await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
 browser=await browserType.launch({headless:true});
 const page=await browser.newPage(mobile?{viewport:{width:834,height:1194},isMobile:true,hasTouch:true,deviceScaleFactor:1}:{viewport:{width:1000,height:950}});
 const errors=[];page.on('pageerror',e=>errors.push(e.message));
 const url='http://127.0.0.1:'+server.address().port+'/pocketos.html';
 const status=page.locator('#status');
 const blocked=await page.request.get(url.replace('/pocketos.html','/pocketos-api/scene/off'));
 assert.equal(blocked.status(),501);
 assert.equal((await page.request.post(url)).status(),405);
 assert.equal((await page.request.get(url.replace('/pocketos.html','/unknown'))).status(),404);
 calls.length=0;
 const waitApp=id=>page.waitForFunction(id=>document.querySelector('#status').textContent.includes(' | '+id+' | 31 apps'),id,{timeout:30000});
 const launch=async id=>{await page.locator('#command').fill('app launch '+id);await page.locator('#submit').click();await waitApp(id);};
 const click=async(x,y)=>{const canvas=page.locator('#screen');await canvas.scrollIntoViewIfNeeded();const b=await canvas.boundingBox();const px=b.x+x*b.width/800,py=b.y+y*b.height/480;if(mobile)await page.touchscreen.tap(px,py);else await page.mouse.click(px,py,{delay:100});};
 const read=key=>page.evaluate(k=>localStorage.getItem('pocketos.interactive.v1:apps/'+k),key);
 await page.goto(url);await page.locator('#start').click();await waitApp('LAUNCHER');
 await page.waitForFunction(()=>/PCM frames queued: [1-9][0-9]*/.test(document.querySelector('#audioStatus').textContent),null,{timeout:15000});
 await page.locator('#installBoot').click();
 await page.waitForFunction(()=>document.querySelector('#bootStatus').textContent.includes('installed and verified'),null,{timeout:15000});
 await page.locator('#testSound').click();
 await page.waitForFunction(()=>document.querySelector('#audioStatus').textContent.includes('Test tones: 1'));
 const beforeReplay=await page.evaluate(()=>pcmFrames);
 await page.locator('#replaySound').click();
 await page.waitForFunction(n=>pcmFrames>n,beforeReplay);
 await page.locator('#mediaTest').click();
 await page.waitForFunction(()=>document.querySelector('#mediaAudio').currentTime>0,{},{timeout:10000});
 await page.locator('#mediaGuest').click();
 await page.waitForFunction(()=>document.querySelector('#mediaStatus').textContent.includes('Guest WAV | playback started'),null,{timeout:10000});
 await page.waitForFunction(()=>document.querySelector('#mediaAudio').currentTime>0,null,{timeout:10000});
 await page.evaluate(()=>document.querySelector('#mediaAudio').pause());
 await click(76,92);await waitApp('TODO');
 await launch('LAUNCHER');await click(184,92);await waitApp('GROVEGUARD');
 await launch('LAUNCHER');await click(292,92);await waitApp('CORE');
 // Real browser key events must cross the original guest INPUT service.
 await launch('INPUT');
 await page.locator('#keyboard').click();
 await page.keyboard.down('w');await page.keyboard.down('d');
 await page.waitForFunction(()=>app.inputProbe(0)===1&&app.inputProbe(1)===1);
 await page.keyboard.up('d');
 await page.waitForFunction(()=>app.inputProbe(0)===0&&app.inputProbe(1)===1);
 await page.keyboard.press('Space');await page.keyboard.press('2');
 await page.waitForFunction(()=>app.inputProbe(4)===1&&app.inputProbe(8)===1&&app.inputProbe(9)===1);
 await page.locator('#command').focus();
 await page.waitForFunction(()=>app.inputProbe(0)===0&&app.inputProbe(1)===0);
 await page.keyboard.up('w');
 await page.keyboard.press('Space');
 await page.locator('#command').fill('');
 assert.equal(await page.evaluate(()=>app.inputProbe(4)),1,'Console typing leaked into game input');
 // iPad compatibility: document-level delivery and key fallback with no physical code.
 await page.locator('#keyboard').click();
 await page.evaluate(()=>{document.activeElement.blur();document.body.dispatchEvent(new KeyboardEvent('keydown',{key:'ArrowUp',code:'',bubbles:true,cancelable:true}));});
 await page.waitForFunction(()=>app.inputProbe(1)===1);
 await page.evaluate(()=>document.body.dispatchEvent(new KeyboardEvent('keyup',{key:'ArrowUp',code:'',bubbles:true})));
 await page.waitForFunction(()=>app.inputProbe(1)===0);
 await launch('APPSTORE');await click(400,250);await page.waitForTimeout(500);
 assert.equal(calls.length,0,'HTTP must be disabled initially');
 await page.locator('#http').click();await click(400,250);
 await page.waitForFunction(()=>localStorage.getItem('pocketos.interactive.v1:apps/hello.pos')!==null,null,{timeout:15000});
 assert.deepEqual(Buffer.from(await read('hello.pos'),'base64'),pkg);
 assert.deepEqual(calls,['/pocketos-api/hello.pos']);
 // The downloaded original package clears the canvas to RGB565 0x071c.
 // Sample away from its text and compare the real browser canvas output.
 await click(400,330);
 await page.waitForFunction(()=>{
  const p=document.querySelector('#screen').getContext('2d').getImageData(10,100,1,1).data;
  return p[0]===0&&p[1]===227&&p[2]===231&&p[3]===255;
 },null,{timeout:15000});
 await page.locator('#command').fill('gfx reset');await page.locator('#submit').click();
 await page.waitForFunction(()=>{
  const p=document.querySelector('#screen').getContext('2d').getImageData(10,100,1,1).data;
  return p[0]!==0||p[1]!==227||p[2]!==231;
 },null,{timeout:15000});
 await page.locator('#pause').click();const paused=await status.textContent();await page.waitForTimeout(250);assert.equal(await status.textContent(),paused);await page.locator('#pause').click();
 await page.locator('#start').click();await waitApp('LAUNCHER');assert.deepEqual(Buffer.from(await read('hello.pos'),'base64'),pkg);
 await page.reload();await page.locator('#start').click();await waitApp('LAUNCHER');assert.deepEqual(Buffer.from(await read('hello.pos'),'base64'),pkg);
 assert.match(await page.locator('#bootStatus').textContent(),/installed cache/);
 await page.evaluate(()=>new Promise((resolve,reject)=>{
  const req=indexedDB.open('pocketos.boot.v1',1);
  req.onerror=()=>reject(req.error);
  req.onsuccess=()=>{const db=req.result,tx=db.transaction('images','readwrite');tx.objectStore('images').put([new Uint8Array([0])],'trusted-bundle');tx.oncomplete=()=>{db.close();resolve();};tx.onerror=()=>{db.close();reject(tx.error);};};
 }));
 await page.reload();await page.locator('#start').click();await waitApp('LAUNCHER');
 assert.match(await page.locator('#bootStatus').textContent(),/cache rejected/);
 await page.locator('#clearBoot').click();await page.waitForFunction(()=>document.querySelector('#bootStatus').textContent.includes('cache cleared'));
 assert.deepEqual(errors,[]);
 console.log(engine+' PASS | actual generated HTML | user gesture PCM | '+(mobile?'touch':'mouse')+' canvas launcher | keyboard focus and release | opt-in real local HTTP | package RGB565 pixel oracle | localStorage reboot/reload | IndexedDB install/reload/corruption fallback | pause/resume');
 }finally{if(browser)await browser.close();await new Promise(resolve=>server.close(resolve));}
})().catch(e=>{console.error(e);process.exitCode=1;});
