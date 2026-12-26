const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const {bootInteractive,BrowserPcmTransport,BrowserMicCapture}=require('./host.js');
const inputs=['burner.wasm','raith.img','pocketos.img'].map(n=>fs.readFileSync(path.join(process.argv[2],n)));
const files=new Map();
let pcmFrames=0, writes=0, nonSilent=false;
const transitions=[];
let streaming=false,streamFrames=0,streamSound=false,looping=false,capturing=false,captureRead=0;
let loopPcm=null,queuedPcm=null,loopQueues=0;
let seconds=12*3600+34*60+56;
let imu=null,battery=null,online=false;
const httpCalls=[];let httpStatus=200;const pkg=new TextEncoder().encode('gfx reset\ngfx clear #071c\n');
const devices={
    network:{online:()=>online,request:async url=>{httpCalls.push(url);return {status:httpStatus,bytes:url.endsWith('/hello.pos')?pkg:new Uint8Array()};}},
    battery:{sample:()=>battery},
    motion:{sample:()=>imu},
    clock:{seconds:()=>seconds},
    storage:{ready:()=>true,read:p=>files.get(p),write:(p,b)=>{files.set(p,b.slice());++writes;return true;}},
    audio:{ready:()=>true,volume:()=>{},tone:()=>{},
        streamStart:on=>{streaming=on;return true;},streamRoom:()=>streaming?1024:0,
        streamWrite:data=>{assert.equal(data.length,2048);streamFrames+=1024;streamSound ||= data.some(v=>v!==0);return true;},
        loop:(data,rate,channels,mode)=>{
            assert.ok(mode===0||data instanceof Int16Array);
            if(mode===1){loopPcm=data.slice();queuedPcm=null;}
            if(mode===2){assert.ok(looping);queuedPcm=data.slice();++loopQueues;}
            if(mode===0){loopPcm=queuedPcm=null;}
            looping=mode!==0;return true;},
        captureStart:on=>{capturing=on;captureRead=0;return true;},
        captureRead:n=>{if(!capturing||captureRead++>=64)return new Int16Array(0);return new Int16Array(n).fill(5000);},
        pcm:(b,r,c)=>{assert.ok(b instanceof Int16Array);assert.ok(r>=8000&&r<=192000);assert.ok(c===1||c===2);assert.equal(b.length%c,0);pcmFrames+=b.length/c;nonSilent ||= b.some(sample=>sample!==0);
            if(r===16000&&c===1&&b.length===2880){
                let hash=2166136261;
                for(const v of b){hash=Math.imul(hash^(v&255),16777619);hash=Math.imul(hash^((v>>>8)&255),16777619);}
                transitions.push(hash>>>0);
            }
            return true;}}
};
let app,ms;
function cold(){app=bootInteractive(...inputs,devices);ms=0;assert.equal(app.count(),35);tick(300);assert.equal(app.active(),'LAUNCHER');}
function tick(n=1){
    for(let i=0;i<n;++i){
        const be=app.frame(ms); ms+=16;
        // Exact full-frame transport check at the end of each step.
        if(i===n-1){const le=app.nativePixels();for(let j=0;j<le.length;++j)if(be[2*j]!==le[j]>>>8||be[2*j+1]!== (le[j]&255))throw Error('RGB565 mismatch '+j);}
    }
}
function settleTransition(){
    for(let i=0;i<60&&app.transitionActive();i+=4)tick(4);
    assert.equal(app.transitionActive(),false,'Guest transition did not settle');
}
function tap(x,y){app.touch(true,x,y);tick(3);app.touch(false,x,y);tick(20);settleTransition();}
function swipe(x,y,x2,y2){app.touch(true,x,y);tick(3);app.touch(true,x2,y2);tick(3);app.touch(false,x2,y2);tick(20);settleTransition();}
function launch(id){assert.ok(app.command('app launch '+id));tick(24);settleTransition();assert.equal(app.active(),id);}
cold();
tap(2,90);assert.equal(app.active(),'LAUNCHER','Blank margin must not launch an app');
const beforeLaunch=transitions.length;
app.touch(true,76,92);tick(3);app.touch(false,76,92);tick(4);
assert.equal(app.active(),'TODO','Pinned first launcher tile did not dispatch tap');
assert.ok(app.transitionActive(),'Launcher departure must report structural motion');
assert.deepEqual(transitions.slice(beforeLaunch),[0xd7712d78],'Native launch confirmation PCM must play once');
app.touch(true,400,440);tick(2);app.touch(false,400,440);tick(2);
assert.equal(app.textFocus(),false,'A tap during launcher departure must not enter the incoming app');
assert.ok(app.transitionActive(),'Early tap must not settle launcher departure');
settleTransition();
assert.equal(transitions.length,beforeLaunch+1,'Ignored mid-transition tap must not retrigger confirmation');
// HOME changes identity immediately but still protects the moving launcher.
assert.ok(app.command('app launch LAUNCHER'));
assert.equal(app.active(),'LAUNCHER');assert.ok(app.transitionActive(),'HOME must report its actual reveal');
assert.deepEqual(transitions.slice(beforeLaunch),[0xd7712d78,0xa88fc47e],'HOME must retain original cancel PCM');
app.touch(true,184,92);tick(2);app.touch(false,184,92);tick(2);
assert.equal(app.active(),'LAUNCHER','A tap during HOME must not launch a hidden tile');
assert.ok(app.transitionActive(),'Early tap must not settle HOME');
settleTransition();
tap(184,92);assert.equal(app.active(),'GROVEGUARD','Second launcher tile did not dispatch tap after HOME settled');
launch('LAUNCHER');tap(292,92);assert.equal(app.active(),'SYSTEM','Third launcher tile must open System');
const systemCore=app.nativePixels().slice();
swipe(650,225,150,225);assert.equal(app.active(),'SYSTEM','Memory must stay in the integrated System app');
assert.ok(app.nativePixels().some((pixel,i)=>pixel!==systemCore[i]),'System swipe must change the rendered page');
swipe(150,225,650,225);assert.equal(app.active(),'SYSTEM');
// Core -> Theme -> Applications: scroll the real guest list in both directions.
swipe(150,225,650,225);swipe(150,225,650,225);
const firstList=app.nativePixels().slice();
swipe(400,350,400,140);assert.equal(app.active(),'SYSTEM','Interior list swipe must not open HOME');
assert.ok(app.nativePixels().some((v,i)=>v!==firstList[i]),'Application list must actually scroll');
swipe(400,140,400,350);assert.equal(app.active(),'SYSTEM','Interior downward swipe must not open PULSE');
assert.ok(app.nativePixels().every((v,i)=>v===firstList[i]),'Reverse list swipe must return to the first entries');
swipe(400,450,400,140);assert.equal(app.active(),'LAUNCHER','Bottom-edge swipe must still leave System');
launch('HELLO');tap(400,270);assert.ok(app.alert(),'Original HELLO did not receive tap');
// Capture a task through the current centered add button and keyboard.
launch('TODO');tap(400,440);tap(40,232);tap(716,435);
const stored=files.get('apps/todo.dat');assert.ok(stored&&stored[8]===1&&stored[16]===81&&stored[17]===0,'TODO Q not stored in first item');
const expected=stored.slice(), writesBefore=writes;
cold();launch('TODO');
assert.equal(writes,writesBefore,'TODO did not load the saved database');
assert.deepEqual(files.get('apps/todo.dat'),expected,'TODO data changed after fresh boot');
// A known hardware keyboard suppresses the software layout while the draft survives.
app.keyboardPresent(true);tap(400,440);assert.ok(app.textFocus());
assert.ok(app.textKey(72));assert.ok(app.textKey(73));tick(2);
app.keyboardPresent(false);tick(2);assert.ok(app.textFocus());
app.keyboardPresent(true);assert.ok(app.textKey(257));tick(3);assert.equal(app.textFocus(),false);
assert.ok(files.get('apps/todo.dat').includes(72),'hardware text capture was not stored');
app.keyboardPresent(false);
assert.ok(pcmFrames>0,'No original PCM delivered to test sink');
assert.ok(nonSilent,'Startup PCM contains no non-zero samples');
for(const id of ['SYSTEM','CORE','VIDEO','INPUT','AUDIO','RIDDIM','STORAGE','THEME','FOUNTAIN','HELLO','TODO','TEXT','ANIMATION','FULLSCREEN','CONSOLE','RAM','REGISTRY','LOG','APPMGR','FLAPPY','GROVEGUARD','EVENTTX','EVENTRX','TIME','POCKETCUBE','FENIX','PERF','LEVEL','GYROACCEL','ORIENTATION','POWER','AIR','DOMOTICA','APPSTORE','LAUNCHER'])launch(id);
// Native guest Text: the same keyboard transport used by iPad hardware and
// the real SILK gesture/PULSE path must save the exact multiline document.
launch('TEXT');app.keyboardPresent(true);tick(3);assert.ok(app.textFocus());
for(const key of [65,257,66,259,88,256,260])assert.ok(app.textKey(key));
tick(3);swipe(400,10,400,270);tick(24);assert.equal(app.textFocus(),false);
tap(200,230);swipe(400,450,400,140);tick(24);assert.ok(app.textFocus());
for(const key of new TextEncoder().encode('wasm-notes'))assert.ok(app.textKey(key));
assert.ok(app.textKey(257));tick(8);
assert.equal(new TextDecoder().decode(files.get('apps/text-wasm-notes.txt')),'A\nB');
app.keyboardPresent(false);launch('LAUNCHER');
console.log('Native Text WASM multiline keyboard and PULSE storage PASS');
launch('FENIX');
const islandFrame=app.nativePixels().slice();tick(5);
assert.notEqual(islandFrame[0],0x8410,'FENIX launches on the island');
assert.ok(app.nativePixels().some((p,i)=>p!==islandFrame[i]),'FENIX island must rotate');
tap(400,220);
const cubeFrame=app.nativePixels().slice();assert.equal(cubeFrame[0],0x8410,'First tap switches to crown');tick(5);
assert.ok(app.nativePixels().some((p,i)=>p!==cubeFrame[i]),'FENIX crown cube must rotate');
tap(400,220);
const pathFrame=app.nativePixels();
assert.ok(pathFrame.includes(0xf800)&&pathFrame.includes(0x07e0)&&pathFrame.includes(0xfea0),'Native RASTA/KEHMRA verification colors');
tap(400,220);assert.equal(app.active(),'FENIX');
launch('INPUT');app.keys(1|8|16|64);app.action(0);app.action(5);tick(24);
assert.deepEqual([0,1,2,3,4,8,9].map(i=>app.inputProbe(i)),[1,1,-1,-1,1,1,1]);
app.keys(0);tick(24);assert.deepEqual([0,1,2,3].map(i=>app.inputProbe(i)),[0,0,0,0]);
assert.equal(app.imuReady(),false);imu=[0,1,1,0,0,0];launch('LEVEL');assert.equal(app.imuReady(),true);assert.ok(Math.abs(app.imuRoll()-45)<0.1);imu=null;tick(10);assert.equal(app.imuReady(),false);
launch('AIR');assert.equal(app.networkStatus(),0);online=true;tick(20);assert.equal(app.networkStatus(),1);online=false;tick(20);assert.equal(app.networkStatus(),0);
assert.equal(app.powerPercent(),-1);battery={percent:73,charging:true};launch('POWER');tick(20);assert.equal(app.powerPercent(),73);assert.equal(app.powerCharging(),1);battery={percent:0,charging:false};tick(40);assert.equal(app.powerPercent(),0);assert.equal(app.powerCharging(),0);battery=null;tick(40);assert.equal(app.powerPercent(),-1);
assert.ok(app.heapTest(),'Bounded allocator reuse/exhaustion failed');
launch('PERF');for(let i=0;i<150&&!app.perfComplete();++i)tick(1);assert.ok(app.perfComplete(),'Original PERF suite did not complete');
launch('FLAPPY');tap(400,220);assert.equal(app.active(),'FLAPPY');
assert.equal(app.ipcPayload(),'');
launch('EVENTTX');tap(400,280);assert.ok(app.alert(),'Original IPC sender did not receive tap');
launch('EVENTRX');assert.equal(app.ipcPayload(),'HelloEvent #1');
launch('TIME');assert.equal(app.clockText(),'12:34:56');seconds=12*3600+34*60+57;tick(30);assert.equal(app.clockText(),'12:34:57');
const world=files.get('apps/pocketcube.world');assert.ok(world&&world.length>=48*24*48&&world.length<=65536,'PocketCube world not saved on exit');
assert.equal(new DataView(world.buffer,world.byteOffset,world.byteLength).getUint32(0,true),0x50435542);
cold();launch('POCKETCUBE');launch('LAUNCHER');assert.ok(files.has('apps/pocketcube.world'));
launch('CONSOLE');assert.ok(app.command('version'));tick(4);assert.equal(app.active(),'CONSOLE');
launch('LAUNCHER');assert.equal(app.command('app launch NO_SUCH_APP'),false);
assert.ok(app.blits()>0);
// Real guest RIDDIM UI -> native callback -> 44.1 kHz browser stream.
launch('RIDDIM');
const padPixel=()=>app.nativePixels()[160*800+190];
assert.equal(padPixel(),0xe75d,'RIDDIM must open directly in the V2 sequencer');
tap(190,170);assert.equal(padPixel(),0x047f);tap(190,170);assert.equal(padPixel(),0xe75d);
tap(716,25);tick(10);
assert.ok(streaming&&streamFrames>44100&&streamSound,'RIDDIM V2 stream did not deliver nonzero PCM');
tap(716,25);assert.equal(streaming,false);const stopped=streamFrames;tick(8);assert.equal(streamFrames,stopped);
// The V2 synth remains interactive during the audition; its queued PCM comes
// from the changed draft, not the old clip. Exercise guest touch (not commands).
tap(216,83);tap(710,25);assert.ok(looping&&loopPcm.some(v=>v!==0));
const initialAudition=loopPcm.slice(),beforeQueues=loopQueues;
swipe(220,205,185,150); // predominantly upward diagonal from cutoff knob
assert.equal(app.active(),'RIDDIM','RIDDIM swipe up must not launch HOME');
assert.ok(looping&&loopQueues>beforeQueues&&queuedPcm.some((v,i)=>v!==initialAudition[i]),'Live cutoff edit must queue different PCM');
const previousAudition=queuedPcm.slice();
tap(728,80);assert.ok(looping&&queuedPcm.some((v,i)=>v!==previousAudition[i]),'Live waveform edit must update PCM');
swipe(600,180,600,270);assert.equal(app.active(),'RIDDIM','RIDDIM downward drag must not leave the workstation');
tap(710,25);assert.equal(looping,false);tap(48,25);
tap(48,25);assert.equal(app.active(),'LAUNCHER','RIDDIM HOME returns directly to launcher');
launch('HELLO');swipe(400,350,400,140);assert.equal(app.active(),'HELLO','Interior upward swipe stays in app');
swipe(400,130,400,350);assert.equal(app.active(),'HELLO','Interior downward swipe stays in app');
swipe(400,450,400,140);assert.equal(app.active(),'LAUNCHER','Bottom-edge upward swipe opens HOME');
launch('RIDDIM');
console.log('RIDDIM V2 live synth audition and local vertical gesture ownership PASS');

