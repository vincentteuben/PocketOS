const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const {bootInteractive}=require('./host.js');
const inputs=['burner.wasm','raith.img','pocketos.img'].map(n=>fs.readFileSync(path.join(process.argv[2],n)));
const files=new Map();
let pcmFrames=0, writes=0, nonSilent=false;
let seconds=12*3600+34*60+56;
let imu=null,battery=null,online=false;
const httpCalls=[];let httpStatus=200;const pkg=new TextEncoder().encode('gfx reset\ngfx clear #071c\n');
const devices={
    network:{online:()=>online,request:async url=>{httpCalls.push(url);return {status:httpStatus,bytes:url.endsWith('/hello.pos')?pkg:new Uint8Array()};}},
    battery:{sample:()=>battery},
    motion:{sample:()=>imu},
    clock:{seconds:()=>seconds},
    storage:{ready:()=>true,read:p=>files.get(p),write:(p,b)=>{files.set(p,b.slice());++writes;return true;}},
    audio:{ready:()=>true,volume:()=>{},tone:()=>{},pcm:(b,r,c)=>{assert.ok(b instanceof Int16Array);assert.ok(r>=8000&&r<=192000);assert.ok(c===1||c===2);assert.equal(b.length%c,0);pcmFrames+=b.length/c;nonSilent ||= b.some(sample=>sample!==0);return true;}}
};
let app,ms;
function cold(){app=bootInteractive(...inputs,devices);ms=0;assert.equal(app.count(),31);tick(300);assert.equal(app.active(),'LAUNCHER');}
function tick(n=1){
    for(let i=0;i<n;++i){
        const be=app.frame(ms); ms+=16;
        // Exact full-frame transport check at the end of each step.
        if(i===n-1){const le=app.nativePixels();for(let j=0;j<le.length;++j)if(be[2*j]!==le[j]>>>8||be[2*j+1]!== (le[j]&255))throw Error('RGB565 mismatch '+j);}
    }
}
function tap(x,y){app.touch(true,x,y);tick(3);app.touch(false,x,y);tick(20);}
function launch(id){assert.ok(app.command('app launch '+id));tick(24);assert.equal(app.active(),id);}
cold();
tap(2,90);assert.equal(app.active(),'LAUNCHER','Blank margin must not launch an app');
tap(76,92);assert.equal(app.active(),'TODO','Pinned first launcher tile did not dispatch tap');
launch('LAUNCHER');tap(184,92);assert.equal(app.active(),'GROVEGUARD','Second launcher tile did not dispatch tap');
launch('LAUNCHER');tap(292,92);assert.equal(app.active(),'CORE','Third launcher tile did not dispatch tap');
launch('HELLO');tap(400,270);assert.ok(app.alert(),'Original HELLO did not receive tap');
// Capture a task through the current centered add button and keyboard.
launch('TODO');tap(400,440);tap(44,189);tap(716,435);
const stored=files.get('apps/todo.dat');assert.ok(stored&&stored[8]===1&&stored[16]===81&&stored[17]===0,'TODO Q not stored in first item');
const expected=stored.slice(), writesBefore=writes;
cold();launch('TODO');
assert.equal(writes,writesBefore,'TODO did not load the saved database');
assert.deepEqual(files.get('apps/todo.dat'),expected,'TODO data changed after fresh boot');
assert.ok(pcmFrames>0,'No original PCM delivered to test sink');
assert.ok(nonSilent,'Startup PCM contains no non-zero samples');
for(const id of ['CORE','VIDEO','INPUT','AUDIO','STORAGE','THEME','FOUNTAIN','HELLO','TODO','ANIMATION','FULLSCREEN','CONSOLE','RAM','REGISTRY','LOG','APPMGR','FLAPPY','GROVEGUARD','EVENTTX','EVENTRX','TIME','POCKETCUBE','PERF','LEVEL','GYROACCEL','ORIENTATION','POWER','AIR','DOMOTICA','APPSTORE','LAUNCHER'])launch(id);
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
console.log('Interactive candidate PASS | 31 apps launched | browser connection status | battery valid/unavailable | IMU valid/unavailable | PERF 31 cases | PocketCube save | RTC and IPC payload | launcher and HELLO touch | TODO storage | startup PCM | RGB565 exact | two cold boots | CRC rejection');

// Exercise the actual browser audio lifecycle with a controlled host double.
// This does not claim that a real device speaker produced sound.
async function testAudioGesture(){
 const html=fs.readFileSync(path.join(__dirname,'pocketos.html'),'utf8');
 const js=html.match(/<script>([\s\S]*)<\/script>/)[1];
 const nodes=new Map();
 function node(id){if(!nodes.has(id))nodes.set(id,{textContent:'',getContext:()=>({createImageData:()=>({data:new Uint8ClampedArray(800*480*4)})})});return nodes.get(id);}
 let created=0,resumes=0,starts=0;
 class AudioDouble{
  constructor(){++created;this.state='suspended';this.destination={};}
  createGain(){return {gain:{value:0},connect(){}};}
  async resume(){++resumes;this.state='running';if(this.onstatechange)this.onstatechange();}
  createBuffer(c,n){return {getChannelData:()=>new Float32Array(n)};}
  createBufferSource(){return {connect(){},start(){++starts;}};}
 }
 const api=new Function('window','document',js+'\nreturn {audio,context:()=>ac,waveBytes};')({AudioContext:AudioDouble},{getElementById:node,documentElement:{dataset:{publicBoot:'false'}}});
 const wav=api.waveBytes(new Int16Array([0,32767,-32768,123]),22050,2);
 const dv=new DataView(wav.buffer);assert.equal(Buffer.from(wav.slice(0,4)).toString(),'RIFF');assert.equal(dv.getUint16(22,true),2);assert.equal(dv.getUint32(24,true),22050);assert.equal(dv.getUint32(40,true),8);assert.equal(dv.getInt16(48,true),-32768);
 await node('sound').onclick();assert.equal(created,1);assert.equal(resumes,1);assert.ok(api.audio.ready());
 assert.ok(api.audio.pcm(new Int16Array([0,100,-100,0]),22050,1));assert.equal(starts,1);
 assert.match(node('audioStatus').textContent,/PCM frames queued: 4/);
 api.context().state='suspended';assert.equal(api.audio.ready(),false);
 await node('sound').onclick();assert.equal(created,1);assert.equal(resumes,2);assert.ok(api.audio.ready());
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
 launch('APPSTORE');tap(400,250);await settle();tick(24);assert.deepEqual(files.get('apps/hello.pos'),pkg);
 tap(400,330);assert.equal(app.active(),'APPSTORE');assert.equal(app.nativePixels()[100*800+10],0x071c,'Package clear did not reach native framebuffer');assert.ok(app.command('gfx reset'));tick(24);
 httpStatus=503;tap(400,250);await settle();tick(24);assert.deepEqual(files.get('apps/hello.pos'),pkg);
 assert.deepEqual(httpCalls,['/pocketos-api/scene/off','/pocketos-api/hello.pos','/pocketos-api/hello.pos']);
 console.log('HTTP fixture PASS | DOMOTICA single request | APPSTORE install / run path / failed update preservation');
}
(async()=>{await testHTTP();await testAudioGesture();})().catch(e=>{console.error(e);process.exitCode=1;});
