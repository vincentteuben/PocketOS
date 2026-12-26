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
 // App identity changes at switch time, before Silk presents the final HOME
 // or app frame. Wait for the real guest's read-only transition state after
 // presentation. Do not retry clicks, disable motion, or sleep a guessed time.
 const waitApp=async id=>{
  try{
   await page.waitForFunction(id=>
    document.querySelector('#status').textContent.includes(' | '+id+' | 35 apps')&&
    !app.transitionActive(),id,{timeout:30000});
  }catch(error){
   console.error('Guest did not present settled '+id+':',await page.evaluate(()=>({
    status:document.querySelector('#status').textContent,
    active:app?.active(),transitionActive:app?.transitionActive(),
    queuedSamples:queue.length,pointer
   })).catch(()=>null),{pageErrors:errors});
   throw error;
  }
 };
 const launch=async id=>{await page.locator('#command').fill('app launch '+id);await page.locator('#submit').click();await waitApp(id);};
 // Use locator actionability checks (stable canvas, receives events) rather than
 // viewport coordinates captured before WebKit finishes bringing it into view.
 // Do not retry semantic actions: a duplicate tap could undo a toggle.
 const click=async(x,y)=>{
  const canvas=page.locator('#screen');
  await canvas.scrollIntoViewIfNeeded();
  const b=await canvas.boundingBox();assert.ok(b,'Guest canvas is not visible');
  const position={x:x*b.width/800,y:y*b.height/480};
  if(mobile)await canvas.tap({position});else await canvas.click({position,delay:100});
  // The host consumes one input sample per animation frame. A completed browser
  // tap is not yet a completed guest tap: wait for the release to be delivered.
  await page.waitForFunction(()=>queue.length===0&&pointer===null);
 };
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
 await launch('LAUNCHER');await click(292,92);await waitApp('SYSTEM');
 // System page selection remains inside the existing guest app.
 const coreFrame=await page.evaluate(()=>Array.from(app.nativePixels().filter((_,i)=>i%401===0)));
 await click(700,452);await waitApp('SYSTEM');
 await page.waitForFunction(old=>app.nativePixels().filter((_,i)=>i%401===0).some((v,i)=>v!==old[i]),coreFrame);
 await click(100,452);await waitApp('SYSTEM');
 // Real compiled guest, real Web Audio timeline. No speaker claim.
 await launch('RIDDIM');
 const padPixel=()=>app.nativePixels()[160*800+190];
 assert.equal(await page.evaluate(padPixel),0xe75d,'RIDDIM starts in the V2 step sequencer');
 await click(190,170);await page.waitForFunction(()=>app.nativePixels()[160*800+190]===0x047f);
 await click(190,170);await page.waitForFunction(()=>app.nativePixels()[160*800+190]===0xe75d);
 await click(716,25);
 await page.waitForFunction(()=>streamFrames>44100,null,{timeout:20000});
 assert.ok(await page.evaluate(()=>pcmTransport.mode==='stream'&&pcmTransport.sources.size<=6&&streamNonSilent));
 await click(716,25);await page.waitForFunction(()=>pcmTransport.mode==='idle');
 const stoppedFrames=await page.evaluate(()=>streamFrames);
 await page.waitForTimeout(250);assert.equal(await page.evaluate(()=>streamFrames),stoppedFrames);
 // In the actual browser audio provider, an adjustment must keep the audition
 // playing and submit a different PCM buffer on the next cycle.
 await click(216,83);await click(710,25);
 await page.waitForFunction(()=>pcmTransport.mode==='loop'&&!!pcmTransport.current);
 const initialAudition=await page.evaluate(()=>Array.from(pcmTransport.current.buffer.getChannelData(0).slice(200,1000)));
 const beforeEdit=await page.evaluate(()=>pcmFrames);
 await click(210,190);
 await page.waitForFunction(n=>pcmTransport.mode==='loop'&&pcmFrames>n,beforeEdit);
 assert.ok(await page.evaluate(samples=>{
   const clip=(pcmTransport.pending||pcmTransport.current).buffer.getChannelData(0);
   return samples.some((sample,i)=>sample!==clip[i+200]);
 },initialAudition),'Synth knob must change real Web Audio PCM during audition');
 await click(710,25);await page.waitForFunction(()=>pcmTransport.mode==='idle');
 await click(48,25);
 // Sampler audition must also accept edits while Web Audio remains in loop mode.
 await click(530,83);await click(710,25);
 await page.waitForFunction(()=>pcmTransport.mode==='loop'&&!!pcmTransport.current);
 const sampleBefore=await page.evaluate(()=>Array.from(pcmTransport.current.buffer.getChannelData(0).slice(200,1000)));
 const beforePitch=await page.evaluate(()=>pcmFrames);
 await click(190,350);
 await page.waitForFunction(n=>pcmTransport.mode==='loop'&&pcmFrames>n,beforePitch);
 assert.ok(await page.evaluate(samples=>{
   const clip=(pcmTransport.pending||pcmTransport.current).buffer.getChannelData(0);
   return samples.some((sample,i)=>sample!==clip[i+200]);
 },sampleBefore),'Sampler pitch must change real Web Audio PCM during audition');
 const beforeGain=await page.evaluate(()=>pcmFrames);
 await click(400,350);
 await page.waitForFunction(n=>pcmTransport.mode==='loop'&&pcmFrames>n,beforeGain);
 await click(710,25);await page.waitForFunction(()=>pcmTransport.mode==='idle');
 await click(48,25);
 await click(48,25);await waitApp('LAUNCHER');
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
 await launch('APPSTORE');
 // SILK notifications may overlay an active app. Wait for them to expire.
 await page.waitForFunction(()=>!app.alert());
 // Read actual guest pixels; exclude the independently rendered titlebar.
 const storeDigest=()=>{const d=document.querySelector('#screen').getContext('2d').getImageData(0,60,800,400).data;let h=2166136261;for(let i=0;i<d.length;i+=4)h=Math.imul(h^((d[i]<<16)|(d[i+1]<<8)|d[i+2]),16777619);return h>>>0;};
 const storeBody=()=>page.evaluate(storeDigest);
 const storeWait=async()=>{await page.waitForTimeout(350);return storeBody();};
 const storeChange=async(previous,message)=>{try{await page.waitForFunction(previous=>{const d=document.querySelector('#screen').getContext('2d').getImageData(0,60,800,400).data;let h=2166136261;for(let i=0;i<d.length;i+=4)h=Math.imul(h^((d[i]<<16)|(d[i+1]<<8)|d[i+2]),16777619);return h>>>0!==previous;},previous,{timeout:15000});}catch(error){
  console.error(message,await page.evaluate(()=>({status:document.querySelector('#status').textContent,pointer,queue:queue.map(sample=>Array.from(sample)),active:app.active(),transition:app.transitionActive(),alert:app.alert()})),{previous,actual:await storeBody(),pageErrors:errors});
  throw error;
 }const actual=await storeBody();assert.notEqual(actual,previous,message);return actual;};
 const storeHome=await storeWait();await click(208,343);assert.equal(await storeWait(),storeHome,'Create is disabled');
 await click(591,343);const chapter=await storeChange(storeHome,'Chronicles did not open');
 await click(685,430);const nextChapterPage=await storeChange(chapter,'Reader next page');
 await click(115,430);assert.equal(await storeChange(nextChapterPage,'Reader previous page'),chapter);
 // A real tap must survive cancellation notifications for an unrelated
 // pointer and capture loss after release. Inject only those notifications,
 // never the tap or guest action itself. Keep the exact framebuffer oracle.
 await page.evaluate(()=>{
  window.storePointerRegression={};
  screen.addEventListener('pointerdown',e=>{
   const before=JSON.stringify(queue);
   screen.dispatchEvent(new PointerEvent('pointercancel',{pointerId:e.pointerId+1}));
   window.storePointerRegression.otherPointer=pointer===e.pointerId&&JSON.stringify(queue)===before;
  },{once:true});
  screen.addEventListener('pointerup',e=>{
   const before=JSON.stringify(queue);
   const completed=pointer===null&&queue.length>0&&queue[queue.length-1][0]===false;
   screen.dispatchEvent(new PointerEvent('lostpointercapture',{pointerId:e.pointerId}));
   screen.dispatchEvent(new PointerEvent('pointercancel',{pointerId:e.pointerId}));
   window.storePointerRegression.completed=completed&&pointer===null&&JSON.stringify(queue)===before;
  },{once:true});
 });
 await click(87,64); // centre of native 800x480 Back bounds (24,40 to 150,88)
 assert.deepEqual(await page.evaluate(()=>window.storePointerRegression),{otherPointer:true,completed:true},'Completed guest release must survive unrelated or late cancellation');
 assert.equal(await storeChange(chapter,'Reader returned to Store'),storeHome);
 assert.equal(calls.length,0,'No Store network without permission');
 await click(704,235);await storeChange(storeHome,'App details did not open');
 await click(400,340);await click(400,250);await page.waitForTimeout(500);
 assert.equal(calls.length,0,'HTTP must be disabled initially');
 await page.locator('#http').click();await click(400,250);
 await page.waitForFunction(()=>localStorage.getItem('pocketos.interactive.v1:apps/hello.pos')!==null,null,{timeout:15000});
 assert.deepEqual(Buffer.from(await read('hello.pos'),'base64'),pkg);
 assert.deepEqual(calls,['/pocketos-api/hello.pos']);
 // The downloaded original package clears the canvas to RGB565 0x071c.
 // Sample away from its text and compare the real browser canvas output.
 await click(400,330);
 try {
  await page.waitForFunction(()=>{
   const p=document.querySelector('#screen').getContext('2d').getImageData(10,100,1,1).data;
   return p[0]===0&&p[1]===227&&p[2]===231&&p[3]===255;
  },null,{timeout:15000});
 } catch(error) {
  // Preserve the exact pixel oracle and report useful state on failure.
  console.error('Run from SD framebuffer oracle:',await page.evaluate(()=>({
    status:document.querySelector('#status').textContent,
    pixel:Array.from(document.querySelector('#screen').getContext('2d').getImageData(10,100,1,1).data),
    pointer,queuedSamples:queue.length,active:app.active(),blits:app.blits(),
  })),{requests:calls,pageErrors:errors});
  throw error;
 }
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