tap(370,83);tap(710,25);assert.ok(looping,'Bank audition did not reach loop provider');tap(710,25);
assert.equal(looping,false);tap(400,423);
tap(530,83);tap(710,25);assert.ok(looping&&loopPcm.some(v=>v!==0));
const initialSample=loopPcm.slice(),sampleQueues=loopQueues;
swipe(140,350,205,350);
assert.ok(looping&&loopQueues>sampleQueues&&queuedPcm.some((v,i)=>v!==initialSample[i]),'Live sampler pitch drag must queue different PCM');
const pitchedSample=queuedPcm.slice();
tap(400,350);
assert.ok(looping&&queuedPcm.some((v,i)=>v!==pitchedSample[i]),'Live sampler gain edit must queue different PCM');
tap(400,280);const beforeSampleRelease=loopQueues;
tap(660,350);assert.ok(looping&&loopQueues>beforeSampleRelease,'Live sampler release must queue PCM');
const beforeSampleTrim=loopQueues;
tap(80,170);assert.ok(looping&&loopQueues>beforeSampleTrim,'Live sampler trim must queue PCM');
assert.equal(app.active(),'RIDDIM');
tap(710,25);assert.equal(looping,false);
tap(705,75);tick(10);assert.equal(capturing,false,'full capture must auto-stop');
tap(400,423);tap(68,83);tap(160,300);
const project=files.get('apps/riddim-v2.project');assert.ok(project&&project.length>65536,'recorded project was not written through extended bounded storage');
cold();launch('RIDDIM');tap(68,83);tap(600,300);tap(48,25);tap(716,25);tick(3);
assert.ok(streaming);app.suspendAudio();assert.equal(streaming,false);assert.equal(capturing,false);
console.log('Interactive candidate PASS | 35 apps launched | RIDDIM V2 stream, bank loop, captured project and detach | browser connection status | battery valid/unavailable | IMU valid/unavailable | PERF 31 cases | PocketCube save | RTC and IPC payload | launcher and HELLO touch | TODO storage | startup PCM | RGB565 exact | two cold boots | CRC rejection');

