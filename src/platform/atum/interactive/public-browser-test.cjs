// Cold public entry point: use the exact staged site, not a mock guest.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const http=require('node:http');
const path=require('node:path');
const crypto=require('node:crypto');
const {chromium,webkit}=require('playwright');
const os=require('node:os');
const site=process.argv[2], engine=process.argv[3]||'chromium';
const manifest=JSON.parse(fs.readFileSync(path.join(site,'boot.json'),'utf8'));
const html=fs.readFileSync(path.join(site,'index.html'));
assert.equal(crypto.createHash('sha256').update(html).digest('hex'),manifest.sha256);
const requests=[];
const server=http.createServer((req,res)=>{
 requests.push(req.url);
 const file=new URL(req.url,'http://localhost').pathname==='/PocketOS/'?'index.html':new URL(req.url,'http://localhost').pathname.replace(/^\/PocketOS\//,'');
 if(!['index.html','hidpi.html','hidpi.json','protocol.html','llms.txt','boot.json','crown.svg','LICENSE','create-handoff.txt','ask-handoff.txt','boot-handoff.txt','info-handoff.txt','info.html','create-llms.txt','create-kit.json','create/preview.json','testers.html','llm-burner/llms.txt','llm-burner/prompt.txt'].includes(file)){res.writeHead(404).end();return;}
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
  const waitGuest=(target,id)=>target.waitForFunction(id=>
   document.querySelector('#status').textContent.includes(' | '+id+' | 34 apps')&&
   !app.transitionActive(),id,{timeout:30000});
  const waitApp=id=>waitGuest(page,id);
  const checkBuild=async(target,manifest,resolution)=>{
   const identity=target.locator('#buildIdentity'),commit=target.locator('#buildCommit');
   assert.ok(await identity.isVisible(),'Build identity must be visible outside diagnostics');
   assert.equal(await commit.getAttribute('data-source-commit'),manifest.source_commit);
   assert.equal(await commit.getAttribute('data-build-state'),'clean');
   assert.equal(await commit.textContent(),manifest.source_commit.slice(0,12));
   assert.equal(await identity.textContent(),'Build '+manifest.source_commit.slice(0,12)+' · '+resolution);
  };
  // The host may resize the canvas's CSS box, never the framebuffer or guest.
  const checkExpanded=async(target,width,height)=>{
   await target.waitForFunction(({width,height})=>{
    const c=screen.getBoundingClientRect(),stage=$('displayStage').getBoundingClientRect(),exit=$('fullscreenExit').getBoundingClientRect();
    return expanded()&&screen.width===width&&screen.height===height&&app.nativePixels().length===width*height&&
     c.width>0&&c.height>0&&Math.abs(c.width/c.height-width/height)<0.02&&
     c.left>=stage.left-1&&c.right<=stage.right+1&&c.top>=stage.top-1&&c.bottom<=exit.top+1&&
     (Math.abs(c.width-stage.width)<2||Math.abs(c.height-stage.height)<2)&&
     exit.width>0&&exit.bottom<=window.innerHeight+1;
   },{width,height},{timeout:10000});
   assert.equal(await target.locator('#fullscreen').getAttribute('aria-pressed'),'true');
   assert.equal(await target.locator('#pause').isVisible(),false);
   assert.ok(await target.locator('#fullscreenExit').isVisible());
   assert.equal(await target.evaluate(()=>app===window.fullscreenTestApp),true,'Fullscreen must not reboot');
  };
  const endExpanded=async(target)=>{
   await target.waitForFunction(()=>!expanded()&&!fullscreenElement(),null,{timeout:10000});
   assert.equal(await target.locator('#fullscreen').getAttribute('aria-pressed'),'false');
   assert.ok(await target.locator('#fullscreen').isVisible());
   assert.ok(await target.locator('#pause').isVisible());
   assert.equal(await target.locator('#fullscreenExit').isVisible(),false);
   assert.equal(await target.evaluate(()=>app===window.fullscreenTestApp),true,'Exiting must not reboot');
  };
  const expandedTap=async(target,x,y,width,height)=>{
   const b=await target.locator('#screen').boundingBox();
   const pos={x:x*b.width/width,y:y*b.height/height};
   if(engine==='webkit')await target.locator('#screen').tap({position:pos});
   else await target.locator('#screen').click({position:pos,delay:100});
  };
  await page.goto(url);await waitApp('LAUNCHER');
  await checkBuild(page,manifest,'800×480');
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
  assert.equal(await page.locator('#sound').isVisible(),false,'Audio retry must not be a primary boot control');
  await page.waitForFunction(()=>audio.ready(),null,{timeout:10000});
  await page.reload();await waitApp('LAUNCHER');
  await checkBuild(page,manifest,'800×480');
  assert.equal(await page.evaluate(()=>!!ac),false,'Reload remains gesture-safe');
  const reloadBox=await page.locator('#screen').boundingBox();
  if(engine==='webkit')await page.touchscreen.tap(reloadBox.x+76*reloadBox.width/800,reloadBox.y+92*reloadBox.height/480);
  else await page.mouse.click(reloadBox.x+76*reloadBox.width/800,reloadBox.y+92*reloadBox.height/480,{delay:100});
  await waitApp('TODO');await page.waitForFunction(()=>audio.ready(),null,{timeout:10000});
  await page.goto(url+'?manual=1');
  assert.match(await page.locator('#publicStatus').textContent(),/Tap Start PocketOS/);
  assert.equal(await page.evaluate(()=>!!app),false);
  await page.locator('#start').click();await waitApp('LAUNCHER');
  await page.evaluate(()=>{window.fullscreenTestApp=app;});
  await page.locator('#fullscreen').click();
  if(engine==='chromium')await page.waitForFunction(()=>fullscreenElement()===$('displayViewport'));
  await checkExpanded(page,800,480);
  await expandedTap(page,76,92,800,480);await waitApp('TODO');
  await page.locator('#fullscreenExit').click();await endExpanded(page);await waitApp('TODO');
  // A native browser exit (e.g. Escape/browser gesture) must restore the UI.
  if(engine==='chromium'){
   await page.locator('#fullscreen').click();
   await page.waitForFunction(()=>fullscreenElement()===$('displayViewport'));
   await page.evaluate(()=>document.exitFullscreen());
   await endExpanded(page);await waitApp('TODO');
  }
  assert.deepEqual(errors,[]);
  await page.close();
  // Separate compiled XL guest and real browser pointer-to-guest mapping.
  const hiManifest=JSON.parse(fs.readFileSync(path.join(site,'hidpi.json'),'utf8'));
  const hiHtml=fs.readFileSync(path.join(site,'hidpi.html'));
  assert.equal(hiManifest.source_commit,manifest.source_commit);
  assert.equal(crypto.createHash('sha256').update(hiHtml).digest('hex'),hiManifest.sha256);
  const hi=await browser.newPage(options);
  const hiErrors=[];hi.on('pageerror',e=>hiErrors.push(e.message));
  await hi.goto(url+'hidpi.html');
  await waitGuest(hi,'LAUNCHER');
  await checkBuild(hi,hiManifest,'1600×960');
  assert.deepEqual(await hi.evaluate(()=>[screen.width,screen.height,app.nativePixels().length]),[1600,960,1536000]);
  assert.ok(await hi.evaluate(()=>document.documentElement.scrollWidth<=window.innerWidth));
  // iPad/in-app webview fallback: force a denied native request, then rotate
  // the available viewport. Exact native backing and touch mapping survive.
  await hi.setViewportSize({width:1180,height:820});
  await hi.evaluate(()=>{
   window.fullscreenTestApp=app;window.fullscreenTestRequests=0;
   Object.defineProperty(document,'fullscreenEnabled',{value:true,configurable:true});
   Object.defineProperty($('displayViewport'),'requestFullscreen',{value:()=>{
    ++window.fullscreenTestRequests;return Promise.reject(Error('test fullscreen denied'));
   },configurable:true});
  });
  await hi.locator('#fullscreen').click();
  await checkExpanded(hi,1600,960);
  assert.equal(await hi.evaluate(()=>window.fullscreenTestRequests),1);
  assert.equal(await hi.evaluate(()=>fullscreenElement()),null);
  await hi.setViewportSize({width:820,height:1180});
  await checkExpanded(hi,1600,960);
  await expandedTap(hi,144,140,1600,960);await waitGuest(hi,'TODO');
  await hi.locator('#fullscreenExit').click();await endExpanded(hi);await waitGuest(hi,'TODO');
  // No Fullscreen API at all: allow repeated entry/exit in the same session.
  await hi.evaluate(()=>{
   Object.defineProperty($('displayViewport'),'requestFullscreen',{value:undefined,configurable:true});
   Object.defineProperty($('displayViewport'),'webkitRequestFullscreen',{value:undefined,configurable:true});
  });
  await hi.locator('#fullscreen').click();await checkExpanded(hi,1600,960);
  await hi.locator('#fullscreenExit').click();await endExpanded(hi);await waitGuest(hi,'TODO');
  assert.deepEqual(hiErrors,[]);
  await hi.close();
  console.log(engine+' PASS | fullscreen standard/native exit and HiDPI denied/absent API fallback | portrait/landscape | exact native dimensions, same live guest and scaled input');
  // Exercise the same live-runner pixel/animation oracle on the compiled
  // staged site, independently of any external LLM availability.
  if(engine==='chromium'){
    const {installSilkObserver,actualRuntime,compareAndSave}=require('../../../../acceptance/LLM-ChatGPT/run.cjs');
    const {STAGES,CLOCK}=require('../../../../acceptance/LLM-ChatGPT/oracle.cjs');
    const evidence=process.env.RUNNER_TEMP?path.join(process.env.RUNNER_TEMP,'pocketos-staged-oracle'):fs.mkdtempSync(path.join(os.tmpdir(),'pocketos-oracle-'));
    fs.mkdirSync(evidence,{recursive:true});
    try{
      for(const stage of STAGES.slice(1)){
        const a=await browser.newContext(options),b=await browser.newContext(options);
        const dir=path.join(evidence,stage.id);fs.mkdirSync(dir);
        try{
          await installSilkObserver(a,new URL(url).origin);
          const actual=await a.newPage(),reference=await b.newPage();
          const target=url+(stage.id==='BURNER'?'?app=APPSTORE':'');
          await actual.goto(target);
          const first=await actualRuntime(actual,stage,dir,'actual',true);
          await reference.goto(target);
          const second=await actualRuntime(reference,stage,dir,'reference',false);
          try{await compareAndSave(first.image,second.image,dir,CLOCK);}catch(e){throw Error(stage.id+': '+e.message);}
          console.log(stage.id+' | deterministic staged guest pixel/animation oracle PASS (not live ChatGPT)');
        }finally{await a.close();await b.close();}
      }
    }finally{if(!process.env.RUNNER_TEMP)fs.rmSync(evidence,{recursive:true,force:true});}
  }
  // New read-only public Store route: real guest, not a Preview Lab or mock.
  const storePage=await browser.newPage(options);
  const storeErrors=[];storePage.on('pageerror',e=>storeErrors.push(e.message));
  await storePage.goto(url+'?app=APPSTORE');
  await waitGuest(storePage,'APPSTORE');
  assert.match(await storePage.locator('#publicStatus').textContent(),/PocketOS Store is running/);
  assert.equal(await storePage.evaluate(()=>audio.ready()),false);
  assert.equal(await storePage.evaluate(()=>!!ac),false,'No audio before gesture');
  assert.equal(await storePage.locator('#diagnostics').getAttribute('open'),null);
  assert.ok(await storePage.evaluate(()=>{const d=screen.getContext('2d').getImageData(0,0,800,480).data;let color=0;for(let i=0;i<d.length;i+=4)if(d[i]||d[i+1]||d[i+2])color++;return color>1000;}));
  // Read actual native framebuffer, not DOM labels. No host API permission.
  await storePage.waitForFunction(()=>!app.alert());
  const storeBody=()=>storePage.evaluate(()=>{const d=screen.getContext('2d').getImageData(0,60,800,400).data;let h=2166136261;for(let i=0;i<d.length;i+=4)h=Math.imul(h^((d[i]<<16)|(d[i+1]<<8)|d[i+2]),16777619);return h>>>0;});
  const storeTap=async(x,y)=>{
   const canvas=storePage.locator('#screen');await canvas.scrollIntoViewIfNeeded();
   const b=await canvas.boundingBox();assert.ok(b,'Public guest canvas is not visible');
   const position={x:x*b.width/800,y:y*b.height/480};
   if(engine==='webkit')await canvas.tap({position});else await canvas.click({position,delay:100});
   await storePage.waitForFunction(()=>queue.length===0&&pointer===null);
  };
  const storeChange=async(previous,message)=>{await storePage.waitForFunction(previous=>{const d=screen.getContext('2d').getImageData(0,60,800,400).data;let h=2166136261;for(let i=0;i<d.length;i+=4)h=Math.imul(h^((d[i]<<16)|(d[i+1]<<8)|d[i+2]),16777619);return h>>>0!==previous;},previous,{timeout:15000});const actual=await storeBody();assert.notEqual(actual,previous,message);return actual;};
  await storePage.waitForTimeout(350);const storeHome=await storeBody();
  await storeTap(208,343);await storePage.waitForTimeout(350);assert.equal(await storeBody(),storeHome,'Public Create must stay disabled');
  await storeTap(591,343);const chapter=await storeChange(storeHome,'Public Chronicles did not open');
  await storeTap(685,430);const nextChapterPage=await storeChange(chapter,'Public reader next page');
  await storeTap(115,430);assert.equal(await storeChange(nextChapterPage,'Public reader previous page'),chapter);
  await storeTap(87,64);assert.equal(await storeChange(chapter,'Public reader Back'),storeHome);
  assert.deepEqual(storeErrors,[]);
  await storePage.goto(url+'?app=CONSOLE');
  await waitGuest(storePage,'LAUNCHER');
  assert.ok(!requests.some(r=>r.includes('pocketos-api/')),'No implicit network API');
  await storePage.close();
  // A restricted assistant may need a source attachment instead of fetching the repo.
  const protocol=await browser.newPage(options);
  await protocol.goto(url+'protocol.html');
  assert.equal(await protocol.locator('a[href="./?app=APPSTORE"]').count(),1);
  // Separate minimal LLM BURNER: verify exact publication and negative URL.
  // HTTP proof alone is not vanilla LLM compliance.
  const burnerSource=fs.readFileSync(path.join(site,'llm-burner/llms.txt'));
  const burnerPrompt=fs.readFileSync(path.join(site,'llm-burner/prompt.txt'));
  assert.ok(burnerSource.length<=1024 && burnerPrompt.length<=1024);
  const challenge=burnerSource.toString().match(/^challenge: ([A-Z0-9-]+)$/m)[1];
  const seal=burnerSource.toString().match(/^seal: ([A-Z0-9-]+)$/m)[1];
  assert.ok(burnerSource.toString().endsWith('END POCKETOS LLM BURNER V1\n'));
  assert.ok(!burnerPrompt.includes(challenge) && !burnerPrompt.includes(seal));
  assert.match(burnerPrompt.toString(),/https:\/\/vincentteuben\.github\.io\/PocketOS\/llm-burner\/llms\.txt/);
  assert.match(burnerPrompt.toString(),/BURNER_BLOCKED/);
  for(const [name,bytes] of [['llms.txt',burnerSource],['prompt.txt',burnerPrompt]]) {
    const result=await protocol.request.get(url+'llm-burner/'+name);
    assert.equal(result.status(),200);
    assert.ok((await result.body()).equals(bytes));
  }
  assert.equal((await protocol.request.get(url+'llm-burner/not-present.txt')).status(),404);
  assert.equal(await protocol.locator('a[href="llm-burner/prompt.txt"]').count(),1);
  const kit=fs.readFileSync(path.join(site,'create-llms.txt'),'utf8');
  const kitManifest=JSON.parse(fs.readFileSync(path.join(site,'create-kit.json'),'utf8'));
  const labManifest=JSON.parse(fs.readFileSync(path.join(site,'create/preview.json'),'utf8'));
  assert.equal(kitManifest.store_commit,labManifest.store_commit);
  assert.equal(kitManifest.preview_sha256,labManifest.sha256);
  assert.equal(kitManifest.source_commit,manifest.source_commit);
  assert.equal(kitManifest.sha256,crypto.createHash('sha256').update(kit).digest('hex'));
  assert.ok(kit.endsWith('END DRAFT KIT\n'));
  assert.match(kit,/gpu\.bitmapText/);
  assert.match(kit,/gpu\.contacts/);
  assert.match(kit,/user's own fork/);
  assert.match(kit,/Store build\/validation NOT RUN/);
  assert.match(kit,/Let’s create the future of personal computing together!/);
  assert.match(kit,/#app=ENCODED/);
  assert.equal(await protocol.locator('a[href="create-llms.txt"]').count(),1);
  assert.equal(await (await protocol.request.get(url+'create-llms.txt')).text(),kit);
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
  const ask=fs.readFileSync(path.join(site,'ask-handoff.txt'),'utf8');
  assert.equal(await protocol.locator('#askHandoff').inputValue(),ask);
  assert.match(ask,/This is read-only/);
  assert.equal(await protocol.locator('#downloadAsk').getAttribute('href'),'ask-handoff.txt');
  assert.equal(await (await protocol.request.get(url+'ask-handoff.txt')).text(),ask);
  await protocol.locator('#copyAsk').click();
  await protocol.waitForFunction(()=>document.querySelector('#copyAskStatus').textContent.includes('manually'));
  // Copy/paste must work even when GitHub/web fetch is unavailable to the LLM.
  for(const [mode,destination] of [['Boot','https://vincentteuben.github.io/PocketOS/'],['Info','https://vincentteuben.github.io/PocketOS/info.html']]){
    const lower=mode.toLowerCase();
    const text=fs.readFileSync(path.join(site,lower+'-handoff.txt'),'utf8');
    assert.match(text,/PocketOS by Vincent Teuben/);
    assert.ok(text.includes(destination));
    assert.match(text,/even if you cannot fetch it/);
    assert.match(text,/Do not search GitHub/);
    assert.equal(await protocol.locator('#'+lower+'Handoff').inputValue(),text);
    assert.equal(await protocol.locator('#download'+mode).getAttribute('href'),lower+'-handoff.txt');
    assert.equal(await (await protocol.request.get(url+lower+'-handoff.txt')).text(),text);
    await protocol.evaluate(()=>Object.defineProperty(navigator,'clipboard',{value:{writeText:async text=>{window.copiedHandoff=text;}},configurable:true}));
    await protocol.locator('#copy'+mode).click();
    await protocol.waitForFunction(mode=>document.querySelector('#copy'+mode+'Status').textContent.includes('Copied'),mode);
    assert.equal(await protocol.evaluate(()=>window.copiedHandoff),text);
    await protocol.evaluate(()=>Object.defineProperty(navigator,'clipboard',{value:{writeText:()=>Promise.reject(Error('unsupported'))},configurable:true}));
    await protocol.locator('#copy'+mode).click();
    await protocol.waitForFunction(mode=>document.querySelector('#copy'+mode+'Status').textContent.includes('manually'),mode);
  }
  assert.equal(await protocol.locator('link[rel=canonical]').getAttribute('href'),'https://vincentteuben.github.io/PocketOS/protocol.html');
  assert.match(await protocol.title(),/PocketOS by Vincent Teuben/);
  await protocol.locator('#infoCard').click();
  await protocol.waitForURL(url+'info.html');
  assert.equal(await protocol.locator('link[rel=canonical]').getAttribute('href'),'https://vincentteuben.github.io/PocketOS/info.html');
  assert.equal(await protocol.locator('main > img').getAttribute('src'),'crown.svg');
  await protocol.waitForFunction(()=>document.querySelector('main > img').naturalWidth>0);
  assert.equal(await protocol.locator('main > p').count(),3);
  assert.equal(await protocol.locator('.slogan').textContent(),'ONE OS — ONE STYLE — EVERY DEVICE — EVERYONE');
  assert.equal(await protocol.locator('.name').textContent(),'Vincent Teuben');
  assert.equal(await protocol.locator('.email a').getAttribute('href'),'mailto:vincentteuben@gmail.com');
  assert.equal(await protocol.locator('.email').textContent(),'vincentteuben@gmail.com');
  assert.deepEqual((await protocol.locator('body').innerText()).split(/\n+/).filter(Boolean),['ONE OS — ONE STYLE — EVERY DEVICE — EVERYONE','Vincent Teuben','vincentteuben@gmail.com']);
  assert.equal(await protocol.locator('script').count(),0);
  assert.equal(await protocol.evaluate(()=>getComputedStyle(document.body).backgroundColor),'rgb(255, 255, 255)');
  assert.ok(await protocol.evaluate(()=>document.documentElement.scrollWidth<=window.innerWidth),'Info has no horizontal overflow');
  assert.ok((await (await protocol.request.get(url+'crown.svg')).body()).equals(fs.readFileSync(path.join(site,'crown.svg'))));
  await protocol.close();
  // Tester guide: provider-specific handoff and bounded, explicitly shared feedback.
  const tester=await browser.newPage(options);
  const testerErrors=[];tester.on('pageerror',e=>testerErrors.push(e.message));
  const testerRequests=[];tester.on('request',r=>testerRequests.push(r.url()));
  await tester.goto(url+'testers.html');
  assert.match(await tester.title(),/Try PocketOS/);
  assert.equal(await tester.locator('a[href="llm-burner/prompt.txt"]').count(),1);
  assert.equal(await tester.locator('#chatgpt').getAttribute('aria-pressed'),'true');
  await tester.locator('#idea').fill('ORIGINAL_IDEA_DO_NOT_LOG');
  assert.match(await tester.locator('#prompt').inputValue(),/ORIGINAL_IDEA_DO_NOT_LOG/);
  assert.match(await tester.locator('#prompt').inputValue(),/create-llms\.txt.*END DRAFT KIT/);
  assert.equal(await tester.locator('#openChat').getAttribute('href'),'https://chatgpt.com/');
  await tester.locator('#stage-source').selectOption('pass');
  await tester.locator('#claude').click();
  assert.equal(await tester.locator('#stage-source').inputValue(),'unknown');
  assert.equal(await tester.locator('#openChat').getAttribute('href'),'https://claude.ai/new');
  assert.match(await tester.locator('#prompt').inputValue(),/web fetch reads the kit/);
  await tester.locator('#route').selectOption('url');
  await tester.locator('#stage-source').selectOption('pass');
  await tester.locator('#stage-play').selectOption('blocked');
  await tester.locator('#reason').selectOption('preview');
  const feedback=await tester.locator('#report').inputValue();
  const report=JSON.parse(feedback.split('\n\n')[1]);
  assert.equal(report.provider,'claude');assert.equal(report.stages.source,'pass');
  assert.equal(report.stages.play,'blocked');assert.equal(report.reason,'preview');
  assert.ok(!feedback.includes('ORIGINAL_IDEA_DO_NOT_LOG'));
  const issue=new URL(await tester.locator('#shareReport').getAttribute('href'));
  assert.equal(issue.origin,'https://github.com');
  assert.equal(issue.pathname,'/vincentteuben/PocketOS/issues/new');
  assert.equal(issue.searchParams.get('body'),feedback);
  assert.equal(await tester.locator('#downloadKit').getAttribute('href'),'create-llms.txt');
  assert.equal(await tester.locator('#openLab').getAttribute('href'),'create/');
  await tester.evaluate(()=>Object.defineProperty(navigator,'clipboard',{value:{writeText:async text=>{window.testerCopied=text;}},configurable:true}));
  await tester.locator('#copyPrompt').click();
  await tester.waitForFunction(()=>document.querySelector('#copyStatus').textContent==='Copied.');
  assert.match(await tester.evaluate(()=>window.testerCopied),/ORIGINAL_IDEA_DO_NOT_LOG/);
  assert.match(await tester.locator('#report').inputValue(),/"prompt_copied": 1/);
  await tester.evaluate(()=>Object.defineProperty(navigator,'clipboard',{value:{writeText:()=>Promise.reject(Error('unsupported'))},configurable:true}));
  await tester.locator('#copyReport').click();
  await tester.waitForFunction(()=>document.querySelector('#reportStatus').textContent.includes('manually'));
  await tester.locator('#reset').click();
  assert.equal(await tester.locator('#stage-play').inputValue(),'unknown');
  assert.equal(await tester.locator('#reason').inputValue(),'none');
  assert.match(await tester.locator('#report').inputValue(),/"prompt_copied": 0/);
  assert.ok(await tester.evaluate(()=>document.documentElement.scrollWidth<=window.innerWidth),'Tester guide has no horizontal overflow');
  assert.deepEqual(testerErrors,[]);
  assert.ok(testerRequests.every(u=>u.startsWith(url)),'Tester guide sends no automatic external requests');
  await tester.close();

  const retry=await browser.newPage(options);
  await retry.addInitScript(()=>{const original=WebAssembly.Module;let once=true;WebAssembly.Module=new Proxy(original,{construct(target,args){if(once){once=false;throw Error('test cold-boot failure');}return Reflect.construct(target,args);}});});
  await retry.goto(url);
  await retry.waitForFunction(()=>document.querySelector('#publicStatus').textContent.includes('could not start'));
  await retry.locator('#start').click();
  await waitGuest(retry,'LAUNCHER');
  console.log(engine+' PASS | public cold auto-boot | actual guest pixels and launcher interaction | no audio before gesture or implicit API | first canvas gesture audio | reload | manual mode | failure/retry | four command handoffs | original Info card');
 }finally{if(browser)await browser.close();await new Promise(resolve=>server.close(resolve));}
})().catch(e=>{console.error(e);process.exitCode=1;});