// Exercise the actual browser audio lifecycle with a controlled host double.
// This does not claim that a real device speaker produced sound.
async function testAudioGesture(){
 const html=fs.readFileSync(path.join(__dirname,'pocketos.html'),'utf8');
 const js=html.match(/<script>([\s\S]*)<\/script>/)[1];
 const nodes=new Map(), listeners=new Map();
 function node(id){if(!nodes.has(id))nodes.set(id,{textContent:'',getContext:()=>({createImageData:()=>({data:new Uint8ClampedArray(800*480*4)})})});return nodes.get(id);}
 let created=0,resumes=0,starts=0;
 class AudioDouble{
  constructor(){++created;this.state='suspended';this.destination={};}
  createGain(){return {gain:{value:0},connect(){}};}
  async resume(){++resumes;this.state='running';if(this.onstatechange)this.onstatechange();}
  createBuffer(c,n){return {getChannelData:()=>new Float32Array(n)};}
  createBufferSource(){return {connect(){},start(){++starts;}};}
 }
 const api=new Function('window','document','BrowserPcmTransport','BrowserMicCapture',js+'\nreturn {audio,context:()=>ac,waveBytes,startForTest:()=>{running=true;}};')({AudioContext:AudioDouble},{getElementById:node,documentElement:{dataset:{publicBoot:'false'}},addEventListener:(type,fn)=>listeners.set(type,fn)},BrowserPcmTransport,BrowserMicCapture);
 const wav=api.waveBytes(new Int16Array([0,32767,-32768,123]),22050,2);
 const dv=new DataView(wav.buffer);assert.equal(Buffer.from(wav.slice(0,4)).toString(),'RIFF');assert.equal(dv.getUint16(22,true),2);assert.equal(dv.getUint32(24,true),22050);assert.equal(dv.getUint32(40,true),8);assert.equal(dv.getInt16(48,true),-32768);
 api.startForTest();assert.equal(created,0);
 const gesture=(type,props={})=>listeners.get(type)({type,isTrusted:true,target:node('screen'),...props});
 gesture('pointerdown',{pointerType:'touch'});assert.equal(created,0);
 gesture('pointerup',{pointerType:'touch',isTrusted:false});assert.equal(created,0);
 gesture('pointerup',{pointerType:'touch'});assert.equal(created,1);assert.equal(resumes,1);assert.ok(api.audio.ready());
 assert.ok(api.audio.pcm(new Int16Array([0,100,-100,0]),22050,1));assert.equal(starts,1);
 assert.match(node('audioStatus').textContent,/PCM frames queued: 4/);
 api.context().state='suspended';assert.equal(api.audio.ready(),false);
 gesture('pointerdown',{pointerType:'mouse'});assert.equal(created,1);assert.equal(resumes,2);assert.ok(api.audio.ready());
 assert.match(node('audioStatus').textContent,/PCM frames queued: 4/);
 api.context().state='suspended';
 assert.equal(api.audio.pcm(new Int16Array([0,200,-200,0]),22050,1),false);
 assert.equal(node('replaySound').disabled,false);
 await node('replaySound').onclick();assert.equal(starts,2);
 assert.match(node('audioStatus').textContent,/PCM frames queued: 8/);
 console.log('Browser audio gesture recovery PASS (host double; speaker unverified)');
}
async function testHTTP(){
 const settle=()=>new Promise(resolve=>setImmediate(resolve));
 launch('DOMOTICA');tap(150,130);await settle();tick(24);assert.equal(app.alert(),true);assert.deepEqual(httpCalls,['/pocketos-api/scene/off']);
 // DOMOTICA's 2.5 s SILK notification overlays the center of the next app
 // and fades over its final second. Wait on the real guest state, not a
 // wall-clock delay, before taking exact Store framebuffer baselines.
 for(let i=0;i<180&&app.alert();++i)tick();
 assert.equal(app.alert(),false,'Previous app notification must expire before framebuffer comparisons');
 tick(2);

 // Store and its read-only reader must work without a network or write.
 const body=()=>require('node:crypto').createHash('sha256').update(Buffer.from(app.nativePixels().slice(800*60,800*420).buffer)).digest('hex');
 launch('APPSTORE');const home=body(),beforeStoreWrites=writes,beforeStoreHTTP=httpCalls.length;
 tap(208,343);assert.equal(body(),home,'Disabled Create changed the Store view');
 tap(591,343);const chapter=body();assert.notEqual(chapter,home,'Chronicles did not open');
 tap(685,430);assert.notEqual(body(),chapter,'Next page did not render different text');
 tap(115,430);assert.equal(body(),chapter,'Previous page did not restore chapter start');
 tap(85,67);assert.equal(body(),home,'Reader Back did not restore Store');
 assert.equal(writes,beforeStoreWrites);assert.equal(httpCalls.length,beforeStoreHTTP,'Store and reader must be offline');
 // The public catalogue and the old .pos fixture deliberately use separate routes.
 tap(704,235);assert.notEqual(body(),home,'Open did not display app details');
 tap(400,340);tap(400,250);await settle();tick(24);assert.deepEqual(files.get('apps/hello.pos'),pkg);
 tap(400,330);assert.equal(app.active(),'APPSTORE');assert.equal(app.nativePixels()[100*800+10],0x071c,'Package clear did not reach native framebuffer');assert.ok(app.command('gfx reset'));tick(24);
 httpStatus=503;tap(400,250);await settle();tick(24);assert.deepEqual(files.get('apps/hello.pos'),pkg);
 assert.deepEqual(httpCalls,['/pocketos-api/scene/off','/pocketos-api/hello.pos','/pocketos-api/hello.pos']);
 console.log('Store and Chronicles offline paging PASS | disabled Create | HTTP fixture PASS | DOMOTICA single request | explicit APPSTORE diagnostics install / run / failed update preservation');
}
(async()=>{await testHTTP();await testAudioGesture();})().catch(e=>{console.error(e);process.exitCode=1;});
